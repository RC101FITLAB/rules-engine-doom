# Doom, for Rules Engine

The real Doom engine, compiled to WebAssembly, so Rules Engine can paint it with its neurons. Any display has to be able to run Doom.

- **Engine:** id Software's released Doom source, through [doomgeneric](https://github.com/ozkl/doomgeneric) (pinned commit), under **GPL-2.0**.
- **Levels and art:** [Freedoom](https://freedoom.github.io/) Phase 1 (pinned release v0.13.0), under Freedoom's BSD-style licence. id's original game data is still copyrighted and is not used.
- **This repo** (platform layer, build, page) is GPL-2.0. See `LICENSE`.

## How it fits with Rules Engine
This page is a separate program. Rules Engine (`play doom`) opens it in a hidden frame. This page sends each frame, shrunk to the size Rules Engine asks for, as a picture message, and Rules Engine sends key presses back. They share nothing else, which is how Rules Engine stays its own, separately licensed work. Since Rules Engine v4.15, while Doom plays, Rules Engine also shows Doom's own source as the background of its field: it fetches the text of the files this page is built from (doomgeneric at the pinned commit, and `platform/doomgeneric_rulesengine.c` here) straight from GitHub and displays it, unmodified, with this licence's terms (GPL-2.0) applying to that text. Opened directly, the page is plain Doom with keyboard and touch buttons.

## Building
GitHub Actions (`.github/workflows/build.yml`) installs Emscripten, fetches doomgeneric and Freedoom at pinned versions, runs `build.sh`, and publishes `site/` to GitHub Pages. In repo Settings → Pages, set **Source: GitHub Actions** once.

No sound yet (version 1).
