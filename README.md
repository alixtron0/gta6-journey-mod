<p align="center">
  <img src="assets/hero-banner.svg" alt="Journey Mod for GTA VI" width="100%"/>
</p>

<p align="center">
  <a href="https://github.com/alixtron0/gta6-journey-mod/releases/latest"><img src="https://img.shields.io/github/v/release/alixtron0/gta6-journey-mod?color=ff4fa3&style=for-the-badge" alt="Latest Release"/></a>
  <img src="https://img.shields.io/badge/GTA%20VI-Build%201.0.2.1-38e8ff?style=for-the-badge" alt="GTA VI Build"/>
  <img src="https://img.shields.io/badge/ViceHook-0.29.2%2B-ffd147?style=for-the-badge" alt="ViceHook"/>
  <img src="https://img.shields.io/badge/POIs-7%2C612-4ade80?style=for-the-badge" alt="POIs"/>
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-MIT-a78bfa?style=for-the-badge" alt="MIT License"/></a>
</p>

**Journey Mod** is a standalone C++17 `.asi` plugin for **Grand Theft Auto VI (Story Mode)** running under **ViceHook** (VODKA, larp, VIctory, darner). It turns your pause map, minimap, and HUD into a complete Leonida exploration companion — tracking side missions, hidden loot spots, standout vehicles, collectibles, and **context-aware safe/vault passwords** with a clean tabbed settings menu and zero external DLL dependencies.

<p align="center">
  <img src="assets/features-demo.svg" alt="Journey Mod Keypad Password Overlay and Active Mission HUD" width="100%"/>
</p>

<p align="center">
  <img src="assets/custom-icons.svg" alt="Journey Mod 11 Bespoke Custom Map & Minimap Icons" width="100%"/>
</p>

---

## Features

- **11 Exclusive Custom Journey Mod Map & Minimap Icons — Zero Generic Dots (v1.3.0)**
  - Eliminates generic mission dots (`blip_objective` / friendly dots) everywhere — across all 9 categories, active targets, and Guided Journey routes.
  - Ships with **`assets/journeymod_icons.ztd`** containing **11 bespoke vector icons** crafted specifically for Journey Mod: **Compass Star** (Side Missions), **Pulsing Starburst** (Active Target), **Route Chevron Diamond** (Upcoming Guided Steps), **Vault Dial** (Safes & Vaults), **Treasure Chest** (Loot), **Faceted Gem** (Stashes), **Exotic Supercar** (Hidden Cars), **Tactical Crosshair** (Weapons), **UFO Saucer** (Hidden Events), **Star Collector Card** (Collectibles), and **Trophy Cup** (Activities).
  - Works **out-of-the-box without even restarting** via `mapSpriteAdd("blips", ...)` verified non-dot shapes, and automatically upgrades to the full bespoke `journeymod_icons.ztd` icon pack when `vicerpf_mods.dll` is present.

- **Drive-By Discovery Radar — "Never Miss Anything" (v1.2.0)**
  - Passing a hidden car, collectible card inside a house, safe, loot box, unique weapon, or side mission on any street automatically shows it on your minimap **and** pops up a sleek top-left **Nearby Discovery Card** with distance, direction, and exact building/room clue.
  - Press **`[M]`** to instantly mark & track it on your map/minimap, or **`[N]`** to dismiss (with automatic cooldown so it never spams).
- **15 Multi-Step Guided Side-Mission Journeys (v1.2.0)**
  - Activate complete step-by-step guided paths — including **UFO Abduction Journey**, **President Russo's Bunkers**, **Skunk Apeology 101**, **The Final Flush**, **Defeat Satan**, **McKittrick Farm**, **Freddie's Defenses**, **No Paws Clause**, **Capri Cops**, and more.
  - Computes the shortest route from your current position, places a **pulsing gold blip** on the active step + **purple path markers** on upcoming steps, draws a **3D floating step beacon**, and displays exact **"DO NOW" & "NEXT STEP"** instructions (`PgDn` / `PgUp` to step through, `F10` for AI Auto-Drive/Teleport, `F9` to Pause/Hold).
