import argparse
import difflib
import json
import re
import unicodedata
from pathlib import Path

import numpy as np
import soundfile as sf
import torch
from scipy.signal import butter, resample_poly, sosfiltfilt

ROOT = Path(__file__).resolve().parents[2]
VOICES = ROOT / 'assets' / 'voice'
REFERENCES = Path(__file__).resolve().parent / 'references'
DESIGNER = 'Qwen/Qwen3-TTS-12Hz-1.7B-VoiceDesign'
SPEAKER = 'Qwen/Qwen3-TTS-12Hz-1.7B-Base'
LISTENER = 'openai/whisper-small'
GAME_RATE = 48000
LOUDNESS = {'hero': -14.0, 'townsfolk': -18.0, 'scolding': -15.0}
PEAK = 0.89
SECONDS_PER_LETTER = (0.03, 0.16)
LONGEST_EXTRA = 0.6
UNDERSTOOD = 0.8
NATIVE = 0.95
ACCENT_WEIGHT = 0.3
EFFORT_WEIGHT = 0.03
MOST_EFFORT = 12.0
LIKENESS_WEIGHT = 1.0
CHEST_BAND, SHOUT_BAND = (100, 1000), (1000, 4000)
SHOUTING = ('Shouting at the top of the lungs across a loud battlefield, a full-throated war cry with a strained, raised voice, '
            'explosive attack on every word, furious energy, never calm, never whispering. ')
SCOLDING = ('Furious and outraged, scolding someone in the street with a loud raised voice, exasperated, sharp stress on single words, '
            'never friendly, never calm. ')
MOODS = {'shout': SHOUTING, 'scold': SCOLDING}


def local_copy(name):
    from huggingface_hub import snapshot_download
    from huggingface_hub.errors import LocalEntryNotFoundError
    try:
        return snapshot_download(name, local_files_only=True)
    except LocalEntryNotFoundError:
        return snapshot_download(name)


def load_model(name, device):
    from qwen_tts import Qwen3TTSModel
    kind = torch.bfloat16 if device == 'cpu' or torch.cuda.is_bf16_supported() else torch.float16
    return Qwen3TTSModel.from_pretrained(local_copy(name), device_map=device, dtype=kind)


def design_missing_voices(speakers, listener, options):
    missing = [s for s in speakers if options.redesign or not (REFERENCES / f"{s['id']}.wav").exists()]
    if not missing:
        return
    REFERENCES.mkdir(parents=True, exist_ok=True)
    model = load_model(DESIGNER, options.device)
    for speaker in missing:
        best, best_share = None, -1.0
        for _ in range(options.designs):
            waves, rate = model.generate_voice_design(text=speaker['sample'], language='German', instruct=speaker['voice'])
            native, (share, _) = listener.sounds_german(waves[0], rate), listener.understood(waves[0], rate, speaker['sample'])
            print(f"{speaker['id']:14} Entwurf: klingt deutsch {native:.2f}, verstanden {share:.2f}", flush=True)
            if native * share > best_share:
                best, best_share = waves[0], native * share
            if native >= NATIVE and share >= NATIVE:
                break
        sf.write(REFERENCES / f"{speaker['id']}.wav", best, rate, subtype='PCM_16')
    del model
    if options.device != 'cpu':
        torch.cuda.empty_cache()


def effort(samples, rate):
    spectrum = np.abs(np.fft.rfft(np.asarray(samples, dtype=np.float64))) ** 2
    pitch = np.fft.rfftfreq(len(samples), 1 / rate)
    chest, shout = (np.sum(spectrum[(pitch >= low) & (pitch < high)]) for low, high in (CHEST_BAND, SHOUT_BAND))
    return 10 * np.log10((shout + 1e-12) / (chest + 1e-12))


def raised_reference(speaker, mood):
    return REFERENCES / f"{speaker['id']}_{mood}.wav"


def likeness(model, samples, rate, original):
    heard = model.create_voice_clone_prompt(ref_audio=(np.asarray(samples, dtype=np.float32), rate), x_vector_only_mode=True)[0].ref_spk_embedding
    return float(torch.nn.functional.cosine_similarity(heard.float().flatten(), original.float().flatten(), dim=0))


