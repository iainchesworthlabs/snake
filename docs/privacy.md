---
template: marketing.html
title: Privacy
title_tag: "Privacy: Snake"
description: "Snake collects no data about you. This page tells you which data the game keeps on your device, which permissions it uses, and when data can leave your device."
layout: prose
---
# Privacy

Last changed: 23 December 2026.

**Snake collects no data about you.** It has no accounts, no analytics and no advertising. There are two times when data can leave your device:

- On an iPhone or iPad, if you sign in to Game Center, the game sends your scores and achievements to Game Center. Game Center is a service of Apple.
- If you turn on the [profiler](#profiling), it sends timings and details of your device to a computer on your network.

<div class="icl-callout"><p><strong>Summary</strong>
The game keeps your settings, your scores and the names that you type in one small file on your device. The project receives no data from the game.</p>
<p><strong>Examine the source code</strong>
The source code is public. It is available under the GNU General Public License, version 3 or later.</p></div>

## What the game keeps

The game keeps one small file in its own folder on your device. The file contains:

- **Your settings.** The control that you use, the tilt sensitivity, the direction of the axes, the sound and music switches, the volume and the reduced motion switch.
- **Your modes.** The modes that are open.
- **Your achievements.** The achievements that you have, the total number of blueberries that you ate, and the modes in which you completed a game.
- **Your leaderboards.** The top 10 for each mode. Each line has the name that you typed, the score and the date on which the game ended. A name can have 12 characters or less: the letters A to Z and spaces.
- **Your last three names.** You can use one again.

The file does not contain a device identifier, a location or contacts. The only names in it are the names that you type for the leaderboard. The Developer screen (see [Profiling](#profiling)) has switches. If you change one, the game keeps it in a second small file in the same folder.

On the ESP32-P4 board, the game keeps the same data in the memory of the board.

## What leaves your device

Without Game Center and the [profiler](#profiling), no data leaves your device. The game has no code of its own that connects to the internet.

### Game Center

Game Center is only on iPhone and iPad. If you sign in to Game Center on the device, the game sends this data to Apple:

- The score and the mode of each game that you complete. Game Center shows the score on the leaderboard of that mode, with your Game Center player name.
- The achievements that you have on the device.
- Your progress to 100 and 1,000 blueberries, as a percentage.

The game does not send other data to Game Center. It does not read your name or email address. The project receives no data.

If you get an achievement offline, or when you are not signed in, the game sends it later. It sends all achievements each time that you start the game and are signed in. Game Center gives them to the player who is signed in at that time. If the game cannot send a score because there is no connection, it does not try again.

If you do not sign in, the game sends no data to Game Center. Game Center can ask you to sign in. The leaderboards on the device do not change.

The privacy policy of Apple applies to the data in Game Center. To stop, sign out of Game Center in the iOS Settings app.

### The source page

The About screen has a button that opens the source page of the game in your browser. Your browser then connects to that page. The game sends no data to it.

### Profiling

Snake has a profiler for the persons who develop the game. The Tracy program, on a computer on the same network, can read how much time each part of the game uses. When a computer connects, the profiler sends this data to it:

- Timings, and the names of the parts of the game.
- The processor, the memory and the system version of your device.
- The name of your device and the name of the user account, if the system gives them.

The profiler does not send your scores, your settings or the names on the leaderboard. While it is on, the game also announces itself on that network. The profiler does not use the internet.

- **App Store and computer versions:** the profiler is off. To turn it on, tap the version on the About screen five times, open Developer, and turn on Profiling.
- **TestFlight test versions:** the profiler is on. You can turn it off on the same screen.
- **Android:** there is no profiler.

## Permissions

- **iPhone and iPad:** the game asks for no permissions if the profiler is off. If [profiling](#profiling) is on, iOS asks if the game can use your local network. The game operates correctly if you do not allow it. Game Center can ask you to sign in. The game sees only that you are signed in. The tilt control reads the motion sensor, and no permission is necessary for this. The game uses the data to steer the snake and does not keep it.
- **Android:** the game asks for one permission, to vibrate. Android gives this permission when you install the game. It gives the game no access to your data. The game does not use the app backup of Android, thus the file stays on the device.
- **Computers:** the game asks for no permissions. If you turn on profiling, the firewall of your system can ask you about it.

The game does not use your camera, microphone, location, photos or contacts.

## How to delete your data

- To clear the scores of one mode, open Settings and select Reset a leaderboard. The game asks you to confirm.
- To delete the file on a phone or tablet, remove the game. On a computer, delete the data folder of the game.
- Apple controls the scores and achievements in Game Center. To delete them, use the Game Center settings in the iOS Settings app.

## Children

The game does not ask for personal data. A player can type any letters as a name for the leaderboard. The name stays on the device.

## Changes

If this page changes, the date at the top changes. If you have a question, see [Support](support.md).