- **Live Save & Story Flow Mission Intelligence (v1.1.0)**
  - Reads your running save's live Story Flow (`getFlowState`, `getFlowActiveNodes`, `flow finished`) and in-game clock (`CLOCK::GET_CLOCK_HOURS`) to detect your current Chapter (`Ch. 1–5`), Free Roam vs In-Mission state, and completed missions automatically.
  - Labels every mission with a color-coded live badge and exact reason:
    - **`[GO NEAR]`** (Green): Unlocked in your current chapter and ready right now — simply approaching triggers it.
    - **`[NIGHT ONLY]` / `[PHONE/SCAN]` / `[1-2 STARS]` / `[VAULT/STAFF]`** (Amber): Explains the exact condition required (e.g. nighttime `21:00–05:00`, WAiNK QR scan / phone call, or Capri wanted level) — press **`P`** in the menu to auto-prepare conditions (such as setting the clock to `22:00` Night) and activate!
    - **`[LOCKED Ch.X]`** (Red): Locked until a later Story Chapter than your live save.
    - **`[DONE:SAVE]`** (Grey): Already completed in your save's Story Flow or marked done.
  - Filter both the **Missions** tab (`ALL` | `READY (GO NEAR)` | `NEEDS PREP` | `LOCKED` | `ALREADY DONE` | `LIVE SAVE STORY FLOW`) and the **Map & Minimap** (`AVAILABLE ONLY` | `GO NEAR NOW ONLY` | `NEEDS PREP ONLY` | `ALL`).
- **Context-Aware Vault, Safe & Door Password Shower**
  - Default **`ENTRY MODE`** stays completely out of your way while exploring or driving — the gold keypad password overlay pops up automatically only when you stand right in front of a safe, vault, bunker, or keypad door and open the password/keypad entry mode (detected via scripted camera transition, scenario state, or interact press).
  - Switchable anytime in **Settings**: `ENTRY MODE` | `AT DOOR (<12m)` | `NEARBY (<65m)` | `OFF`.
  - Built-in **Safes & Codes** browser tab sorted live by distance, covering **417 safes/vaults** including **77+ fixed static safe, bunker, and keypad passwords**.
- **Full Mission & Destination Control**
  - **Activate** any side mission, safe, loot box, standout car, or hidden event from the menu.
  - **Hold / Pause & Resume** (`F9`) without losing your active destination.
  - **Deactivate / Cancel** or **Mark Completed** (persisted in `JourneyMod_progress.txt`).
  - **AI Auto-Drive (`G` / `F10`)**: Snaps to the nearest Leonida road node and drives your vehicle there using GTA VI traffic driving style `0x104087`.
  - **Safe Teleport (`T` / `F10`)**: Streams ground collision and lands you (or your vehicle) safely on the surface.
- **Tabbed Direct2D Settings Menu + Native Pause Menu Integration**
  - Five tabs: **Map & Minimap**, **Missions**, **Safes & Codes**, **Nearby Radar**, and **Settings**.
  - Live **two-line description inspector** at the bottom of the menu explaining every option and what each selected value does.
  - Also registers a native **Pause > Settings > Journey Mod** tab.
  - Full keyboard + Xbox / PlayStation controller support, persistent `JourneyMod.ini`, and one-click **Hot-Reload**.

---

## Tracked Categories (7,612 POIs)

| Category | Count | Custom Journey Icon | Default Mode | What's Included |
| :--- | ---: | :--- | :--- | :--- |
| **Side Missions** | 63 | Compass Star (Pink) | `ALL` | Hidden side mission triggers with start instructions |
| **Safes & Vaults** | 417 | Vault Dial (Gold) | `NEARBY` | Locked safes, banks, bunkers, keypads & passwords |
| **Loot Spots** | 1,637 | Treasure Chest (Yellow) | `NEARBY` | Yellow Loot Boxes, SCOOP Containers, Treasures, Watches |
| **Hidden Stashes** | 571 | Faceted Diamond (Orange) | `NEARBY` | Hidden Packages, Towable ATMs, Smash 'n' Grabs |
| **Hidden Cars** | 952 | Exotic Supercar (Light Blue) | `NEARBY` | Rare & standout vehicles parked across Leonida |
| **Weapons & Gear** | 480 | Tactical Crosshair (Red) | `NEARBY` | Unique weapons, weapon pickups & clothing pickups |
| **Hidden Events** | 1,581 | UFO Saucer (Purple) | `CLOSEST` | Gang operations, Easter eggs, random events & WAiNK |
| **Collectibles** | 1,289 | Star Collector Card (Green) | `NEARBY` | Cocaine Flamingos, Cards, Doubloons, Meteorites, Mags |
| **Activities** | 622 | Victory Trophy (White) | `OFF` | Stunt jumps, bridges, knife flights, races & hoops |
| **Guided Journey** | 15 | Starburst + Route Chevrons | On Demand | Active pulsing target (Gold) + upcoming steps (Purple) |
| **Live Pickup Radar** | Live | Loot Chest (Green) | `ON` | Dynamic `worldGetAll` scanner for spawned world pickups |