def design_missing_moods(speakers, model, listener, options):
    missing = [(s, mood) for s in speakers for mood in MOODS if mood in s and (options.redesign or not raised_reference(s, mood).exists())]
    if not missing:
        return
    designer = load_model(DESIGNER, options.device)
    for speaker, mood in missing:
        calm, calm_rate = sf.read(REFERENCES / f"{speaker['id']}.wav")
        original = model.create_voice_clone_prompt(ref_audio=(calm.astype(np.float32), calm_rate), x_vector_only_mode=True)[0].ref_spk_embedding
        calm_effort, best, best_score = effort(calm, calm_rate), None, -np.inf
        for _ in range(options.designs):
            waves, rate = designer.generate_voice_design(text=speaker[mood], language='German', instruct=MOODS[mood] + speaker['voice'])
            native, (share, _) = listener.sounds_german(waves[0], rate), listener.understood(waves[0], rate, speaker[mood])
            gained, alike = effort(waves[0], rate) - calm_effort, likeness(model, waves[0], rate, original)
            score = native * share + LIKENESS_WEIGHT * alike + EFFORT_WEIGHT * min(gained, MOST_EFFORT)
            print(f"{speaker['id']:14} Ruf: klingt deutsch {native:.2f}, verstanden {share:.2f}, aehnlich {alike:.2f}, Kraft {gained:+.1f} dB", flush=True)
            if score > best_score:
                best, best_score = waves[0], score
        sf.write(raised_reference(speaker, mood), best, rate, subtype='PCM_16')
    del designer
    if options.device != 'cpu':
        torch.cuda.empty_cache()


