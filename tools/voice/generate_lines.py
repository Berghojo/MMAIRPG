import argparse
import difflib
import json
import re
import unicodedata
from pathlib import Path

import librosa
import numpy as np
import soundfile as sf
import torch
from scipy.signal import butter, resample_poly, sosfiltfilt

from voice_effects import weakened, with_effect

ROOT = Path(__file__).resolve().parents[2]
VOICES = ROOT / 'assets' / 'voice'
REFERENCES = Path(__file__).resolve().parent / 'references'
DESIGNER = 'Qwen/Qwen3-TTS-12Hz-1.7B-VoiceDesign'
SPEAKER = 'Qwen/Qwen3-TTS-12Hz-1.7B-Base'
LISTENER = 'openai/whisper-small'
GAME_RATE = 48000
LOUDNESS = {'hero': -14.0, 'cast': -14.0, 'townsfolk': -18.0, 'scolding': -15.0}
CAST_TRIES, CAST_TAKES = 4, 1
EFFECT_STRENGTHS = (1.0, 0.75, 0.5, 0.3)
PEAK = 0.89
SECONDS_PER_LETTER = (0.03, 0.16)
LONGEST_EXTRA = 0.6
UNDERSTOOD, CLEAR = 0.8, 0.9
FORCE_SLACK, PITCH_SHARE = 5.0, 0.7
PITCH_WEIGHT = 0.3
VOICE_RANGE, PITCH_RATE = (60, 700), 16000
NATIVE = 0.95
ACCENT_WEIGHT = 0.3
EFFORT_WEIGHT = 0.03
MOST_EFFORT = 12.0
LIKENESS_WEIGHT = 1.0
CHEST_BAND, SHOUT_BAND = (100, 1000), (1000, 4000)
SHOUTING = {'female': ('Commanding and passionate in the middle of a fight, raised voice from the chest, full, feminine and velvety, '
                       'low in pitch, never screaming, never shrill. '),
            'male': ('Commanding and heroic in the middle of a fight, powerful raised voice from the chest, staying very deep, '
                     'never screaming, never thin. ')}
RAGING = 'Roaring with monstrous rage, thunderous and terrifying, growling from the throat, staying extremely deep, never high, never comical. '
CRYING = {'effort': 'A short explosive wordless grunt of effort while swinging a heavy weapon. ',
          'roar': 'A powerful wordless battle cry at full force, triumphant and fierce. ',
          'pain': 'A short wordless cry of pain after a hard blow in battle, through clenched teeth, angry. ',
          'death': 'A wordless dying cry in battle, long, breaking off and fading. '}
CRY_TAKES, CRY_TRIES = 4, 14
CRY_SECONDS = {'effort': (0.2, 1.3), 'roar': (0.6, 2.8), 'pain': (0.25, 1.6), 'death': (0.7, 3.2)}
CRY_FRAMES = 60
CRY_EFFECT = 0.75
MOST_PITCH = {'female': 240, 'male': 150}
RAISED_PITCH = 1.45
HIGHEST_AGAINST_CRY = 1.7
HIGHEST_CRY, HIGHEST_ROAR = 2.0, 1.2
SCOLDING = ('Furious and outraged, scolding someone in the street with a loud raised voice, exasperated, sharp stress on single words, '
            'never friendly, never calm. ')
MOODS = ('shout', 'scold', 'rage')


def direction(speaker, mood):
    return {'shout': SHOUTING[speaker['sex']], 'scold': SCOLDING, 'rage': RAGING}[mood]


def too_high(speaker, pitch, share=1.0):
    return 0.0 if speaker.get('child') else max(0.0, pitch / (MOST_PITCH[speaker['sex']] * share) - 1.0)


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
        best, best_share = None, -np.inf
        for _ in range(options.designs):
            waves, rate = model.generate_voice_design(text=speaker['sample'], language='German', instruct=speaker['voice'])
            native, (share, _) = listener.sounds_german(waves[0], rate), listener.understood(waves[0], rate, speaker['sample'])
            print(f"{speaker['id']:14} Entwurf: klingt deutsch {native:.2f}, verstanden {share:.2f}", flush=True)
            high = too_high(speaker, pitch_of(waves[0], rate))
            if native * share - high > best_share:
                best, best_share = waves[0], native * share - high
            if native >= NATIVE and share >= NATIVE and not high:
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


