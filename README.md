# The Shattered Reaches — PSP Pirate Sim Prototype

A playable Sony PSP homebrew pirate simulation built with **C99 + SDL2**, featuring the 28-island **Shattered Reaches** world map, persistent save memory (`savegame.dat`), ship navigation, naval & on-foot combat, buried booty, buildable base islands, 4 shops + upgrades, Corsair licensing, skill trees, and a 5-chapter main story.

## How to Compile from Your Phone (GitHub Actions)
1. Create a free account on **GitHub.com** in your phone's browser and create a new repository (e.g., `shattered-reaches-psp`).
2. Extract this `.zip` file and upload all files/folders (`CMakeLists.txt`, `.github/workflows/build.yml`, `src/`, and `assets/`) to your repository.
3. Tap the **Actions** tab on GitHub — the **Build PSP EBOOT.PBP** workflow runs automatically inside the official `pspdev/pspdev:latest` compiler container.
4. Once green (~1 minute), tap the workflow run and download the **ShatteredReaches-PSP** artifact `.zip`.
5. Extract it into `PPSSPP/PSP/GAME/ShatteredReaches/` and launch it in **PPSSPP** (or on a real PSP)!

## Adding Free Public-Domain 3D Models & Sounds (Optional)
The game runs immediately with built-in procedural 2.5D/3D ship & island geometry and synthesized retro audio. You can drop free **CC0 public-domain** assets from **Kenney.nl** (*Pirate Kit* & *Impact/RPG Audio*) or **OpenGameArt.org** into:
- `assets/models/ship.obj` — Custom low-poly 3D ship model (triangulated `.obj`, under 256 vertices)
- `assets/sounds/cannon.wav`, `sword.wav`, `flintlock.wav`, `coin.wav`, `dig.wav`, `levelup.wav`, `hit.wav`

## PSP Controls
### Sailing
- **Analog Stick / D-Pad**: Steer & Sail
- **R / L Trigger**: Fire Cannons
- **Cross (X)** *(near island)*: Land on Foot
- **Triangle (^)** *(near Major Island)*: Dock at 4 Shops / Corsair Hub
- **Triangle (^)** *(near Base Island)*: Settle Pirate Base (300G) / Repair & Stash Booty
- **SELECT**: Open 2000x2000 Shattered Reaches World Map
- **START**: Open Story, Sidequests, Skill Trees & Manual Save

### On Foot (Islands & Village Raids)
- **Analog Stick / D-Pad**: Walk
- **Cross (X)**: Sword Slash
- **Circle (O)**: Buccaneer Flintlock / Blunderbuss Shot
- **Square ([])**: Shovel (Dig up red `X` Booty, Loot Village Chest, or Bury your Unsold Booty safely!)
- **Triangle (^)**: Return to Ship
