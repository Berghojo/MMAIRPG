# stb_truetype

- Version: v1.28, single header `stb_truetype.h` (licence text at its end)
- Source: https://raw.githubusercontent.com/nothings/stb/master/stb_truetype.h
- sha256 stb_truetype.h: 428cfe93520f2aed5e413a220b0db5bba5b17e2ebe5a64e4a8efa9eeeb67ec5f
- Licence: public domain (Unlicense) or MIT, at your choice.

Used by `engine/gfx/font_atlas.cpp` to read the UI fonts in `assets/fonts/` and bake their glyphs
into a signed distance field atlas. The implementation is compiled once in `stb_truetype_impl.cpp`
with warnings disabled for that file only. It parses font files we ship ourselves (OFL fonts from
the Google Fonts repository), never downloads at runtime.

# stb_vorbis

- Version: v1.25, single file `stb_vorbis.c` (licence text at its end)
- Source: https://raw.githubusercontent.com/nothings/stb/master/stb_vorbis.c
- sha256 stb_vorbis.c: 97a8febc738e6a29fafc8d8bc557c7f17ad3db7ba6544485f59395cc6008b764
- Licence: public domain (Unlicense) or MIT, at your choice.

Used by `engine/audio/music.cpp` to decode the looping music in `assets/music/`. Compiled once in
`stb_vorbis_impl.cpp` with warnings disabled for that file only. It only reads files we ship ourselves.
