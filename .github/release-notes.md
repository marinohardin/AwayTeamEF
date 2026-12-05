**AwayTeamEF @VERSION@**: *Star Trek: Voyager – Elite Force* for **Mac, Windows and Linux** (Steam Deck too), with **co-op for the single-player campaign**, Holomatch multiplayer and the full single-player game. Formerly "Elite Force (Marino's Build)".

> **No game data is included.** You need your own copy of the game (GOG, Steam, or CD + 1.2 patch).

### Downloads
| Platform | File | How to start |
|---|---|---|
| **Mac** (Apple Silicon) | **EliteForce-MacOS-Marino-@VERSION@-arm64.dmg** (or the .zip) | Drag the app to Applications and open it. Signed and notarized by Apple. |
| **Windows** (64-bit) | **EliteForce-Marino-@VERSION@-setup.exe** (installer) or **EliteForce-Marino-@VERSION@-windows-x64.zip** | Run the installer, or unzip anywhere and run EliteForce.exe. **Not code-signed yet:** if SmartScreen warns, choose "More info", then "Run anyway". |
| **Linux** (x86_64, Steam Deck too) | **EliteForce-Marino-@VERSION@-x86_64.AppImage** | `chmod +x` it and run it. |

> **Windows:** if Windows reports "Bad Image … 0xc0e90002", Smart App Control is blocking the unsigned build. Code signing will be in a future build. You may have to search for how to work around this.

The launcher on each platform helps you point the game at your data. **Every platform plays co-op with every other**: a Mac can host a Windows PC or a Steam Deck, and the other way round. Both players need 1.5.0 or later: 1.5.2 plays co-op with 1.5.0 and 1.5.1.

## What's new in @VERSION@

### Highlights
- **Meta Quest 2 (experimental alpha).** Play the campaign, co-op and Holomatch in VR as a standalone Quest app, no PC needed. It's new and has had little testing on real headsets, so keep a backup of your saves. It's a separate APK on this release: see the [Quest install guide](https://github.com/marinohardin/AwayTeamEF/blob/main/docs/vr/INSTALL-QUEST.md).

### Linux & Steam Deck
- **Update Now.** The Linux launcher downloads the new version itself, shows its progress, checks it against GitHub's checksum and replaces the AppImage, then restarts. On a Steam Deck in Gaming Mode there's no browser or Desktop Mode trip any more. (This helps from the next update on: getting 1.5.2 is still the old way.)
- **A calmer right stick.** On the Deck, the look stick turns at half its old top speed and small tilts turn slowly for aiming. Change it with the launcher's new **Controller look** slider (single player and Holomatch) or single player's Gamepad look.
- **The sticks and trackpad work in menus.** Either stick moves the menu cursor; A or pressing the trackpad clicks. Steam's default Deck layout makes the right trackpad a stick, so it moves the cursor too. A tap on the touchscreen clicks exactly where you touch.
- **The controller works in the launcher.** The sticks and trackpad move the pointer, A or a trackpad press clicks, B closes a dialog, and the D-pad scrolls. Drag the page with a finger to scroll it.
- **The on-screen keyboard stops popping up** every time a menu opens in Gaming Mode. Press Steam+X when you want it, to type a save name.
- **No extra smoothing on a mouse trackpad** in play. For aim that follows your finger exactly, set the right trackpad to **As Mouse** in the game's Steam controller layout.

### Single player & everyone
- **Saves replace an older save of the same name on Windows.** Quicksave, autosave checkpoints and the holodeck's exit save used to keep the first file ever written, so `load quik` brought back an old game and leaving the VOY13 holodeck could strand you. They now overwrite, and a save that can't be written says so in red in the console.
- **Quicksave tells you it worked.** "Game Saved" shows on screen, and the Load menu lists it as "Quicksave - <map>". Saves are also sorted by date correctly across a new year.
- **The Infiltration disguise comes off.** After the Scavenger mission you're back in the Hazard suit, even if you reloaded while disguised. Games that kept the disguise into later missions are repaired when the next level starts. A save made while still disguised in that mission keeps the disguise, as it should.
- **Leaning is smooth.** The lean moves every frame instead of in steps, on high-refresh displays especially.
- **Music changes mid-level play the right track** instead of restarting the level's first one, and model changes during play show at once.

### Co-op
- **1.5.2 plays with 1.5.0 and 1.5.1.** The save and disguise fixes apply when the host runs 1.5.2; smooth lean applies on each player's own screen.

Thanks to **Noah Metzger (Chomenor)** for cMod's game modules, used by Holomatch.
