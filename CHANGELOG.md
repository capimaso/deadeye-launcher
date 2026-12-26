# Changelog

Each version here becomes the description of its [release](https://github.com/capimaso/deadeye-launcher/releases).

## 0.6.1

Closing the window no longer closes the app. DeadEye stays next to the clock, so your mods still come back after you play Online.

### Next to the clock

- The **X**, <kbd>Alt</kbd>+<kbd>F4</kbd> and <kbd>Esc</kbd> on **Home** now hide the window and leave an icon near the clock. The first time, Windows shows a message that explains where the app went.
- Click the icon to open the window again, on the same screen. Opening the `.exe` again does the same.
- To exit, right-click the icon and choose **Exit**. If an operation is still running, the app opens the window and asks you to wait.
- If you exit while your mods are stored for Online, they come back the next time you open DeadEye.

### While the window is hidden

- Your mods come back one minute after the game closes, as before, and Windows shows a message when they do. If something goes wrong, the message tells you to open the app and see why.
- Notifications for friend requests and session invites keep working.
- A hidden window is not drawn, so it uses almost no CPU.

This version was tested with a fake copy of the game. Storing and bringing back mods for Online has not been tried with the real game yet.

## 0.6.0

A new design for the whole app, and Online without the manual steps: **Play** stores your mods before the game opens and brings them back after you close it.

Storing and bringing back mods automatically passed the automated tests with a fake copy of the game. It has not been tried with the real game yet.

### New design

- **Home** is the first screen. Choose **Story** or **Online**, and click **Play**. The app remembers your choice.
- The tabs moved to the top: **Home**, **Mods** and **Friends**. Your profile and **Settings** are on the right.
- The bar at the bottom stays on every screen. It has the **Play** button, says what will happen when you click it, and shows which friends are online.
- **Mods** has a switch on each mod to turn it on or off. When a mod cannot be installed, **Fix** explains why.
- **Friends** now has everything in one place: friends, search, friend requests and session invites. The separate Requests and Invites tabs are gone.
- The private session opens in a panel over **Home**, with the code, a **Copy** button and the people who have it.

### Animations

- Screens, tabs, lists, switches, buttons, the session panel, dialogs and messages now move smoothly. On **Home**, the photo and the brush stroke change together when you switch between Story and Online.
- Each animation follows the refresh rate of your monitor and can be interrupted, so clicking fast never makes you wait. When nothing moves, the app uses no CPU, as before.
- To turn them off, use the **Animations** switch in **Settings**. The app does not follow the animation setting of Windows.
- Turning a mod on or off no longer covers the window with a message. The switch itself shows the result, and errors still open a message.

### Online

- With **Online** selected, **Play** stores your mods, checks that none are left in the game folder, and only then opens the game. If something goes wrong, the game does not open and the app says why.
- One minute after you close the game, your mods come back by themselves. Keep DeadEye open or minimized for that. If you closed it, they come back the next time you open it.
- If you go back to **Story** first, **Play** restores the mods before the game opens.
- Mods that you stored yourself with **Uninstall all** stay stored until you restore them.
- You can now create a session or accept an invite with mods installed. They only leave the game folder when you click **Play**.

Always start Online with **Play**. If you open the game another way after your mods come back, it opens with them.

### Keyboard

- <kbd>S</kbd> opens and closes the private session panel when **Online** is selected.
- On **Home**, the arrow keys choose between Story and Online, and <kbd>Enter</kbd> plays.

## 0.5.1

The **Play** button now works with games from the Rockstar Games Launcher. Update if you use 0.5.0.

It was tried with a real copy from the Rockstar Games Launcher, with mods installed. Steam and Epic Games copies have not been tried yet.

### Fixed

- For games installed with the Rockstar Games Launcher, **Play** now asks the launcher to start the game. Before, it opened `RDR2.exe` directly.
- With mods in a protected folder such as `Program Files`, the game closed on its own when the Rockstar launcher was not running as administrator. **Play** now opens the launcher as administrator in that case, and Windows asks you first. If the launcher is already open without that permission, the app tells you to close it.
- The Windows desktop now opens the Rockstar launcher, as if you had clicked its shortcut. When DeadEye opened it directly, the ransomware protection in Windows (Controlled folder access) could stop the launcher from saving its own files.
- The app did not read the part of the Windows registry where the Rockstar Games Launcher and other 32-bit programs store their folders. It now finds them.

### Security

- With the app open as administrator, **Play** could run a file named `explorer.exe` from the game folder, if a mod had put one there, with administrator permission. The game no longer inherits that permission from the app: Windows always asks first.

## 0.5.0

A button to start the game, a new typewriter look, and security fixes. Update if you use an account or invite friends.

The button passed the automated tests with a fake copy of the game. It has not been tried with a real Steam or Epic Games copy yet. If it does not open yours, please [open an issue](https://github.com/capimaso/deadeye-launcher/issues).

### Play button

- **Play**, below the tabs, starts Red Dead Redemption 2 from any tab.
- It opens the game through the store you bought it from: Steam, Epic Games or the Rockstar Games Launcher.
- While the game is open, the button becomes **Game running**.
- The Rockstar launcher still opens first and may ask you to sign in. You choose Story Mode or Online inside the game, as usual.

### New look

- The whole app now uses Special Elite, a typewriter font. It replaces Bebas Neue and Arvo.

### Security

- Inviting someone right after a person left your session could bring back the old code, which that person still knew. The new code now stays.
- A friend's photo is only opened if it is a JPEG or PNG of up to 1024 x 1024. Before, a file made to be huge could freeze the window for a moment and use a lot of memory.
- The limit of 30 searches per minute in **Friends** now also counts requests that end in an error, and errors no longer include nicknames. This change is on the server.

## 0.4.0

One-click session invites, Windows notifications, and an easier way to add mods.

Invites passed the automated tests against a fake server, but two people have not tried them together yet. If something goes wrong, please [open an issue](https://github.com/capimaso/deadeye-launcher/issues).

### Session invites

- In **Friends**, choose someone and click **Invite to session**. If you do not have a private session yet, the app creates one with a random code.
- The new **Invites** tab, inside **Session**, shows the invites you get, with **Accept** and **Decline**.
- Accepting writes the session code to your game. You do not need to type anything.
- You can only accept with the game ready for Online. If there are mods in the game folder, the app takes you to **Uninstall all**, where you can store them and restore them later.
- **Session** shows who accepted your invite. You can remove someone, and the code changes.
- When someone leaves or is removed, or the host changes the code, everyone still in the session gets the new code while their app is open. If the game is running, the app waits until you close it.
- **Back to public** ends your session, or takes you out of a friend's session.
- Both people need this version. You can still share the code by hand.

**What goes to the server:** the session code used to stay on your PC. Now it is sent when you invite a friend, and only people who accepted can read it, besides you and the project's owner. If you never invite anyone, it is never sent.

### Notifications

- Windows shows a notification when you get a friend request or a session invite. Click it to open the request or the invite.
- They arrive within about 30 seconds while the app is open or minimized. With the app closed there are no notifications.
- **Requests** and **Invites** show how many are waiting, in a red badge.

### Mods

- **Add mods** opens a window to choose the file: a `.zip`, `.7z` or `.rar`, or the `.asi` or `install.xml` of a mod you already extracted. The app copies it and selects it in the list. Nothing changes in the game until you click **Install**.
- The folder options left the **Mods** tab. They are in **Settings**. Dropping files into the Mods folder still works.

## 0.3.0

Friends, copy and paste, and a new logo.

Friends passed the automated tests, but two people have not tried it together yet. If something goes wrong, please [open an issue](https://github.com/capimaso/deadeye-launcher/issues).

### Friends

- **Friends** tab: search for people by the start of their nickname, send a request, and see who is online and who has the game open.
- **Requests** tab: accept or decline the requests you get, and cancel the ones you sent. The number of waiting requests shows next to the tab.
- Accounts can now be found by nickname. The search shows only the nickname and the photo.
- While you are signed in and the app is open, your friends can see that you are online, whether the game is open, and whether you have a private session set up. The session code is never sent. To stop sharing this, sign out.
- You still share the session code by hand. One-click invites are not ready yet.

### Changed

- New logo: the outline of an eye with a red X, in the app icon and next to the name.
- The state of your mods moved from the top of the window to the **Mods** tab: red when none are installed, yellow when they are stored, green when they are installed. It now also counts mods you installed by hand.
- Your photo and nickname are now above the tabs. Click them, or press **P**, to open your profile or sign in. The account is no longer in **Settings**.
- The folder options are also in **Settings**.

### Fixed

- **Ctrl+C**, **Ctrl+X** and **Ctrl+V** work in the session code and guest name boxes. Paste a whole invite and only the code goes in.
- With **Private session** selected, **Ctrl+C** copies its code.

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
