# xvalette-mods

[![Video of the five mods](video/preview.webp)](video/xvalette-mods.mp4)

[Watch the video, with sound](video/xvalette-mods.mp4)

Mods for the first Ratchet & Clank on [OpenRAC](https://github.com/OpenRAC/OpenRAC). Each one installs, updates and turns off on its own.

| Mod | What it does | Needs |
|---|---|---|
| [Calm Camera](calm-camera) | A modern third-person camera, made against motion sickness | |
| [Shoulder Aim](shoulder-aim) | Aims the weapons with a reticle, over the shoulder | Calm Camera |
| [Wrench on the Run](wrench-run) | Aims and throws the wrench on the move | Better with Calm Camera |
| [Modern Buttons](modern-buttons) | The buttons of a recent shooter | Better with the two above |
| [Lieutenant Boss](lieutenant-boss) | A boss fight on Eudora | |

## Needs

- Ratchet & Clank, **NTSC-U** disc (SCUS-97199). The PAL disc is not supported.
- A **Mac with Apple silicon**. There is no Windows, Linux, Android or Intel Mac version yet.
- OpenRAC with mod interface 1.42 or newer.

## Install

In the launcher, open **Mods**, choose **Add from a link** and paste `https://github.com/xaviervalette/xvalette-mods`. Changes to mods count from the next game start.

## Build

Needs CMake 3.20+, Ninja, a C++20 compiler and Python 3.

```sh
python3 tools/fetch_sdk.py
cmake -S . -B build -G Ninja
cmake --build build
python3 .sdk/openrac-mod-sdk-*/tools/package_mod.py build/package/*
```

`shared/` holds the header of Calm Camera's shoulder service, which Shoulder Aim and Wrench on the Run use.

To add a mod: a folder with its `openrac-mod.json`, a line in `openrac-mods.json`, then a tag `<id>-v<version>` for its release.

## License

GPL-3.0-or-later ([LICENSE](LICENSE)). The build workflow and `tools/fetch_sdk.py` are from OpenRAC's mod SDK (MIT). Made with AI assistance (Claude). Not affiliated with Sony or Insomniac Games.
