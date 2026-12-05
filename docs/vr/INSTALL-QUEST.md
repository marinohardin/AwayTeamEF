# AwayTeamEF on Meta Quest 2 (experimental alpha)

> **Experimental alpha.** The Quest build is new and has had little testing on real headsets. Expect rough edges,
> and keep a backup of your saves (step 4). Known issues are listed in [QUEST.md](QUEST.md#known-issues).

AwayTeamEF for Meta Quest plays *Star Trek: Voyager – Elite Force* in VR: the single-player campaign, co-op and
Holomatch. It's a standalone Quest app, so no PC is needed while you play.

**You'll need:**
- A Meta Quest 2. Quest 3 and 3S should work but haven't been tested.
- A computer (Windows, Mac or Linux) and a USB-C cable that carries data, for the install.
- Your own copy of Elite Force: the CD (as an `.iso`, or `.bin` + `.cue` image), an installed copy's `BaseEF` folder
  (patched to 1.2), or GOG's installer. **No game files are included.** The Expansion Pack is optional.

## 1. Turn on developer mode (once)

Apps from outside the Meta store need developer mode.

1. Sign in at [developer.oculus.com](https://developer.oculus.com) with your Meta account and create an
   organization (any name). Meta may ask you to verify the account first.
2. In the **Meta Horizon** phone app: **Devices** → your headset → **Headset settings** → **Developer mode** → on.
3. Restart the headset.

## 2. Install the app

1. Install [SideQuest](https://sidequestvr.com/setup-howto) (the free desktop app) on your computer.
2. Connect the Quest with the USB-C cable. In the headset, accept **Allow USB debugging** and tick
   **Always allow from this computer**.
3. Download `AwayTeamEF-Quest-<version>-arm64.apk` from the release page and drag it onto SideQuest's
   **Install APK** button (the box with an arrow, top right).

To update later, install the new APK the same way. Your game files, settings and saves stay.

If you prefer the command line, `adb install -r AwayTeamEF-Quest-<version>-arm64.apk` does the same.

## 3. Copy your game onto the Quest

With the Quest still connected, copy **one** of these into the headset's **Download** folder:

| What you have | What to copy |
|---|---|
| The game's CD (and/or the Expansion Pack's CD) | An image of each CD: `.iso`, or `.bin` with its `.cue` |
| An installed copy (GOG, Steam or CD, patched to 1.2) | Its `BaseEF` folder |
| GOG | GOG's Windows installer (`setup_….exe`) |

- **Windows:** the Quest appears in File Explorer as **Quest 2**: open *Internal shared storage* → *Download*.
- **Mac:** use SideQuest's file browser (the folder icon), or Android File Transfer.
- **Linux:** the Quest appears as a phone (MTP) in your file manager, or use SideQuest's file browser.

You can unplug the cable afterwards.

## 4. First start

1. In the headset, open the **App Library**, set the filter at the top to **Unknown Sources**, and start
   **AwayTeamEF**.
2. Under **Game Files**, choose **Add Game Files…** (or **Choose…** on the first run), then pick the image, folder
   or installer from *Download*. The game files are copied into the app (about 600 MB).
3. When the pak chips turn green, you're ready. The Expansion Pack line says whether it was found. You can now
   delete your copy in *Download*.
4. Set your **Player name**. It's used in Holomatch and co-op.
5. Under **Saves & Settings**, choose **Choose Folder…** and pick or create a folder such as
   `Documents/AwayTeamEF`.

> **Uninstalling the app deletes its folder, including your saves.** The backup folder keeps a copy of your saves
> and settings (never the game files); it's updated every time you return to the launcher. After a reinstall, use
> **Restore…** and pick the same folder.

## 5. Play

- **Single Player:** the campaign and the Virtual Voyager.
- **Co-op → Host:** start or load a mission; a friend joins as player 2.
- **Co-op → Join…:** type the host's address on the number pad, or use **Search Local Network**. Choose your
  character and gender there.
- **Holomatch → Browse Servers:** tap a server to join it. **Play Holomatch** opens the game's own menus.

Quitting from the game's menu returns to the launcher.

### Controls

| Control | Single player and co-op | Holomatch |
|---|---|---|
| Weapon-hand trigger / grip | Fire / alt fire | Fire / alt fire |
| Off-hand trigger / grip | Jump / crouch | Jump / crouch |
| Left stick | Move | Move |
| Right stick | Turn; up and down change weapon | Turn; up and down change weapon |
| A | Use | Use |
| X | Skip a cutscene | Use your item |
| B | Weapon wheel | Weapon wheel |
| Y | Mission objectives | Scores |
| Menu button | Pause menu | Menu |

Aim with your hand: the laser and dot show where shots land. Real crouching and leaning work. In menus, point
with your hand and pull the trigger. Left-handed players: set `vr_leftHanded 1`.

### Playing with others

- **Co-op** works with AwayTeamEF 1.5.0 or later on Mac, Windows and Linux, in either direction.
  When a desktop player hosts, the Quest player's shots go straight ahead of their body rather than from the
  hand, and their lean isn't shown.
- **Holomatch** works on any Elite Force server, including servers running cMod (bundled, with thanks to
  Noah Metzger). Other players see you as a normal player.

## If something goes wrong

- Nothing happens after the logo: check that the game files were imported (the launcher's *Game Files* box).
- The app won't appear in the library: set the filter to **Unknown Sources**.
- To report a problem, capture the log while it happens and attach it:

  ```
  adb logcat -s VoyagerSP AwayTeamEF > quest-log.txt
  ```

  (SideQuest's log viewer works too.) Stop it with Ctrl-C.
