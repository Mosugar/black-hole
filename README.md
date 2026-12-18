# Black hole

<img src="export/cover.jpg" width="300" alt="Black hole">

A black hole traced one ray of light at a time, in about 300 lines of C. Light bends around it, so the glowing gas disk behind it shows up as an arc over the top, and the stars warp near the edge.

## Run it
```
pip install -r _engine/requirements.txt
python blackhole.py          # compiles blackhole.c, then renders (a few minutes on an M3)
python blackhole.py 5 9      # quick stills
```
On macOS it compiles with the built-in `cc`. For faster multi-core renders, `brew install libomp` is optional.

Follow for more: [Instagram](https://instagram.com/mosugar.dev) · [TikTok](https://tiktok.com/@mosugar.dev)

## License
Code under the [MIT License](LICENSE). Fonts under the SIL Open Font License 1.1 (`_engine/fonts/OFL.txt`).
