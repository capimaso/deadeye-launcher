<div align="center">

# DeadEye Launcher

A small, open-source launcher for **Red Dead Redemption 2** on Windows.<br>
Install story mode mods, put them away before going Online, and set up private Red Dead Online sessions.

[![Latest release](https://img.shields.io/github/v/release/capimaso/deadeye-launcher?include_prereleases&label=release&color=8b1414)](https://github.com/capimaso/deadeye-launcher/releases)
[![License: MIT](https://img.shields.io/badge/license-MIT-c8a45c)](LICENSE)
![Windows 10 and 11](https://img.shields.io/badge/Windows-10%20%7C%2011-3a3530)
[![Built with AI](https://img.shields.io/badge/built%20with-AI%20(Claude%20Code)-d97757)](#built-with-ai)

[**Download**](https://github.com/capimaso/deadeye-launcher/releases) · [Changelog](CHANGELOG.md) · [Roadmap (in Portuguese)](docs/ROADMAP.md) · [Report a bug](https://github.com/capimaso/deadeye-launcher/issues)

<img src="docs/img/mods.jpg" alt="The Mods tab, with a list of downloaded mods and the details of the selected one" width="860">

<sub>The mods in these screenshots are made up. DeadEye Launcher does not include any mods.</sub>

</div>

> [!IMPORTANT]
> **This project is built with AI.** The code, tests, translations and documentation are written with Claude Code, under the direction of the project's owner. [Read what that means](#built-with-ai).

> [!WARNING]
> **This is an early version.** It passes its automated tests against a fake copy of the game, but it has not been used with the real one enough yet. Back up your saves and your game folder before you try it.

## What it does

### Manage story mode mods

Drop a downloaded mod into the Mods folder: a `.zip`, `.7z` or `.rar`, an extracted folder, or an `.asi` with its `.ini`. It shows up in the list by itself, and nothing is installed until you click **Install**.

- See the full plan first: every file and where it will go.
- Get a warning about missing dependencies and about conflicts with other mods.
- Turn a mod off and on again without losing its settings.
- Update a mod and keep your `.ini` changes.

### Put your mods away before going Online

<img src="docs/img/uninstall.jpg" alt="The Uninstall all dialog, with the choice between saving your data and uninstalling permanently" width="860">

**Save data and uninstall** takes every managed mod out of the game folder and keeps an exact copy. **Restore mods** puts everything back as it was: same versions, same settings, same mods turned off. It works offline and without the original downloads.

If the power goes out halfway, the app finishes or undoes the operation the next time it opens.

### Play in a private Online session

<img src="docs/img/session.jpg" alt="The Session tab, with an active private session and its code" width="860">

Create a session code, share it with your friends, and only people with the same code land in your session. The app can copy an invite or prepare a file for friends who do not use it.

This uses the `startup.meta` file, a method found by players. It is not a Rockstar feature, so use it at your own risk.

### Use it in your language

<img src="docs/img/languages.jpg" alt="The language screen, with flags for English, Brazilian Portuguese, Spanish, French and German" width="860">

English, Português (Brasil), Español, Français and Deutsch. The app asks the first time it opens, and you can change it later in **Settings**.

## What it never does

- It does not read or change the game's memory.
- It does not touch the game's network traffic, and the app itself never connects to the internet.
- It does not bypass any protection, and private sessions are blocked when the game looks like a pirated copy.
- It does not ship third-party mods.
- It does not delete files that it did not install.

## Install

1. Download `DeadEye-Launcher.exe` from the [releases page](https://github.com/capimaso/deadeye-launcher/releases).
2. Run it. There is no installer.
3. Choose your language and confirm the game folder.

Your settings, mods and restore copy live in `%LOCALAPPDATA%\DeadEyeLauncher`.

**Windows may show a SmartScreen warning**, because the file is not signed with a paid certificate. You can compare the file with the `SHA256SUMS.txt` published in the same release, or build it yourself from the source:

```powershell
Get-FileHash .\DeadEye-Launcher.exe -Algorithm SHA256
```

**Windows may ask for administrator permission** when the game is inside `Program Files`, because Windows protects that folder.

## Built with AI

This project is made with [Claude Code](https://claude.com/claude-code), Anthropic's AI coding tool. Here is who does what:

| Part | How it is made |
| --- | --- |
| Ideas, features, design decisions, what gets published | A person: [@capimaso](https://github.com/capimaso) |
| Source code and automated tests | Written by AI, following those decisions |
| English, Spanish, French and German text | Translated by AI, not yet reviewed by native speakers |
| This README, the changelog and the release notes | Written by AI |

**The app has no AI inside**, and it does not send your data anywhere.

AI-written code can have mistakes that look right. That is why the part that touches your files has its own test suite, and why the source is open for anyone to check. If you find a bug or an odd translation, please [open an issue](https://github.com/capimaso/deadeye-launcher/issues).

## Build from source

You need [MinGW-w64](https://www.mingw-w64.org/). On Linux, or on Windows with Git Bash:

```bash
./build.sh
```

The result is a single file, `build/DeadEye Launcher.exe`. If your compiler is called just `g++`, use:

```bash
CXX=g++ CC=gcc RC=windres ./build.sh
```

Run the tests, which use a fake game and harmless packages (Python required):

```bash
bash tests/run.sh
python tests/check_lang.py
```

<details>
<summary><b>How the code is organized</b></summary>

| Path | What is there |
| --- | --- |
| `core/` | Portable C++17 core: reads packages safely, plans, installs, stores, restores and recovers |
| `src/` | The Windows app, in plain Win32 and GDI |
| `src/lang.txt` | Every translation, one block per sentence |
| `tests/` | Core tests and the translation checker |

The source comments and the internal docs are in Portuguese.

</details>

### Improve a translation

Edit [`src/lang.txt`](src/lang.txt), run `python tests/check_lang.py`, and open a pull request.

## License

[MIT](LICENSE). The app also includes:

- [Bebas Neue](fonts/) and [Arvo](fonts/), under the SIL Open Font License
- [miniz](core/LICENSE-miniz.txt), under the MIT License

DeadEye Launcher is a fan project. It is not affiliated with or endorsed by Rockstar Games or Take-Two Interactive. Red Dead Redemption is their trademark.
