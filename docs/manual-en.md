# Joy Launcher (Android) manual

The Android version of Joy Launcher for the Switch. Screens and themes are the same; how games are started and a few Android-specific things differ.

![Categories](images/en_01_categories.png)

## 1. Install and first start
1. Download `JoyLauncher.apk` of the Android release (tag `android-v…`) from [Releases](https://github.com/JyJyLab/JoyLauncher/releases) and install it (Android 7.0 or later, arm64 devices). For new versions, **Options → Check for updates** offers **[A] Download & install**: the app downloads the apk (SHA-256 checked) and opens the installer; settings and themes stay (since 1.6.3). The first time, the «Install unknown apps» setting opens — allow it and press [A] again. If that fails, **[X] Open in browser** and install `JoyLauncher.apk` from the release page yourself. It also checks at start (`auto_update=off` in `settings.txt` turns that off).
2. On first start a screen explains that **access to all files on the storage** is required. Press any button or the screen to open the settings → **allow Joy Launcher** → go back and it continues.
   - It is needed to read your ROM folders and to keep settings and themes in the `JoyLauncher` folder at the root of the storage.
   - On Android 10 or earlier the storage permission dialog is shown instead.
3. The five stock themes are unpacked into `JoyLauncher/themes` on first start.
4. Then the **ROM folders** window opens.
   - If ROM folders were found automatically (internal / SD card) they are listed: **A = use these** (saved in `roots.txt`, automatic search stays on) · **B = choose myself**
   - Choose myself: the Android **file manager (folder picker)** opens. Go into your ROMS folder and tap **Use this folder → Allow**; the place is saved in `roots.txt` and the game list is read at once (the number of games is shown). Choosing yourself **turns the automatic search off so only the chosen folders are used** (turn it back on in Options → ROMs & apps → ROM folders)
   - With nothing found: A = choose in the file manager, B = later
   - On Android 11+ the top of a storage, the top of Download and the Android folder cannot be picked (system rule) — pick a folder inside (e.g. `Roms`). Cloud places such as Google Drive cannot be used
   - Devices where the file manager does not open get the in-app browser instead (pick a folder showing "n system folders (GBA, NDS …)")

## 2. Folders
Settings and themes are in **`/JoyLauncher`** at the root of the internal storage (`/storage/emulated/0/JoyLauncher`). Edit them freely with a file manager or from a PC.

| File / folder | Contents |
|---|---|
| `themes/<theme>/` | themes (same syntax as the Switch version) |
| `settings.txt` | settings (theme, language, sound choice / BGM, effects, preview videos, A/B swap, on-screen controller) |
| `roots.txt` | ROM folders, one per line. `auto=off`, `esde=<ES-DE folder>` |
| `emulators.txt` | emulator per ROM folder / category / system |
| `game_emu.txt` | per-game emulator (emulator name, tab, ROM path; 1.8.0+) |
| `custom_systems/` | new systems and emulators (`es_systems.xml`, `es_find_rules.xml`, ES-DE syntax) |
| `app_favorites.txt` · `favorites.txt` | App Favorites · game favorites |
| `categories.txt` · `categories/` | custom categories and their images |
| `bgm/` | Common BGM (mp3, ogg). Theme BGM goes in `themes/<theme>/bgm/` |
| `cache/` | app icons |
| `launch_log.txt` | recent launches (which emulator was chosen and why) |
| `crash_log.txt` | crash log: after an unexpected exit the next start records the cause (Android 11 or later) and the last log lines |

## 3. ROM folders
Found automatically:
- `ROMs` / `Roms` / `roms` and `Emulation/roms` at the top of the internal storage and SD cards or one level below (e.g. `/JY_Data/Roms`)
- a top-level folder holding two or more system folders (`GBA`, `NDS`, `SNES` …), e.g. `/Games/GBA` and `/Games/NDS` → `/Games`
- the game folders of Pegasus (`pegasus-frontend/game_dirs.txt`)
- the ROM folder in the ES-DE settings (`ES-DE/settings/es_settings.xml`)

For other places choose them in Options → ROMs & apps → **ROM folders** (section 1, step 4) or add lines to `/JoyLauncher/roots.txt` (e.g. `/storage/1234-ABCD/Games`; a single system folder such as `/storage/emulated/0/MyFolder/GBA` works too). `auto=off` turns the automatic search off.

Game lists are read in three ways, mixed per folder:
1. **Pegasus**: `metadata.pegasus.txt` in the folder
2. **ES-DE**: `gamelist.xml` in the folder, or `ES-DE/gamelists/<folder>/gamelist.xml` with `ES-DE/downloaded_media`
3. **No list**: the folder name gives the system; files with that system's extensions are games

After adding or removing ROMs, images or videos use **Options → ROMs & apps → Refresh game list**.

- Box art and screenshots can be png, jpg or **webp** (e.g. `media/<game>/boxFront.webp` of JoiPlay packs for Pegasus). `\n` in descriptions becomes a line break, and Japanese/Chinese characters missing from the launcher font are drawn with the device's CJK font.

### Preview videos
When the selected game has a preview video it starts after a moment in place of the screenshot and loops. Until it appears the screenshot (or the box art) is shown.
- Where videos are found: Pegasus `assets.video`, `<video>` in `gamelist.xml`, ES-DE `downloaded_media/<system>/videos`, and in the ROM folder `media/<game name>/video.mp4` or `<game name>.mp4` in `videos/`, `snap/`, `media/videos/` (mp4, mkv, webm … whatever the device can play)
- The video has sound only when "Video sound" is chosen in **BGM / sound (X)**; with a BGM choice it plays silently (chapter 7).
- The video stops while a window (Options, Manage App Favorites …) is open and when a game is started.
- **Options → Theme settings → Preview videos** turns them on and off (`video=on/off` in `settings.txt`).

## 4. Starting games: how the emulator is chosen
There are **no system limits**. All games are shown and the emulator is chosen when a game is started.

0. **Per game (1.8.0+)** — in a game list press Y → «This game» → «Emulator for this game» (highest priority; if that emulator is gone, the next step is used)
0. **What `emulators.txt` says** (looked up by ROM folder → category → system name)
1. **The launch command in the Pegasus metadata** (`launch: am start …`), used as it is.
   - If that app is not installed, another build of the same emulator is used (e.g. RetroArch 64-bit ↔ plain).
   - If it is not an `am start` command (packs made for the Switch or Linux), RetroArch is started with the core named there.
2. **ROM folder name → system → installed emulator** (the ES-DE way)
   - A RetroArch core seen in your ROM packs is used if there is one; otherwise the first installed emulator in the system's list (ES-DE order).
   - For PS1, PS2, PSP, N64, NDS, 3DS, GC, Wii, Saturn and Dreamcast an installed standalone emulator (DuckStation, NetherSX2, PPSSPP …) is preferred over RetroArch.
   - When one emulator has several launch modes, the one matching the file is used (PS3: ISO / directory / game serial; Windows: .steam / .epic …).
   - Folder names: ES-DE names (`psx` `ps2` `switch` `n3ds`), short names (`PS1` `FC` `SFC` `MD`), names like `PS2 (USA)`, `FBNEO ACT`, `Sony PlayStation 2`.
   - The alternative emulator in ES-DE game lists (`altemulator`) is respected.

Without an emulator the launcher tells you so when you start the game ("No … emulator is installed (supported: …)").

### Changing the emulator
**This game (1.8.0+).** Press **Y** in a game list: «This game: <name>» appears at the top of the options (not for app favorites).
- **Emulator for this game**: Not set (folder / system setting) or one of the system's emulators. Saved in `/JoyLauncher/game_emu.txt`.
- **Delete this game's ROM…**: choose «ROM files only» or «ROM + this game's images and video», then press **A** again in the confirmation (cannot be undone). Paired files go too: cue → bin, m3u → discs, gdi → tracks, ccd → img/sub, mds → mdf (inside the ROM folder only). Images / video are deleted only when named like the ROM or inside a folder named like the ROM. Favorites, play counts, the per-game emulator and the saved list are cleaned; gamelist.xml / metadata.pegasus.txt entries are left as they are. On some devices the external SD card cannot be written; the launcher then tells you and nothing is removed from the list.

**Options (Y) → ROMs & apps → Choose emulator** sets the emulator for the current category (on the game screen: the ROM folder of the selected game). The choice is saved in `emulators.txt`, which can also be written by hand:
```
psx=DuckStation (Standalone)
snes=snes9x
switch=am start -n dev.eden.eden_emulator/org.yuzu.yuzu_emu.activities.EmulationActivity -a android.nfc.action.TECH_DISCOVERED -d {file.uri}
ps2=%EMULATOR_NETHERSX2% %ACTION%=android.intent.action.MAIN %EXTRA_bootPath%=%ROMSAF%
hiddenfolder=none
```
Left: ROM folder, category or system name. Right: an emulator name (a part is enough) / a Pegasus-style command / an ES-DE-style command / `none`.
Pegasus variables: `{file.path}`, `{file.uri}` (file provider), `{file.documenturi}` (SAF document), `{file.name}`, `{file.basename}`, `{file.dir}`.

### Emulators that use storage access (SAF)
DuckStation, NetherSX2, Dolphin, Azahar, PPSSPP and others receive the game as a "document address". **Add the system's ROM folder as a game folder inside the emulator once** (the same requirement as with ES-DE and Pegasus). Add the system folder (e.g. `ROMs/ps2`), not the whole ROM folder.

### Adding systems and emulators
Put `es_systems.xml` and `es_find_rules.xml` with the ES-DE syntax in `/JoyLauncher/custom_systems/`. Files in `ES-DE/custom_systems` are read as well.

## 5. Controls
| Button | Categories | Games |
|---|---|---|
| A | open | play |
| B | exit (asks) | back to categories |
| X | BGM / sound | BGM / sound |
| Y | options | options |
| L · R | | previous / next category |
| ZL · ZR | | view: all → favorites → recently played |
| − (SELECT) | | favorite on / off |
| + (START) | exit (asks) | exit (asks) |

Android's **Back** equals B.
- **Button names**: `+` `−` for Nintendo controllers, `START` `SELECT` for the others.
- **Swap A and B** (Options → System settings): B selects and A cancels; the button names on screen follow.

### Touch (2.0.1+)
Always available, also with a controller connected.
- Drag a list to scroll it (flick to glide). In text game lists the selection bar follows the drag and the list scrolls only when the bar reaches the edge. Tap an item to select it, tap the selected item again to open / play. Long press = options (Y).
- In the game list, swipe across the list direction for the previous / next category. Tap a button in the bottom hint (`[B] Categories` …) to press it.
- Menus: tap a row to run it, use ◀ ▶ on the selected row to adjust, tap outside to close. In the theme and app lists the first tap selects and the second runs.

## 6. On-screen controller
Touch buttons appear when no controller is connected and hide when one is. From 2.0.1, touching the screen no longer brings them up while a controller is connected. **Options → System settings → On-screen controller**: Auto / Always / Off.

## 7. Sound: BGM and video sound
**X** opens **BGM / sound** (the same item is in Options → System settings). Only **one** of these is heard at a time; BGM and video sound never play together.

![BGM / sound](images/en_03_sound.png)

| Choice | What plays |
|---|---|
| Common BGM | mp3/ogg in `/JoyLauncher/bgm`, the same songs with every theme |
| Theme BGM | mp3/ogg in the `bgm` folder of the theme in use (`/JoyLauncher/themes/<theme>/bgm`). It follows the theme; a theme without songs is silent |
| Video sound | the sound of preview videos (chapter 3); no BGM |
| Silent | nothing |

- The same window has BGM volume (◀ ▶, steps of 10%), order (in order / shuffle) and next song.
- If a choice shows 0 songs, add files to that folder and open the window again. No music is included.
- Theme BGM works the same way in the Switch version (1.2.0 or later), so themes with BGM are shared as they are.
- Settings file: `sound=common/theme/video/off`, `bgm_volume=0-100`, `bgm_shuffle=on/off` (an old `bgm=on` becomes Common BGM).

## 8. App Favorites
**Options (Y) → ROMs & apps → Manage App Favorites** opens the list of installed apps: A opens the app, −(SELECT) adds it to or removes it from **App Favorites**, which is shown at the top of the categories.
(It takes the place of "Homebrew Favorites" of the Switch version. Themes use the image name `hbfav`; `appfav` is used first if present.)

## 9. Options (Y)
![Options](images/en_02_options.png)

The top of the Options window holds three groups plus Language, Check for updates and Exit. On a group (▶) A opens it and B goes back to the top. Windows opened from a group (theme list, ROM folders, apps, emulators, BGM) return to that group when closed with B. Y closes Options.

- **ROMs & apps**: Refresh game list · ROM folders ("ROM folders in use: n registered + m found" at the top; + Add folder (file manager); + Add folder (browse in the app — when the file manager does not work); automatic search on/off; registered folders — X removes; automatically found folders — A registers; internal, SD card and other places together, saved in `roots.txt`) · Manage App Favorites (chapter 8) · Choose emulator (chapter 4)
- **Theme settings**: Choose theme (select, delete, download the stock themes, receive from PC) · Screen effects · Preview videos · Receive themes from PC (FTP)
- **System settings**: BGM / sound (same as X, chapter 7) · Swap A and B · On-screen controller
- Language · Check for updates · Exit

- **Search games by name / Sort games** (2.0.1+): search covers all categories and ignores spaces, case, punctuation and word order; B returns to where you were. Sort by name, recently played, most launched or play time.
- **Play time** (2.0.1+): time from starting a game until you return to the launcher, shown under Y → "This game". Device sleep is excluded, time spent in other apps before returning is included, at most 12 hours per session.
- **Back up · restore saves** (2.0.1+): copies saves from well-known emulator folders in shared storage to `/JoyLauncher/backup/<date_time>/`. Current saves are backed up before a restore; the latest 5 manual and 5 automatic backups are kept. Emulators that save in `Android/data` cannot be read on Android 11+, and 3DS saves and RetroArch saves kept in ROM folders are not included.

## 10. Themes (compatible with the Switch version)
The theme syntax is the same. Themes from the Switch version work here as they are, and the other way round.
- Guides: [theme-guide-en.md](theme-guide-en.md), [theme-layout-en.md](theme-layout-en.md)
- `[+]` `[-]` `[A]` `[B]` in hints follow the controller and the settings, also in hints written by a theme.
- "Homebrew menu" in hints of Switch themes is shown as "BGM" (what X does here).
- A `bgm` folder inside a theme folder is that theme's BGM (chapter 7).
- For systems the Switch version does not have (ps2, n3ds, switch, ps3 …) use the ES-DE system names for the images (`backgrounds/ps2.jpg`).

## 11. Troubleshooting
| Problem | Check |
|---|---|
| No games found | press **A** on that screen to choose the ROM folder (section 1, step 4), or check the ROM folder place and name (section 3) / `roots.txt`; the all-files permission. Added ROMs are picked up at the next start (Options → ROMs & apps → Refresh game list to see them at once) |
| The emulator opens but not the game | Is the system's ROM folder added as a game folder in the emulator (chapter 4)? Options → ROMs & apps → Choose emulator |
| RetroArch opens but the game does not run | Is that core installed in RetroArch? Pick another one in Choose emulator |
| Which emulator was used? | `/JoyLauncher/launch_log.txt` |
| The launcher closed suddenly | start it again and see `/JoyLauncher/crash_log.txt` (attach it to bug reports) |
| Select / cancel are the wrong way round | Options → System settings → Swap A and B |
| New games do not appear | Options → ROMs & apps → Refresh game list |
| No preview video | Is Options → Theme settings → Preview videos on? Check the video's place and name (chapter 3) and refresh the game list. Formats the device cannot play show the screenshot only |
