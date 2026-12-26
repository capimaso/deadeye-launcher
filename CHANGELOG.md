# Changelog

Each version here becomes the description of its [release](https://github.com/capimaso/deadeye-launcher/releases).

## Unreleased

### Accounts

- Create an optional account with a nickname and a photo. The first time the app opens it offers one, and you can skip it and create it later in **Settings**.
- Confirm your email with an 8-digit code, and recover a forgotten password the same way.
- Change your nickname, photo and password, sign out, or delete the account and its data from the profile screen.
- You stay signed in. The app keeps only a token, encrypted by Windows, and never the password.
- Photos are cropped to 256 x 256, and hidden data such as location is removed before sending.
- Without an account the app still makes no connections to the internet.

### Fixed

- Key hints such as ESC are now centered, with smooth corners.
- **Change language** no longer disappears while your mods are stored.

## 0.1.0

The first public version.

### Mods

- Install story mode mods from `.zip`, `.7z`, `.rar`, an extracted folder or a loose `.asi`.
- See every file and its destination before installing.
- Get warnings about missing dependencies, conflicts and packages that need a choice between variants.
- Turn mods off and on, update them and uninstall them without losing your settings.
- Unsafe packages are refused, such as those with paths that leave the folder, hidden links or ZIP bombs.

### Going Online

- **Save data and uninstall** takes the managed mods out of the game folder and keeps an exact copy.
- **Restore mods** puts everything back as it was, offline and without the original downloads.
- **Uninstall permanently** deletes the mods and their settings.
- An operation interrupted by a crash or power loss is finished or undone the next time the app opens.

### Private sessions

- Create or join a private Red Dead Online session with a code.
- Copy an invite, prepare a file for friends without the app, and keep a list of who has the code.
- Creating a session is blocked while mods are installed or when the game looks like a pirated copy.

### Languages

- English, Português (Brasil), Español, Français and Deutsch.
- The app asks for the language the first time it opens. You can change it in **Settings**.

### Known limits

- Tested with a fake copy of the game on Windows 10. It has not been used with the real game enough yet, so back up your saves first.
- The file is not signed, so Windows may show a SmartScreen warning.
- `.7z` and `.rar` files need 7-Zip, or a Windows version whose `tar.exe` can open them.
- The translations were made by AI and have not been reviewed by native speakers.
