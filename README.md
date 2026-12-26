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

<sub>The mods and people in these screenshots are made up. DeadEye Launcher does not include any mods.</sub>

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

**Save data and uninstall** takes the mods out of the game folder, including the ones you installed by hand, and keeps an exact copy. **Restore mods** puts everything back as it was: same versions, same settings, same mods turned off. It works offline and without the original downloads.

If the power goes out halfway, the app finishes or undoes the operation the next time it opens.

### Play in a private Online session

<img src="docs/img/session.jpg" alt="The Session tab, with an active private session and its code" width="860">

Create a session code, share it with your friends, and only people with the same code land in your session. The app can copy an invite or prepare a file for friends who do not use it.

This uses the `startup.meta` file, a method found by players. It is not a Rockstar feature, so use it at your own risk.

### Create an account, if you want one

<img src="docs/img/friends.jpg" alt="The Friends tab, with one friend playing, one in the app and one offline" width="860">

An account is optional. It gives you a nickname, a photo and a friends list.

- Find people by the start of their nickname and send a friend request. Answer the ones you get in **Requests**.
- See which friends are online, and whether they have the game open.

You still share the session code yourself. Inviting a friend with one click is **not ready yet**.

Mods and private sessions work without an account.

### Use it in your language

<img src="docs/img/languages.jpg" alt="The language screen, with flags for English, Brazilian Portuguese, Spanish, French and German" width="860">

English, Português (Brasil), Español, Français and Deutsch. The app asks the first time it opens, and you can change it later in **Settings**.

## What it never does

- It does not read or change the game's memory.
- It does not touch the game's network traffic.
- It does not connect to the internet unless you create an account or sign in.
- It does not bypass any protection, and private sessions are blocked when the game looks like a pirated copy.
- It does not ship third-party mods.
- It does not delete files that it did not install.

## Accounts and your data

Without an account, the app makes no connections at all. With one, it talks only to the project's database, hosted on [Supabase](https://supabase.com/) in São Paulo, Brazil.

| What | Where it is | Who can see it |
| --- | --- | --- |
| Email | On the server | You and the project's owner |
| Password | On the server, stored only as a hash. Never saved on your PC | Nobody |
| Nickname | On the server | Anyone with an account who searches for its first letters, and the project's owner |
| Photo | On the server, cropped to 256 x 256 and without its hidden data, such as location | People who find you in the search, and anyone who has its address |
| Friends and requests | On the server | You, the other person and the project's owner |
| Whether you are online, have the game open, or have a private session set up | On the server. Sent once a minute while the app is open and you are signed in | Your friends and the project's owner. The session code is never sent |
| Sign-in token | On your PC, encrypted by Windows for your user | You |

**Delete account**, in your profile, removes the email, the nickname, the photo and the friends list from the server.

The key inside the app is public by design. What protects the data are the database rules, which you can read in [`docs/supabase.sql`](docs/supabase.sql).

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

**The app has no AI inside.** What it sends, and only if you have an account, is listed in [Accounts and your data](#accounts-and-your-data).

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
python tests/test_telas_conta.py   # Windows only, after the build
```

<details>
<summary><b>How the code is organized</b></summary>

| Path | What is there |
| --- | --- |
| `core/` | Portable C++17 core: reads packages safely, plans, installs, stores, restores and recovers. Also the account logic |
| `src/` | The Windows app, in plain Win32 and GDI |
| `src/lang.txt` | Every translation, one block per sentence |
| `docs/supabase.sql` | The account database and its access rules |
| `tests/` | Core tests, account screens against a fake server, and the translation checker |

The source comments and the internal docs are in Portuguese.

</details>

### Improve a translation

Edit [`src/lang.txt`](src/lang.txt), run `python tests/check_lang.py`, and open a pull request.

## License

[MIT](LICENSE). The app also includes:

- [Bebas Neue](fonts/) and [Arvo](fonts/), under the SIL Open Font License
- [miniz](core/LICENSE-miniz.txt), under the MIT License

DeadEye Launcher is a fan project. It is not affiliated with or endorsed by Rockstar Games or Take-Two Interactive. Red Dead Redemption is their trademark.
