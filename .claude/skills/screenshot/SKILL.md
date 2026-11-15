---
name: screenshot
description: Render MMAIRPG headless screenshots of the standard scenes and look at them, e.g. to verify a renderer/shader change or refresh README images. Needs GLFW + an OpenGL 4.5 GPU.
---

1. Run `tools/screenshots.sh build/shots` (or `build/shots-<label>` to keep a before/after pair).
   For a custom view use the client directly (source the GPU selection first), e.g.
   `. tools/gpu-env.sh && ./build/mmairpg --seed 1337 --screenshot out.png --frames 90 --time 17.5 --camera 120,10,5 --teleport x,z --simulate combat --no-hud`.
   `--profile` adds the timing overlay to the image, so use it only for timing runs.
2. If it prints `UNAVAILABLE` (no GLFW dev files / no GL 4.5 context), stop and tell the user
   rendering could not be verified here and why. Check that the run printed the expected renderer
   ("D3D12 (NVIDIA ...)" on the WSL dev box, not "llvmpipe").
   Don't describe what the frame "should" look like as if you had seen it.
3. Otherwise open each PNG with Read and actually inspect it; for before/after comparisons put the
   two images side by side in your reasoning and name concrete differences. Report GL debug lines
   (`[GL FEHLER]`, `[GL Hinweis]`) and frame-time changes.
4. Only overwrite `docs/screenshots/*.jpg` when the user asks for new README images.

For an independent check after larger renderer work, delegate to the `render-verifier` subagent.
