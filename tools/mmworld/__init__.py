"""Authoring kit for the hand-built districts: textures, mesh pieces and the glTF writer."""

import os

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ASSETS = os.path.join(ROOT, "assets")
ENV_DIR = os.path.join(ASSETS, "models", "env")
TEX_DIR = os.path.join(ENV_DIR, "tex")
