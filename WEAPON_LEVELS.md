# Electro Man - Weapon Levels System

## Overview
The weapon system in Electro Man MD now features **5 weapon levels** (0-4), each with distinct shot patterns and damage characteristics. Collecting battery pickups upgrades the weapon tier progressively.

## Weapon Levels

### Level 0 - Impulse (Weakest)
- **Description**: Starting weapon - basic energy shot
- **Power**: Minimal
- **Heat Generated**: 1 per shot
- **Animation**: Single directional sprite frames (frames 0-1)
- **Use**: Initial combat capability until first battery is collected

### Level 1 - Pulse
- **Description**: Enhanced energy projectile
- **Power**: Low-moderate  
- **Heat Generated**: 1 per shot
- **Animation**: Directional sprite frames (frames 2-3)
- **Use**: After first battery collected

### Level 2 - Beam
- **Description**: Concentrated energy beam
- **Power**: Moderate
- **Heat Generated**: 2 per shot
- **Animation**: Directional sprite frames (frames 4-5)
- **Use**: After second battery collected

### Level 3 - Burst
- **Description**: Multi-directional energy burst
- **Power**: Strong
- **Heat Generated**: 3 per shot
- **Animation**: Directional sprite frames (frames 6-7)
- **Use**: After third battery collected

### Level 4 - Wave (Strongest)
- **Description**: Full-screen energy wave attack
- **Power**: Maximum
- **Heat Generated**: 5 per shot
- **Animation**: Directional sprite frames (frames 8-9)
- **Use**: After fourth battery collected - unlocks ultimate weapon capability

## Technical Implementation

### Animation Mapping
Weapon shots use a consistent animation structure:
```
animationRow = weaponLevel * 2 + direction
- weaponLevel: 0-4 (5 levels)
- direction: 0 (right/left facing)
- Result: Animation frames 0-9 (2 frames per level)
```

### Heat System
- Each weapon level has different heat generation
- Heat increases with weapon power (Level 0: 1, Level 4: 5)
- Weapon overheats when heat exceeds maximum
- Heat dissipates during cooldown periods

### HUD Display
- Left bar (5 segments): Weapon heat level (0-5)
- Right bar (5 segments): Current weapon level (0-4)
- Segments light up progressively as level/heat increases

## Collection Mechanics

**Battery Pickups**:
- Located throughout Level 1
- Automatically collected when touched by Jacek
- Each battery advances weapon one level (up to Level 4)
- Cannot exceed maximum weapon level (Level 4)

**Progression**:
```
Starting: Level 0 (Impulse)
+1 Battery → Level 1 (Pulse)
+1 Battery → Level 2 (Beam)
+1 Battery → Level 3 (Burst)
+1 Battery → Level 4 (Wave) - MAXIMUM
```

## Sprite Resources

**File**: `res/gfx/weapon_shots.png`
- **Dimensions**: 192x256 pixels
- **Format**: Palletized PNG (8-bit, 16 colors)
- **Layout**: 3 columns × 4 rows
  - Each row represents one weapon level
  - Each row contains 2 animation frames (left/right directions)
  - Total: 10 animation frames (5 levels × 2 directions)

**Animation Configuration** (`res/resources.res`):
```
SPRITE WeaponShots "gfx/weapon_shots.png" 3 3 FAST 0 NONE SPRITE
```

## Code References

### Key Definitions (`src/main.c`):
- `MAX_WEAPON_LEVEL`: 4 (5 levels: 0-4)
- `HUD_LED_COUNT`: 5 (segments per HUD bar)
- `heatIncrease[5]`: {1, 1, 2, 3, 5} (heat per level)
- `updateShotSprite()`: Animation selection logic
- `drawHudBar()`: 5-segment HUD display

### Battery Collection:
- Triggered when player touches battery object
- Increments `weaponLevel` (capped at `MAX_WEAPON_LEVEL`)
- Updates HUD display
- Heat system activates for new level

## Balance Notes

- **Level 0** (Impulse): Low cost, can fire frequently
- **Level 1** (Pulse): Still low cost, slight improvement
- **Levels 2-3**: Moderate progression with increasing heat
- **Level 4** (Wave): Maximum power, highest heat cost (5 points)
- Maximum heat = 5 (overheats after ~1 wave shot)
- Heat dissipates gradually during non-firing frames

## Future Enhancements

Potential improvements to the weapon system:
- Animated wave effect for Level 4
- Different shot trajectories per level
- Special wave collision detection (larger hit area)
- Heat dissipation rate tuning
- Visual feedback on overheating
- Alternative weapon modes or combinations
