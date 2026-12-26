<div align="center">

<img src="docs/img/logo.svg" alt="DeadEye Launcher logo: the outline of an eye with a red X" width="140">

# DeadEye Launcher

A small, open-source launcher for **Red Dead Redemption 2** on Windows.<br>
Pick Story or Online and play. The app stores your mods before Online and brings them back after.

[![Latest release](https://img.shields.io/github/v/release/capimaso/deadeye-launcher?include_prereleases&label=release&color=8b1414)](https://github.com/capimaso/deadeye-launcher/releases)
[![License: MIT](https://img.shields.io/badge/license-MIT-c8a45c)](LICENSE)
![Windows 10 and 11](https://img.shields.io/badge/Windows-10%20%7C%2011-3a3530)
[![Built with AI](https://img.shields.io/badge/built%20with-AI%20(Claude%20Code)-d97757)](#built-with-ai)

[**Download**](https://github.com/capimaso/deadeye-launcher/releases) · [Changelog](CHANGELOG.md) · [Roadmap (in Portuguese)](docs/ROADMAP.md) · [Report a bug](https://github.com/capimaso/deadeye-launcher/issues)

<img src="docs/img/home.jpg" alt="The Home screen, with Story and Online over a sunset photo and the Play button below" width="860">

<sub>The mods and people in these screenshots are made up. DeadEye Launcher does not include any mods.</sub>

</div>

> [!IMPORTANT]
> **This project is built with AI.** The code, tests, translations and documentation are written with Claude Code, under the direction of the project's owner. [Read what that means](#built-with-ai).

> [!WARNING]
> **This is an early version.** It passes its automated tests against a fake copy of the game, but it has not been used with the real one enough yet. Friends, requests and invites have not been tried by two people together. Back up your saves and your game folder before you try it.

**On this page:** [Playing](#play-story-or-online) · [Mods](#manage-story-mode-mods) · [Storing mods](#store-your-mods) · [Private sessions](#play-in-a-private-online-session) · [Friends](#add-friends) · [Notifications](#get-notified) · [Account](#create-an-account-if-you-want-one) · [Keyboard](#keyboard) · [Your data](#accounts-and-your-data) · [Install](#install) · [Questions](#questions) · [Build](#build-from-source)

## What it does

| Screen | What you do there |
| --- | --- |
| **Home** | Choose Story or Online, and open the private session panel |
| **Mods** | Install, turn off, update and uninstall mods, or store them all and bring them back |
| **Friends** | Find people, see who is online, invite them, and answer requests and invites |
| **Settings** (the gear) | Change the language and the game folder, turn animations on or off, and open the Mods folder |

The bar at the bottom is on every screen, with the **Play** button and what will happen when you click it.

### Play Story or Online

On **Home**, choose **Story** or **Online** and click **Play**.

- **Story** opens the game with your mods.
- **Online** stores your mods first, checks that none are left in the game folder, and then opens the game. If that fails, the game does not open and the app says why.

One minute after you close the game, your mods come back by themselves. You can close the window: DeadEye stays next to the clock. If you exit the app, they come back the next time you open it, or before the game starts when you play **Story**.

> [!NOTE]
> Always start Online with **Play**. If you open the game another way after your mods come back, it opens with them. This automatic part passed the tests with a fake copy of the game, but has not been tried with the real one yet.

The app opens the game through the store you bought it from: Steam, Epic Games or the Rockstar Games Launcher. The Rockstar launcher still opens first, and may ask you to sign in. Inside the game, you choose Story Mode or Online as usual.

**With mods installed**, a game from the Rockstar Games Launcher in a protected folder such as `Program Files` only starts if the launcher runs as administrator. The app opens it that way, and Windows asks you first. If the launcher is already open without that permission, close it and click **Play** again.

**Play** works with a real copy from the Rockstar Games Launcher. It has not been tried with a real Steam or Epic Games copy yet. If it does not open yours, start the game from the store and [tell us](https://github.com/capimaso/deadeye-launcher/issues).

### Manage story mode mods

<img src="docs/img/mods.jpg" alt="The Mods screen, with a list of downloaded mods, a switch on each one and the details of the selected mod" width="860">

In **Mods**, click **Add mods** and choose the file you downloaded: a `.zip`, `.7z` or `.rar`. If the mod is already extracted, choose its `.asi` or `install.xml`. The app makes a copy and selects the mod in the list. Nothing is installed until you click **Install**.

You can also drop files or extracted folders into the Mods folder, which opens from **Settings**. They show up in the list by themselves.

<img src="docs/img/plan.jpg" alt="The installation plan of a mod, with each file and its destination in the game folder" width="860">

- See the full plan first: every file and where it will go.
- Get a warning about missing dependencies (ScriptHook, an ASI loader or Lenny's Mod Loader) and about conflicts with other mods.
- Choose a variant when the package has versions that cannot go together.
- Turn a mod off and on again with its switch, without losing its settings. While it is off, its files stay outside the game folder.
- Update a mod and keep your `.ini` changes.
- Uninstall a mod and choose whether to keep its settings for next time.

The app does not install a mod over an original game file, or over a file that another mod or you put there. It never runs programs or scripts that come inside a package, and it refuses packages with unsafe paths, links or suspicious compression.

The top of the list shows the state of your mods:

| Color | State |
| --- | --- |
| 🔴 Red | **Mods not installed**: the game folder has no mods |
| 🟡 Yellow | **Mods stored**: they are out of the game, ready to restore |
| 🟢 Green | **Mods installed**: there are mods in the game folder, or installed and turned off |

### Store your mods

**Play** does this for you when you go Online. You can also do it yourself, at the bottom of the **Mods** screen.

<img src="docs/img/uninstall.jpg" alt="The Uninstall all dialog, with the choice between saving your data and uninstalling permanently" width="860">

**Uninstall all** has two options:

- **Save data and uninstall** takes the mods out of the game folder, including the ones you installed by hand, and keeps an exact copy. **Restore mods** puts everything back as it was: same versions, same settings, same mods turned off. It works offline and without the original downloads.
- **Uninstall permanently** deletes the managed mods, their settings and the stored copy. The game, your saves, the downloads in the Mods folder and anything the app did not install stay. This cannot be undone.

If the power goes out halfway, the app finishes or undoes the operation the next time it opens. If the game was updated while your mods were stored, the app warns you before restoring them.

### Play in a private Online session

<img src="docs/img/session.jpg" alt="The private session panel over the Home screen, with the code and the two friends who have it" width="860">

Create a session code, share it with your friends, and only people with the same code land in your session.

1. On **Home**, choose **Online** and click **Private session**, in the bottom bar.
2. Click **Create or join**. Type a code of 4 to 32 letters or numbers, or let the app generate one.
3. Send the code to your friends. They choose **Create or join** and type the same code.
4. Click **Play**. Whoever joins first opens the session, and the others land in it.

#### Invite a friend with one click

If you both have an account and are friends in the app, nobody needs to type a code:

1. In **Friends**, click **Invite** next to the person. If you do not have a session yet, the app creates one with a random code.
2. Your friend gets the invite in **Friends** and clicks **Join**. The app writes the code to their game.
3. You both choose **Online** and click **Play**.

The session panel lists who accepted. If someone leaves or you remove them, the code changes, and the others get the new one while their app is open. Removing someone does not kick them out of a game that is already running.

You can also:

- **Copy invite**: copies the code with the instructions, ready to paste in WhatsApp or Discord. A friend can paste the whole message in the code box, and only the code goes in.
- **File for people without the app**: creates a folder on your Desktop with a ready file.
- **Add note**: keeps a list of who has the code, so you remember who to tell when you change it.
- **Back to public**: removes the private session.

This uses the `startup.meta` file, a method found by players. It is not a Rockstar feature, so use it at your own risk.

### Add friends

<img src="docs/img/friends.jpg" alt="The Friends screen, with friends online and offline, a session invite and two friend requests" width="860">

You need an account for this part.

- Search by the start of a nickname, with at least 3 letters, and send a request.
- See who is online, and whether each friend is only in the app or has the game open.
- Accept or decline requests, and cancel the ones you sent. The number next to **Friends** shows how many requests and invites are waiting for you.
- Remove a friend at any time.

The app shows if a friend has a private session set up, but never the code. They get it only if they accept your invite.

### Get notified

Windows shows a notification when someone sends you a friend request or a session invite. Click it, and the app opens on that request or invite.

This works while the app is open, even with only the icon next to the clock, and takes up to about 30 seconds. After you exit the app there are no notifications.

### Create an account, if you want one

<img src="docs/img/profile.jpg" alt="The profile screen, with the nickname, photo, password, sign out and delete account options" width="860">

An account is optional. Mods and private sessions work without one.

- Create it with an email, a password, a nickname and, if you want, a photo. An 8-digit code confirms your email.
- Open your profile by clicking your photo at the top right, or press **P**.
- Change your nickname, photo or password, sign out, or delete the account.
- If you forget your password, the app sends a code to your email so you can choose another. Your other computers are signed out.

### Use it in your language

<img src="docs/img/languages.jpg" alt="The language screen, with flags for English, Brazilian Portuguese, Spanish, French and German" width="860">

English, Português (Brasil), Español, Français and Deutsch. The app asks the first time it opens, and you can change it later in **Settings**.

### Choose your game folder

<img src="docs/img/settings.jpg" alt="The Settings screen, with the language, the animations switch and the folder options" width="860">

The app looks for the game on Steam, Epic Games and the Rockstar Games Launcher, and in the usual places. You can also pick the folder yourself. If you have more than one installation, each one keeps its own stored mods.

## Keyboard

You can use the mouse or only the keyboard.

| Key | What it does |
| --- | --- |
| <kbd>↑</kbd> <kbd>↓</kbd> | Move in the list, or choose Story or Online. <kbd>Page Up</kbd>, <kbd>Page Down</kbd>, <kbd>Home</kbd> and <kbd>End</kbd> move faster |
| <kbd>Enter</kbd> or <kbd>Space</kbd> | Use the button of the selected item. On **Home**, play |
| <kbd>Q</kbd> <kbd>E</kbd> or <kbd>Tab</kbd> | Change screens. In the search box, only <kbd>Tab</kbd> does |
| <kbd>S</kbd> | Open or close the private session panel, with **Online** selected |
| <kbd>P</kbd> | Open your profile, or sign in |
| <kbd>Delete</kbd> | Uninstall the selected mod |
| <kbd>Ctrl</kbd>+<kbd>C</kbd>, <kbd>X</kbd>, <kbd>V</kbd> | Copy, cut and paste in text boxes. On **Home**, with **Online** selected, <kbd>Ctrl</kbd>+<kbd>C</kbd> copies the session code |
| <kbd>Esc</kbd> | Go back or cancel. On **Home**, hide the window |

## What it never does

- It does not read or change the game's memory. To know if the game is open, it only looks at the list of running programs, like Task Manager.
- It does not touch the game's network traffic.
- It does not connect to the internet unless you create an account or sign in.
- It does not bypass any protection, and Online is blocked when the game looks like a pirated copy.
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
| Whether you are online, have the game open, or have a private session set up | On the server. Sent every 30 seconds while the app is open and you are signed in | Your friends and the project's owner |
| Session code | On your PC. It goes to the server only when you invite someone, until you go back to public | People who accepted your invite, and the project's owner |
| Invites, and who is in your session | On the server | You, the people in the session, the person you invited and the project's owner |
| Sign-in token | On your PC, encrypted by Windows for your user | You |

**Delete account**, in your profile, removes the email, the nickname, the photo, the friends list and your session from the server.

The key inside the app is public by design. What protects the data are the database rules, which you can read in [`docs/supabase.sql`](docs/supabase.sql).

## Install

1. Download `DeadEye-Launcher.exe` from the [releases page](https://github.com/capimaso/deadeye-launcher/releases).
2. Run it. There is no installer.
3. Choose your language and confirm the game folder.

You need Windows 10 or 11 and a legitimate copy of the game. Some `.7z` and `.rar` files also need [7-Zip](https://www.7-zip.org/).

Everything the app saves is in `%LOCALAPPDATA%\DeadEyeLauncher`: your settings, the Mods folder and the stored copy of your mods.

**Windows may show a SmartScreen warning**, because the file is not signed with a paid certificate. You can compare the file with the `SHA256SUMS.txt` published in the same release, or build it yourself from the source:

```powershell
Get-FileHash .\DeadEye-Launcher.exe -Algorithm SHA256
```

**Windows may ask for administrator permission** when the game is inside `Program Files`, because Windows protects that folder.

## Questions

<details>
<summary><b>How do I close the app?</b></summary>

The **X** only hides the window. To exit, right-click the DeadEye icon next to the clock and choose **Exit**. Windows may keep the icon behind the small arrow there.

</details>

<details>
<summary><b>How do I update the app?</b></summary>

Right-click the icon next to the clock and choose **Exit**. Then download the new `DeadEye-Launcher.exe` and use it in place of the old one. Your mods and settings stay, because they are in another folder. The app does not check for new versions by itself.

</details>

<details>
<summary><b>How do I remove the app?</b></summary>

If your mods are stored, use **Restore mods** first, or you will lose that copy. If you have a private session, use **Back to public**. If you have an account and do not want it anymore, delete it in your profile. Then delete the `.exe` and the `%LOCALAPPDATA%\DeadEyeLauncher` folder.

</details>

<details>
<summary><b>My mods did not come back after Online. Where are they?</b></summary>

They are stored, not lost. Open DeadEye with the game closed and wait a moment, or use **Restore mods** in the **Mods** screen. Mods that you stored yourself only come back when you ask.

</details>

<details>
<summary><b>Can I get banned?</b></summary>

There is no guarantee. The app does not touch the game's memory or network, and **Play** takes your mods out before Online opens. Private sessions use a file that Rockstar does not document. We do not know of bans for it, but Rockstar decides.

</details>

<details>
<summary><b>Why does a mod show "Fix"?</b></summary>

The app cannot install it safely yet. Click **Fix** to see why: another component may be missing, or a file with the same name may already be in the game folder.

</details>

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
| `art/` | The two Home photos and the painted textures |
| `tools/` | Scripts that draw the logo, the app icon and the textures |
| `docs/supabase.sql` | The account database and its access rules |
| `tests/` | Core tests, screen tests against a fake server, and the translation checker |

The source comments and the internal docs are in Portuguese.

</details>

### Improve a translation

Edit [`src/lang.txt`](src/lang.txt), run `python tests/check_lang.py`, and open a pull request.

## License

[MIT](LICENSE). The app also includes:

- [Special Elite](fonts/LICENSE-special-elite.txt) by Astigmatic, under the Apache License 2.0, with its declared height changed so accents are not cut
- [miniz](core/LICENSE-miniz.txt), under the MIT License

The two photos on **Home** (`art/historia.jpg` and `art/online.jpg`) were taken by the project's owner with the game's Photo Mode. The MIT license does not cover them: the game and its images belong to Rockstar Games.

DeadEye Launcher is a fan project. It is not affiliated with or endorsed by Rockstar Games or Take-Two Interactive. Red Dead Redemption is their trademark.
