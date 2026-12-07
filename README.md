# Star Rift

**v1.1** — A top-down space shooter built with [raylib](https://www.raylib.com/) (C++17). Fight through escalating rift waves, draft run upgrades from scrap, survive asteroid fields, defeat faction bosses and the Furnace, then spend credits on ships and hangar upgrades.

## Requirements

- macOS
- Homebrew
- Xcode command-line tools (`g++`)

## Build & Run

```bash
brew install raylib
make build    # compiles to ./game
make run      # builds if needed, then launches
make clean    # removes the binary
```

The build script looks for raylib via `brew --prefix raylib`. If the build fails, confirm raylib is installed and try `make build` again.

**Release build** (strips dev-only settings and console debug output from the binary):

```bash
STAR_RIFT_RELEASE=1 make build
```

**Dev mode at launch** (enables debug settings immediately):

```bash
./game --dev
```

### Gamepad

If raylib recognises your controller, use the left stick to steer. Hold LT while steering with the left stick to turn faster. D-pad Left/Right still turns slowly. Push the right stick up to boost or down to brake. Press Start to pause. Firing stays automatic for laser-equipped ships. For ships with a quick turn, use the top face button. Use the left stick or D-pad to navigate, A to confirm, and B to go back. On the run summary, X restarts. Press Y on the main menu to open the gamepad controls. The D-pad also works in Settings and the Hangar. In the Hangar, press A to buy or toggle the highlighted upgrade.

## Project Layout

[Jump to quick file links](#quick-file-links).

```
main.cpp              Entry point and screen routing
header/               Headers grouped by core, ui, gameplay, meta
src/core/             Save data, audio, textures, difficulty
src/ui/               Menus, overlays, run summary, pause menu
src/gameplay/         Player, enemies, lasers, asteroids, game loop
src/meta/             Credits, hangar upgrades, card draft, run history
.venv/bin/            Build, run, and clean scripts invoked by make
```

## Display

Star Rift opens in borderless fullscreen and scales a 1440 × 810 (16:9) playfield to fit your display without stretching. On 16:9 monitors and TVs it fills the screen; other aspect ratios get decorative padding outside the playable area. Press **F11** (or **Fn + F11**) to switch to a resizable window.

## Controls

Press **C** on the main menu (or **P → Controls** in-game) for the full controls overlay.

| Context | Keys | Action |
|---------|------|--------|
| Any screen | F11 (Fn + F11 on some Macs) | Toggle between borderless fullscreen and a resizable window |
| Main menu | W / S | Navigate options |
| Main menu | Enter | Select |
| Main menu | C | Toggle controls overlay |
| Main menu | Esc | Quit |
| Ship selection | A / D, arrows | Browse ships |
| Ship selection | W / S | Change difficulty |
| Ship selection | Enter | Confirm ship |
| Ship selection | Backspace | Back to menu |
| In-game | Q / E | Heavy rotate |
| In-game | A / D | Light rotate |
| In-game | S | Brake |
| In-game | Left Shift | Boost |
| In-game | Automatic | Fire lasers (50% rate while braking; 75% with Brake Barrage) |
| In-game | A (controller) / Space | Drop a bomb |
| In-game | P | Pause |
| In-game | Backspace | Return to menu |
| Pause menu | W / S | Navigate options |
| Pause menu | Enter | Select |
| Pause menu | P | Resume |
| Card draft | A / D, arrows | Browse cards |
| Card draft | 1–4 / Enter | Pick upgrade |
| Card draft | Click | Pick highlighted card |
| Run summary | R | Restart run |
| Run summary | M | Return to menu |
| Run summary (victory) | C / Enter | Continue endless (Rift only) |
| Hangar | 1–8 | Purchase or toggle upgrade |
| Collections | A / D | Browse ships |
| Collections | Enter / Space | Purchase ship |
| Run history | A / D | Switch Rift / Asteroids tab |
| Run history | W / S | Browse entries |
| Settings | W / S | Navigate options |
| Settings | A / D | Adjust value |
| Settings | ` (grave) | Toggle debug mode |
| Sub-screens | Backspace | Back to menu |

## Game Modes & Screens

### Main Menu

Six options: **Rift Fight**, **Asteroids Mode**, **Hangar**, **Collections**, **Run History**, and **Settings**.

Above the menu you'll see:
- **Credits** (top right)
- **Rift Victories** — Furnace wins in Rift Fight
- **Asteroids Victories** — sector-secured wins in Asteroids Mode
- A **credit-goal nudge** pointing toward the next affordable hangar upgrade or ship unlock

### Rift Fight

The main survival mode. Enemies and asteroids spawn in escalating waves (15 seconds for waves 1–5, 25 for 6–10, and 35 from wave 11 onwards). The HUD counts down to the next wave, and a brief banner announces it. Boss waves wait for the boss to be defeated. Score is kills; survival time is tracked separately for records. Pick a difficulty before launch:

| Difficulty | Effect |
|------------|--------|
| **Rift** | Standard spawn rate and enemy cap |
| **Surge** | ~1.4× spawn rate, +1 enemy cap |
| **Collapse** | ~1.8× spawn rate, +2 enemy cap |

**Wave HUD** — The wave display shows your current wave plus milestone markers for **Boss 10** and **Finale 20** (highlighted as you approach each).

**Asteroid fields** — Each non-boss wave has a ~15% chance to become an asteroid field instead of a combat wave. Fields follow the same wave timer but spawn heavier asteroid pressure, with an "Asteroid Field" announcement.

**Card draft** — Collect scrap during a run. Every 100 scrap (then every +10 after each draft), the game pauses and offers four upgrade cards. One slot is always a full hull repair; the other three are random upgrades from Common through Legendary rarity. Trade-off legendaries show a warning on the card. Picking a card clears your scrap and triggers a brief EMP pulse.

**Boss waves**

| Wave | Boss | Notes |
|------|------|-------|
| 10 | Mini-boss | Rebellion pilots face the **Rivet Sickle**; Empire pilots face the **Iron Caravan** |
| 20 | **Furnace** | Final boss — destroy it to win |

Both bosses have a named health bar. Wave 10 has 250 HP and up to 16 ships at once on Rift difficulty; wave 20 has 1,800 HP and up to 20. Reinforcements arrive in pairs when there is room, with higher caps on Surge and Collapse.

After victory, the run summary offers **Continue endless** (waves keep climbing past 20 with escalating pressure), **Restart**, or **Return to menu**. Victory credits are locked in when you win; endless play is for glory and high scores.

Runs earn credits and are logged in Run History with wave, kills, scrap, upgrades picked, **VICTORY** status, and a full credit breakdown.

### Asteroids Mode

Classic asteroid-dodging mode with screen wrap on the Y axis. No enemy ships — just asteroids at a faster spawn rate. Difficulty still affects asteroid spawn speed. High score is points-based. No card draft in this mode.

**Victory HUD** — The score panel shows live progress toward all three win conditions:

- Time: `current / 5:00`
- Score: `current / 5,000`
- Clears: `current / 100`

**Victory** — End a run in victory (with credits) by reaching **any one** of:

- 5 minutes survived
- 5,000 points
- 100 asteroids cleared

Wins are tracked on the main menu (**Asteroids Victories**) and in Run History as **SECTOR SECURED**.

### Hangar

Spend credits on eight permanent upgrades. Press the numbered key to purchase; owned cosmetic items can be toggled on or off.

| # | Upgrade | Cost | Effect |
|---|---------|------|--------|
| 1 | Neon Trail | 500 | Cosmetic engine exhaust |
| 2 | Gold Hull | 750 | Cosmetic gold ship tint |
| 3 | Reinforced Frame | 1,000 | Permanent +5 max hull |
| 4 | Crimson Hull | 850 | Cosmetic crimson ship tint |
| 5 | Ion Trail | 650 | Cosmetic ion engine exhaust |
| 6 | Overcharged Cells | 1,250 | Permanent +1 laser damage |
| 7 | Magnetic Scoop | 1,100 | Permanent +30% pickup radius |
| 8 | Bounty Scanner | 1,500 | Permanent +15% run credits |

### Collections

Browse all nine ships, view per-ship stats and records, and unlock new ships with credits. Cinder Kestrel and Soot Moth are free starters; others range from 3,000 to 10,000 credits.

| Tier | Ships | Cost |
|------|-------|------|
| Starter | Cinder Kestrel, Soot Moth | Free |
| Mid | Boiler Lance, Cinder Hauler | 3,000 |
| Elite | Star Fighter, Quick Draft, Black Draft | 6,000 |
| Boss | Rivet Sickle, Iron Caravan | 10,000 |

### Run History

Review your last 10 runs for Rift Fight and Asteroids (separate tabs).

- **Rift** entries show ship, wave, kills, scrap, upgrades, **VICTORY** tag, and credits earned
- **Asteroids** entries show ship, score, scrap, time, **SECTOR SECURED** tag, and credits

### Settings

**Style** switches all ship art between **Steampunk** (default), **Retro** (the earlier pixel-art fleet), and **Classic** (the original art). It is saved automatically and does not change flight or hitboxes. Use Left/Right or the D-pad on the Style row.

Adjust Y wrapping, direction pointer, master/SFX/music volume, and mute. Press **`** (grave) to toggle debug mode, which reveals dev-only options (spawn toggles, ship picker, enemy debug). Debug options are hidden in release builds (`STAR_RIFT_RELEASE=1 make build`).

## Credits

Credits are earned at the end of each run. Runs shorter than 5 seconds earn nothing; otherwise the minimum payout is 5 credits.

**Rift Fight formula** (before Bounty Scanner bonus):

```
kills × 3  +  scrap ÷ 4  +  time ÷ 2  +  wave × 8  [+ victory bonus if applicable]
```

**Victory bonus:** `500 + wave × 25` — awarded when the Furnace is destroyed (Rift) or when an Asteroids victory condition is met.

**Bounty Scanner** (hangar upgrade #8) multiplies the total by 1.15×.

The run summary screen shows a full credit breakdown and nudges you toward the next affordable unlock.

## Save File

Progress is stored in **`starrift_save.txt`** in the project root (same directory you run `./game` from).

The save includes credits, unlocked ships, hangar upgrades, high scores, per-ship stats, audio settings, difficulty preference, **rift victory count**, **asteroids victory count**, and run history. Delete the file to reset all progress.

## Version History

- **v1.1** — Arcade X-Wing art, scalable 16:9 fullscreen, macOS gamepad mappings for the 8BitDo Ultimate 2C, brake fire and Brake Barrage, bombs, tougher boss encounters, and a pixel Death Star. Regular waves favour ship combat, while dedicated asteroid fields retain their spawn rates. Travel is slower and fresh asteroids spawn farther from the player. Retro and Classic draft decks have baked-in text, selection feedback, and dedicated Legendary audio. Development builds can log local playtest runs.

- **v1.0** — Initial release: Rift Fight with card draft, boss waves, Death Star finale, endless mode; Asteroids Mode with three victory paths; eight hangar upgrades; nine unlockable ships; three difficulty tiers; pause menu and run summary; persistent credits and run history.

## Quick File Links

| To find or change… | Open |
|---|---|
| Build and launch | [Makefile](Makefile) · [Build & Run](#build--run) |
| Game entry point and screen routing | [main.cpp](main.cpp) |
| Arcade and original X-Wing art | [Arcade sprite](texture/xWing.png) · [Classic sprite](texture/xWing-classic.png) · [Texture loading](src/core/textures.cpp) |
| Flight, ship stats and engine trails | [Player](src/gameplay/player.cpp) · [Ships](src/gameplay/ship.cpp) · [Engine exhaust](src/gameplay/engineExhaust.cpp) |
| Waves, enemies and asteroids | [Game loop](src/gameplay/game.cpp) · [Enemies](src/gameplay/enemies.cpp) · [Asteroids](src/gameplay/asteroids.cpp) |
| HUD and ship selection | [Overlay](src/ui/overlay.cpp) · [Ship selection](src/ui/shipSelection.cpp) |
| Cards, hangar and saves | [Card draft](src/meta/cardDraft.cpp) · [Hangar](src/ui/hangar.cpp) · [Save data](src/core/saveData.cpp) |
