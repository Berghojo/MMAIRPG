import numpy as np
import torch
from scipy.signal import resample_poly

LISTENER = 'microsoft/wavlm-base-plus-sv'
RATE, SHORTEST, LEVEL = 16000, 16000, 0.05


class SameVoice:
    """Tells how much two recordings sound like the same person: about 0.95 for one voice, 0.6 for two strangers."""

    def __init__(self, folder, device):
        from transformers import AutoFeatureExtractor, WavLMForXVector
        self.features = AutoFeatureExtractor.from_pretrained(folder)
        self.model = WavLMForXVector.from_pretrained(folder).to(device).eval()
        self.device = device

    def print_of(self, samples, rate):
        heard = resample_poly(np.asarray(samples, dtype=np.float64), RATE // 100, rate // 100).astype(np.float32)
        if len(heard) < SHORTEST:
            heard = np.tile(heard, int(np.ceil(SHORTEST / len(heard))))
        heard = heard / (np.sqrt(np.mean(heard ** 2)) + 1e-9) * LEVEL
        inputs = {key: value.to(self.device) for key, value in self.features(heard, sampling_rate=RATE, return_tensors='pt').items()}
        with torch.no_grad():
            voice = self.model(**inputs).embeddings[0].float().cpu().numpy()
        return voice / np.linalg.norm(voice)

    def alike(self, samples, rate, prints):
        heard = self.print_of(samples, rate)
        return float(np.mean([heard @ known for known in prints]))