def loudest_db(samples, rate):
    window = max(1, rate // 20)
    blocks = samples[:len(samples) // window * window].reshape(-1, window)
    return 10 * np.log10(np.max(np.mean(blocks ** 2, axis=1)) + 1e-12)


def trimmed(samples, rate):
    window = rate // 100
    blocks = samples[:len(samples) // window * window].reshape(-1, window)
    level = np.sqrt(np.mean(blocks ** 2, axis=1))
    loud = np.flatnonzero(level > level.max() * 0.03)
    start = max(0, loud[0] - 1) * window
    end = min(len(blocks), loud[-1] + 8) * window
    return samples[start:end]


def finished(samples, rate, loudness):
    samples = trimmed(np.asarray(samples, dtype=np.float64), rate)
    samples = resample_poly(samples, GAME_RATE // 1000, rate // 1000)
    samples = sosfiltfilt(butter(2, 80, 'highpass', fs=GAME_RATE, output='sos'), samples)
    samples = samples * 10 ** ((loudness - loudest_db(samples, GAME_RATE)) / 20)
    over = np.max(np.abs(samples)) / PEAK
    samples = PEAK * np.tanh(samples / PEAK) if over > 1 else samples
    attack, release = GAME_RATE // 500, GAME_RATE // 25
    samples[:attack] *= np.linspace(0, 1, attack)
    samples[-release:] *= np.linspace(1, 0, release)
    return samples


def letters(text):
    plain = unicodedata.normalize('NFC', text).lower()
    return re.sub(r'[^a-zäöüß]', '', plain)


class Listener:
    def __init__(self, device):
        from transformers import pipeline
        self.recognise = pipeline('automatic-speech-recognition', model=local_copy(LISTENER), device=device)

    def understood(self, samples, rate, text):
        heard = self.recognise({'raw': resample_poly(samples, 16000, rate).astype(np.float32), 'sampling_rate': 16000},
                               generate_kwargs={'language': 'german', 'task': 'transcribe'})['text']
        return difflib.SequenceMatcher(None, letters(heard), letters(text)).ratio(), heard.strip()

    def sounds_german(self, samples, rate):
        model, tokenizer = self.recognise.model, self.recognise.tokenizer
        languages = list(model.generation_config.lang_to_id)
        features = self.recognise.feature_extractor(resample_poly(samples, 16000, rate).astype(np.float32), sampling_rate=16000,
                                                    return_tensors='pt').input_features.to(model.device, model.dtype)
        start = torch.tensor([[model.config.decoder_start_token_id]], device=model.device)
        with torch.no_grad():
            scores = model(features, decoder_input_ids=start).logits[0, -1]
        chances = torch.softmax(scores[tokenizer.convert_tokens_to_ids(languages)].float(), 0)
        return float(chances[languages.index('<|de|>')])


def paced(samples, rate, text):
    seconds, count = len(trimmed(samples, rate)) / rate, len(letters(text))
    return SECONDS_PER_LETTER[0] * count <= seconds <= SECONDS_PER_LETTER[1] * count + LONGEST_EXTRA


def can_say(speaker, line):
    return speaker.get('class') == line.get('class')


def record(speaker, lines, model, listener, options):
    weak = []
    for mood in (None, *MOODS):
        spoken_so = [line for line in lines if mood_of(speaker, line) == mood]
        if spoken_so:
            weak += record_in_mood(speaker, mood, spoken_so, model, listener, options)
    return weak


def mood_of(speaker, line):
    if 'shout' in speaker:
        return 'shout'
    return 'scold' if line.get('angry') else None


def record_in_mood(speaker, mood, lines, model, listener, options):
    raised = mood is not None
    reference = raised_reference(speaker, mood) if raised else REFERENCES / f"{speaker['id']}.wav"
    prompt = model.create_voice_clone_prompt(ref_audio=str(reference), ref_text=speaker[mood or 'sample'])
    folder = VOICES / speaker['id']
    folder.mkdir(parents=True, exist_ok=True)
    loudness = LOUDNESS['hero' if not speaker.get('townsfolk') else 'scolding' if raised else 'townsfolk']
    weak = []
    for line in lines:
        if (folder / f"{line['id']}_0.wav").exists() and not options.again:
            continue
        spoken = line['spoken']
        waves, rate = model.generate_voice_clone(text=[spoken] * options.tries, language=['German'] * options.tries,
                                                 voice_clone_prompt=prompt * options.tries, max_new_tokens=options.longest * 13)
        judged = []
        for wave in waves:
            if len(wave) < rate // 10 or np.max(np.abs(wave)) < 0.01:
                continue
            share, heard = listener.understood(wave, rate, spoken)
            native = listener.sounds_german(wave, rate)
            strength = min(effort(wave, rate), MOST_EFFORT) if raised else 0.0
            judged.append((share if paced(wave, rate, spoken) else share - 1, native, heard, wave, strength))
        judged.sort(key=lambda take: -(take[0] + ACCENT_WEIGHT * take[1] + EFFORT_WEIGHT * take[4]))
        kept = [take for take in judged if take[0] >= UNDERSTOOD][:options.takes]
        for old in folder.glob(f"{line['id']}_[0-9].wav"):
            old.unlink()
        for number, (_, _, _, wave, _) in enumerate(kept):
            sf.write(folder / f"{line['id']}_{number}.wav", finished(wave, rate, loudness), GAME_RATE, subtype='PCM_16')
        print(f"{speaker['id']:14} {line['id']:22} {len(kept)} behalten, verstanden, klingt deutsch, Kraft: {[(round(s, 2), round(n, 2), round(float(e), 1), h) for s, n, h, _, e in judged]}", flush=True)
        if not kept:
            weak.append(f"{speaker['id']}/{line['id']}")
    return weak


def options_from_command_line():
    parser = argparse.ArgumentParser(description='Spricht die Zeilen aus assets/voice/lines.json mit Qwen3-TTS ein.')
    parser.add_argument('--device', default='cuda:0' if torch.cuda.is_available() else 'cpu')
    parser.add_argument('--speaker', nargs='*', help='nur diese Stimmen, z. B. klinge_w')
    parser.add_argument('--line', nargs='*', help='nur diese Zeilen, z. B. eclipse_dance')
    parser.add_argument('--tries', type=int, default=6, help='Versuche je Zeile')
    parser.add_argument('--takes', type=int, default=2, choices=range(1, 5), help='so viele gute Aufnahmen behalten')
    parser.add_argument('--longest', type=int, default=6, help='laengste Aufnahme in Sekunden')
    parser.add_argument('--designs', type=int, default=8, help='hoechstens so viele Entwuerfe je neuer Stimme')
    parser.add_argument('--redesign', action='store_true', help='Stimmen neu entwerfen, auch wenn es sie schon gibt')
    parser.add_argument('--again', action='store_true', help='vorhandene Aufnahmen ersetzen')
    return parser.parse_args()


def main():
    options = options_from_command_line()
    cast = json.loads((VOICES / 'lines.json').read_text(encoding='utf-8'))
    speakers = [s for s in cast['speakers'] if not options.speaker or s['id'] in options.speaker]
    lines = [line for line in cast['lines'] if not options.line or line['id'] in options.line]
    listener = Listener(options.device)
    design_missing_voices(speakers, listener, options)
    model = load_model(SPEAKER, options.device)
    design_missing_moods(speakers, model, listener, options)
    weak = []
    for speaker in speakers:
        weak += record(speaker, [line for line in lines if can_say(speaker, line)], model, listener, options)
    print('Fertig.' if not weak else 'Keine verstaendliche Aufnahme, bitte Text oder Stimme aendern: ' + ', '.join(weak))


if __name__ == '__main__':
    main()