def pitch_of(samples, rate):
    heard = resample_poly(np.asarray(samples, dtype=np.float32), PITCH_RATE // 100, rate // 100)
    pitch, voiced, _ = librosa.pyin(heard, fmin=VOICE_RANGE[0], fmax=VOICE_RANGE[1], sr=PITCH_RATE, frame_length=1024, hop_length=512)
    return float(np.median(pitch[voiced])) if voiced.any() else 0.0


class BattleCry:
    def __init__(self, reference):
        samples, rate = sf.read(reference)
        self.effort, self.pitch = effort(samples, rate), pitch_of(samples, rate)
        self.pitch_known = self.pitch > 0
        self.pitch = max(self.pitch, VOICE_RANGE[0])

    def matches(self, force, pitch):
        fits = not self.pitch_known or PITCH_SHARE * self.pitch <= pitch <= HIGHEST_AGAINST_CRY * self.pitch
        return force >= self.effort - FORCE_SLACK and fits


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
            waves, rate = designer.generate_voice_design(text=speaker[mood], language='German', instruct=direction(speaker, mood) + speaker['voice'])
            native, (share, _) = listener.sounds_german(waves[0], rate), listener.understood(waves[0], rate, speaker[mood])
            gained, alike = effort(waves[0], rate) - calm_effort, likeness(model, waves[0], rate, original)
            score = native * share + LIKENESS_WEIGHT * alike + EFFORT_WEIGHT * min(gained, MOST_EFFORT) - too_high(speaker, pitch_of(waves[0], rate), RAISED_PITCH)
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
    if 'speakers' in line or speaker.get('cast'):
        return speaker['id'] in line.get('speakers', ())
    return speaker.get('class') == line.get('class') and line.get('sex', speaker['sex']) == speaker['sex']


def disguised(samples, rate, effect, spoken, listener):
    for strength in EFFECT_STRENGTHS:
        changed = with_effect(samples, rate, weakened(effect, strength))
        share = listener.understood(changed, rate, spoken)[0]
        if share >= CLEAR:
            return changed, share
    return samples, listener.understood(samples, rate, spoken)[0]


def recorded(folder, line):
    return [take for kind in ('wav', 'ogg') for take in folder.glob(f"{line['id']}_[0-9].{kind}")]


def record(speaker, lines, model, listener, options):
    weak = []
    lines = [line for line in lines if not line.get('cry')]
    for mood in (None, *MOODS):
        spoken_so = [line for line in lines if mood_of(speaker, line) == mood]
        if spoken_so:
            weak += record_in_mood(speaker, mood, spoken_so, model, listener, options)
    return weak


def mood_of(speaker, line):
    if 'rage' in speaker:
        return 'rage' if line.get('raging') else None
    if 'shout' in speaker:
        return 'shout'
    return 'scold' if line.get('angry') else None


def record_in_mood(speaker, mood, lines, model, listener, options):
    raised = mood is not None
    reference = raised_reference(speaker, mood) if raised else REFERENCES / f"{speaker['id']}.wav"
    prompt = model.create_voice_clone_prompt(ref_audio=str(reference), ref_text=speaker[mood or 'sample'])
    folder = VOICES / speaker['id']
    folder.mkdir(parents=True, exist_ok=True)
    cast = speaker.get('cast', False)
    loudness = LOUDNESS['cast' if cast else 'hero' if not speaker.get('townsfolk') else 'scolding' if raised else 'townsfolk']
    tries, takes = (min(options.tries, CAST_TRIES), min(options.takes, CAST_TAKES)) if cast else (options.tries, options.takes)
    cry = BattleCry(reference) if raised else None
    weak = []
    for line in lines:
        old = recorded(folder, line)
        if old and not options.again and not (options.improve and not all(still_good(take, line, speaker, cry, listener) for take in old)):
            continue
        judged = []
        for _ in range(options.rounds):
            waves, rate = model.generate_voice_clone(text=[line['spoken']] * tries, language=['German'] * tries,
                                                     voice_clone_prompt=prompt * tries, max_new_tokens=options.longest * 13)
            judged += [take for take in (judge(wave, rate, line['spoken'], speaker, cry, listener) for wave in waves) if take]
            if sum(take['good'] for take in judged) >= takes:
                break
        judged.sort(key=lambda take: (-take['good'], -take['score']))
        kept = [take for take in judged if take['share'] >= UNDERSTOOD][:takes]
        good = [take for take in kept if take['good']]
        kept = good or kept[:1]
        for take in old:
            take.unlink()
        for number, take in enumerate(kept):
            sf.write(folder / f"{line['id']}_{number}.ogg", finished(take['wave'], rate, loudness), GAME_RATE, format='OGG', subtype='VORBIS')
        told = [(round(take['share'], 2), round(take['native'], 2), round(take['force'], 1), round(take['pitch']), take['heard']) for take in kept]
        print(f"{speaker['id']:14} {line['id']:22} {len(good)} gut von {len(judged)}, verstanden, klingt deutsch, Kraft, Hoehe: {told}", flush=True)
        if not good:
            weak.append(f"{speaker['id']}/{line['id']}")
    return weak


def record_cries(speakers, lines, model, options):
    missing = [(s, line) for s in speakers for line in lines if line.get('cry') and can_say(s, line) and (options.again or not recorded(VOICES / s['id'], line))]
    if not missing:
        return
    designer = load_model(DESIGNER, options.device)
    for speaker, line in missing:
        kind, folder = line['cry'], VOICES / speaker['id']
        folder.mkdir(parents=True, exist_ok=True)
        calm, calm_rate = sf.read(REFERENCES / f"{speaker['id']}.wav")
        original = model.create_voice_clone_prompt(ref_audio=(calm.astype(np.float32), calm_rate), x_vector_only_mode=True)[0].ref_spk_embedding
        waves, rate = designer.generate_voice_design(text=[line['spoken']] * CRY_TRIES, language=['German'] * CRY_TRIES,
                                                     instruct=[(RAGING if 'rage' in speaker else '') + CRYING[kind] + speaker['voice']] * CRY_TRIES, max_new_tokens=CRY_FRAMES)
        heard = [cry for cry in (judged_cry(wave, rate, kind, speaker, model, original) for wave in waves) if cry]
        heard.sort(key=lambda cry: -cry['score'])
        for take in recorded(folder, line):
            take.unlink()
        for number, cry in enumerate(heard[:CRY_TAKES]):
            wave = with_effect(cry['wave'], rate, weakened(speaker['effect'], CRY_EFFECT)) if 'effect' in speaker else cry['wave']
            sf.write(folder / f"{line['id']}_{number}.ogg", finished(wave, rate, LOUDNESS['cast' if speaker.get('cast') else 'hero']), GAME_RATE, format='OGG', subtype='VORBIS')
        print(f"{speaker['id']:14} {line['id']:22} Schreie: {[(round(c['alike'], 2), round(c['pitch']), round(c['seconds'], 1)) for c in heard[:CRY_TAKES]]}", flush=True)
    del designer
    if options.device != 'cpu':
        torch.cuda.empty_cache()


def judged_cry(wave, rate, kind, speaker, model, original):
    if len(wave) < rate // 8 or np.max(np.abs(wave)) < 0.01:
        return None
    wave = trimmed(np.asarray(wave, dtype=np.float64), rate)
    seconds, (shortest, longest) = len(wave) / rate, CRY_SECONDS[kind]
    if not shortest <= seconds <= longest:
        return None
    pitch, alike = pitch_of(wave, rate), likeness(model, wave, rate, original)
    score = LIKENESS_WEIGHT * alike + EFFORT_WEIGHT * min(effort(wave, rate), MOST_EFFORT) - too_high(speaker, pitch, HIGHEST_ROAR if 'effect' in speaker else HIGHEST_CRY)
    return dict(wave=wave, seconds=seconds, pitch=pitch, alike=alike, score=score)


def judge(wave, rate, spoken, speaker, cry, listener):
    if len(wave) < rate // 10 or np.max(np.abs(wave)) < 0.01:
        return None
    share, heard = listener.understood(wave, rate, spoken)
    native, force = listener.sounds_german(wave, rate), float(effort(wave, rate))
    pitch = pitch_of(wave, rate) if cry else 0.0
    if not paced(wave, rate, spoken):
        share -= 1
    elif 'effect' in speaker and share >= UNDERSTOOD:
        wave, share = disguised(trimmed(wave, rate), rate, speaker['effect'], spoken, listener)
    good = bool(share >= CLEAR and (cry is None or cry.matches(force, pitch)))
    strain = EFFORT_WEIGHT * min(force, MOST_EFFORT) + PITCH_WEIGHT * min(pitch / cry.pitch, 1.0) if cry else 0.0
    return dict(wave=wave, share=share, native=native, heard=heard, force=force, pitch=pitch, good=good, score=share + ACCENT_WEIGHT * native + strain)


def still_good(take, line, speaker, cry, listener):
    samples, rate = sf.read(take)
    if listener.understood(samples, rate, line['spoken'])[0] < CLEAR:
        return False
    return cry is None or 'effect' in speaker or cry.matches(effort(samples, rate), pitch_of(samples, rate))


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
    parser.add_argument('--rounds', type=int, default=8, help='so oft neu sprechen, bis eine Aufnahme klar ist und nach Kampf klingt')
    parser.add_argument('--improve', action='store_true', help='vorhandene Aufnahmen pruefen und nur die schwachen ersetzen')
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
    record_cries(speakers, lines, model, options)
    weak = []
    for speaker in speakers:
        weak += record(speaker, [line for line in lines if can_say(speaker, line)], model, listener, options)
    print('Fertig.' if not weak else 'Keine gute Aufnahme, bitte Text oder Stimme aendern: ' + ', '.join(weak))


if __name__ == '__main__':
    main()
