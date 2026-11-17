# miniaudio

- Version: 0.11.25 (2026-03-04), single header `miniaudio.h`
- Source: https://raw.githubusercontent.com/mackron/miniaudio/0.11.25/miniaudio.h (and `LICENSE`)
- sha256 miniaudio.h: ac7af4de748b7e26b777f37e01cee313a308a7296a3eb080e2906b320cc55c89
- sha256 LICENSE:     457f1b500e0adf6bc059edddfa78a2f62012e7c3bb43476c20e0bd23b25ba0eb
- Licence: public domain (Unlicense) or MIT No Attribution, at your choice (see `LICENSE`).

Only the device layer is used (`engine/audio/device.cpp`); mixing and synthesis are our own code.
The implementation is compiled once in `miniaudio_impl.cpp` with warnings disabled for that file only.
At runtime miniaudio loads PulseAudio/ALSA with dlopen; no build-time dependency.
