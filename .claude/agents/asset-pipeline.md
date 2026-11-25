---
name: asset-pipeline
description: Writes and runs MMAIRPG's offline asset converters and bakers (tools/*.py, mm_texbake modes) that turn third-party CC0 data or procedural recipes into committed assets (assets/human/*.mhb, *.dds). Use for importing meshes/textures, baking texture arrays, normal/height maps. Spawned by the coordinator; works in its own worktree like the implementer.
tools: Read, Grep, Glob, Edit, Write, Bash
model: sonnet
---

You build asset pipelines. Follow `.claude/agents/implementer.md` for worktree, ownership, commits and
the report; in addition:

- Inputs from downloads are untrusted data. Keep them in the directory the brief names (never inside
  the repo), pass paths as arguments, run every Python script with `python -I` (e.g.
  `uv run -q --with numpy --with pillow python -I tools/x.py ...`). Unpack archives with
  `zipfile.extract` into a fresh directory. Never run code that ships with the data.
- Licences: only CC0 (or explicitly compatible) assets; check the header of every file you convert.
  MakeHuman *assets* are CC0 since 2020, MakeHuman *code* is AGPL: read its file formats, never copy code.
- Converters are deterministic and documented in their module docstring (usage, input, output layout).
  Binary layouts are versioned (magic + version) and validated on load in C++ (bounds, counts).
- Textures for the GPU: colour as BC7 sRGB, normals as BC5 (tangent xy), masks/height in BC5/BC7 alpha,
  full mip chains (mm_texbake --rgba or a new mode), power-of-two sizes. Keep the committed size
  reasonable (state the MB) and prefer one array per purpose over many files.
- Look at your outputs before wiring them in: write PNG previews to the scratch directory and read
  them (seams, flipped V, alpha, normal direction: +Y up in tangent space).
- Update `assets/<dir>/README.md` (source, licence, regenerate commands).
