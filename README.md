# Tempered Item Distribution

A SKSE plugin that automatically distributes tempered items to NPCs based on their level.

## Features

- Automatically adds ExtraHealth (tempering) data to NPC inventory items
- Scales tempering quality with NPC level (Fine → Legendary)
- Configurable chance ranges and level thresholds
- Persistent tracking via SKSE co-save system
- Works with both persistent and dynamically spawned NPCs

## How It Works

When an NPC equips an item for the first time:

1. Plugin checks if the NPC has already been processed
2. Iterates through their entire inventory
3. Applies random tempering based on NPC level and configured chance
4. Saves processed NPCs to co-save to prevent re-processing

## Configuration

Place the config file at: `Data/SKSE/Plugins/TemperedItemDistribution.ini`

### INI Format

```ini
[Distribution]
; Minimum chance for low-level NPCs (0.0 to 1.0)
temperChanceMin = 0.5

; Maximum chance for high-level NPCs (0.0 to 1.0)
temperChanceMax = 0.9

; NPC level thresholds for each temper quality
fineLevel = 5
superiorLevel = 10
exquisiteLevel = 20
flawlessLevel = 30
epicLevel = 40
legendaryLevel = 50
```

### Default Settings

- Low-level NPCs (level 1-10): 50% chance, Fine to Superior tempering
- Mid-level NPCs (level 10-30): 60-80% chance, Superior to Flawless tempering
- High-level NPCs (level 30-50+): 80-90% chance, Flawless to Legendary tempering

### Tempering Levels

The plugin uses Skyrim's ExtraHealth system:

- **Fine** = 1.1 health
- **Superior** = 1.2 health
- **Exquisite** = 1.3 health
- **Flawless** = 1.4 health
- **Epic** = 1.5 health
- **Legendary** = 1.6+ health

## Installation

1. Install SKSE
2. Copy `TemperedItemDistribution.dll` to `Data/SKSE/Plugins/`
3. (Optional) Copy `TemperedItemDistribution.ini` to `Data/SKSE/Plugins/` to customize settings

## Building from Source

Requirements:

- Visual Studio 2022
- CMake 3.21+
- vcpkg
- CommonLibSSE-NG

```powershell
cmake --preset=release
cmake --build build/release --config Release
```

## Credits

Inspired by [DynamicArmorVariants](https://github.com/Parapets/DynamicArmorVariants) by Parapets

## License

MIT License - see LICENSE file for details