---

## Controls & Hotkeys (Zero Conflict with VODKA, larp, Kerosene & SaveManager)

| Action | Keyboard | Controller (Xbox / PlayStation) |
| :--- | :--- | :--- |
| Open / Close Sleek Side Drawer | `Alt + J` *(switchable to `F11` / `F12` / `Home` / `Alt + M` in Settings)* | `LB + D-Pad Up` (`L1 + Up`) |
| Navigate Rows (WASD stays free!) | `Up / Down` or `Numpad 8 / 2` | `D-Pad Up / Down` |
| Adjust Value or Pick Action (`Track` / `Teleport` / `Auto-Drive` / `Set Night`) | `Left / Right` or `Numpad 4 / 6` | `D-Pad Left / Right` |
| Run Action / Select (auto-closes drawer) | `Enter` or `Numpad 5` | `A` (`Cross`) |
| Switch Tabs (`MAP` / `JOURNEYS` / `SAFES` / `NEARBY` / `SETTINGS`) | `Tab` / `Shift+Tab` (or `PgUp / PgDn`) | `LB / RB` (`L1 / R1`) |
| Close Drawer | `Esc` / `Backspace` / `Alt + J` | `B` (`Circle`) |
| Pause / Resume Active Journey | `Alt + K` | Pause > Settings > Journey Mod |
| Next Step in Active Guided Journey | `Alt + L` | Drawer > Journeys |
| Free Player Control / Cancel Auto-Drive | `Alt + U` *(or tap `W/A/S/D` during Auto-Drive)* | Drawer > Settings |
| Mark Optional Discovery Pill *(if enabled)* | `Alt + N` | — |
| Hot-Reload Plugin (Without Restarting Game) | `Insert` | Drawer > Settings > Hot-Reload |

---

## Installation

1. Install [**ViceHook**](https://github.com/0x000NULL/vicehook/releases) (`0.29.2` or newer) for your GTA VI runner (VODKA, larp, VIctory, or darner).
2. Download the latest `JourneyMod-v1.4.0.zip` from [**Releases**](https://github.com/alixtron0/gta6-journey-mod/releases/latest).
3. Extract everything (`JourneyMod.asi`, `JourneyMod\`, and `loose\JourneyMod\stream\journeymod_icons.ztd`) directly into your runner's `mods\` directory (e.g. `%LOCALAPPDATA%\VODKA\mods\`).
4. *(Recommended for the 11 bespoke custom icons)* Install [**`vicerpf_mods.dll`**](https://github.com/0x000NULL/vicerpf-modloader/releases) (`0.2.1+`) into the same `mods\` folder so GTA VI streams `loose\JourneyMod\stream\journeymod_icons.ztd`. Without it, Journey Mod still automatically renders unique non-dot icons on both map and minimap!
5. Start GTA VI — or if the game is already open, press **`Insert`** to hot-reload live.
6. Press **`Alt + J`** to open the sleek left-side Journey Mod drawer (switchable anytime in Settings to `F11`, `F12`, `Home`, or `Alt + M`).

---

## Building from Source

Requires **MinGW-w64 x64 (`g++` + `dlltool`)** on `PATH` (no MSVC required):

```bat
build.bat
```

`build.bat` generates `build\libViceHook.a` from `include\vicehook\ViceHook.def`, statically links the C++ runtime so `JourneyMod.asi` has zero external DLL dependencies, and automatically copies the output to `%LOCALAPPDATA%\VODKA\mods\` ready for instant `Insert` hot-reload.

---

## Credits & Disclaimer

- Offline Story Mode only — never touches online play and contains no game files.
- Built on the [**ViceHook SDK**](https://github.com/0x000NULL/vicehook) (MIT) and GTA VI NativeDB (CC BY 4.0).
- Community world POI data adapted from open-source Leonida map datasets (`fbritoferreira/gta6` & `SideMissionMarkers`).
- Not affiliated with Rockstar Games or Take-Two Interactive.
