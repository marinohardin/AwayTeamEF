**AwayTeamEF @VERSION@**: *Star Trek: Voyager – Elite Force* for **Mac, Windows and Linux** (Steam Deck too), with **co-op for the single-player campaign**, Holomatch multiplayer and the full single-player game. Formerly "Elite Force (Marino's Build)".

> **No game data is included.** You need your own copy of the game (GOG, Steam, or CD + 1.2 patch).

### Downloads
| Platform | File | How to start |
|---|---|---|
| **Mac** (Apple Silicon) | **EliteForce-MacOS-Marino-@VERSION@-arm64.dmg** (or the .zip) | Drag the app to Applications and open it. Signed and notarized by Apple. |
| **Windows** (64-bit) | **EliteForce-Marino-@VERSION@-setup.exe** (installer) or **EliteForce-Marino-@VERSION@-windows-x64.zip** | Run the installer, or unzip anywhere and run EliteForce.exe. **Not code-signed yet:** if SmartScreen warns, choose "More info", then "Run anyway". |
| **Linux** (x86_64, Steam Deck too) | **EliteForce-Marino-@VERSION@-x86_64.AppImage** | `chmod +x` it and run it. |

> **Windows:** if Windows reports "Bad Image … 0xc0e90002", Smart App Control is blocking the unsigned build. Code signing will be in a future build. You may have to search for how to work around this.

The launcher on each platform helps you point the game at your data. **Every platform plays co-op with every other**: a Mac can host a Windows PC or a Steam Deck, and the other way round. Both players need 1.5.0 or later: @VERSION@ plays co-op with 1.5.0, 1.5.1 and 1.5.2.

## What's new in @VERSION@

### Everyone
- **Light flares hold steady.** The glow around lights could flicker for a frame or more while you moved, most of all at high frame rates. It now stays steady, as in the original game.
- **"Game Saved" shows while you play.** 1.5.2 was meant to add this message for quicksaves, but it stayed hidden during play. It now appears for two seconds and fades out.
- **The pause menu no longer blinks as it opens.** It used to show for one frame, vanish for one, then come back.

### Linux & Steam Deck
- **Quit brings you back to the launcher** when "Start the last mode automatically" is on. Before, the game started again straight away, so there was no way back to the launcher.

### Meta Quest 2 (experimental alpha)
- **Play the campaign, co-op and Holomatch in VR** as a standalone Quest app, no PC needed. It's still new and has had little testing on real headsets, so keep a backup of your saves. It's a separate APK on this release: see the [Quest install guide](https://github.com/marinohardin/AwayTeamEF/blob/main/docs/vr/INSTALL-QUEST.md).

### Co-op
- **@VERSION@ plays with 1.5.0, 1.5.1 and 1.5.2**, in either direction. The fixes above apply on each player's own copy.

Thanks to **Noah Metzger (Chomenor)** for cMod's game modules, used by Holomatch.
