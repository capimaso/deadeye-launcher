# Changelog

Each version here becomes the description of its [release](https://github.com/capimaso/deadeye-launcher/releases).

## 0.2.1

A security fix for password recovery. Update if you use an account.

### Fixed

- **I forgot my password**: leaving the screen after typing the code, without choosing a new password, no longer signs you in.
- If your other computers could not be signed out after a password change, the app now tells you.

## 0.2.0

Optional accounts, and a fix for private sessions that stayed blocked after uninstalling your mods.

### Try a private session

1. In **Mods**, choose **Uninstall all**, then **Save data and uninstall**. If mods are still left, choose **Store what is left**.
2. In **Session**, create a code and send it to your friends. They use the same code in their app.
3. Open Red Dead Online. To play with mods again, use **Restore mods**.

You still share the code by hand. Friends, seeing who is online and one-click invites are not ready yet.

### Accounts

- Create an optional account with a nickname and a photo. The app offers one when it opens, until you sign in or choose to continue without an account. You can also do it later in **Settings**.
- Confirm your email with an 8-digit code, and recover a forgotten password the same way.
- Change your nickname, photo and password, sign out, or delete the account and its data from the profile screen.
- You stay signed in. The app keeps only a token, encrypted by Windows, and never the password.
- Photos are cropped to 256 x 256, and hidden data such as location is removed before sending.
- Without an account the app still makes no connections to the internet.

### Fixed

- **Save data and uninstall** now also stores the mods you installed outside the app, which used to stay in the game folder and keep private sessions blocked. **Restore mods** brings them back, and **Uninstall permanently** never deletes them.
- If mods are left in the game folder while the others are already stored, **Uninstall all** offers to store what is left.
- Log files recreated by the game no longer stop **Restore mods**.
- If the connection dropped while you confirmed a new account, the app could let you in without saving your password. Now it asks you to choose the password again.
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
