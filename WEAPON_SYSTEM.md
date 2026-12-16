# Electro Man Weapon System

## Overview

The Electro Man weapon system features **5 progressive tiers** with increasingly powerful attacks but higher heat generation. The weapon starts at Level 0 (Impulse) and can be upgraded to Level 4 (Wave) by collecting battery pickups scattered throughout Level 1.

## Weapon Tiers

| Level | Name  | Heat Cost | Description | Hitbox Size |
|-------|-------|-----------|-------------|-------------|
| 0     | Impulse | 1 | Weak, fast shots. Minimum cooldown. | 14×2 |
| 1     | Pulse   | 1 | Standard shots with moderate spread. | 17×8 |
| 2     | Beam    | 2 | Focused energy beam. | 15×5 |
| 3     | Burst   | 3 | Rapid burst of energy. | 12×3 |
| 4     | Wave    | 5 | Ultimate weapon - generates massive energy wave. | 20×12 |

## Heat System

### Heat Mechanics
- **Maximum Heat**: 5 units total
- **Cooldown**: Heat gradually decreases when not firing
- **Overheat Block**: When heat reaches 5, all shooting is blocked until heat cools
- **Cooldown Rate**: Weapon cools passively over time (4 frames per cooldown tick)

### Heat Generation Table
```c
heatIncrease[MAX_WEAPON_LEVEL + 1] = {1, 1, 2, 3, 5}
```

### Strategy
Players must manage heat carefully when using high-tier weapons:
- **Low Levels (0-1)**: Minimal heat - can fire continuously
- **Mid Levels (2)**: Moderate heat - requires brief pauses
- **High Levels (3-4)**: Significant heat - must space shots carefully
- **Level 4 (Wave)**: Maximum heat cost (5) - depletes entire heat bar in one shot

## HUD Display

The HUD shows two 5-segment LED bars:
1. **Top Bar**: Current weapon level (0-4 segments lit)
2. **Bottom Bar**: Weapon heat/cooldown status

### LED Color Codes
- **Green (0)**: Empty/off
- **Yellow (1)**: Partial charge
- **Orange (2)**: Medium charge
- **Red (3)**: High charge/Warning

## Battery Pickups

Collect batteries to upgrade weapon level:
- **1 battery collected**: Level 0 → Level 1
- **2 batteries collected**: Level 1 → Level 2
- **3 batteries collected**: Level 2 → Level 3
- **4 batteries collected**: Level 3 → Level 4 (Wave)

## Technical Implementation

### Animation Formula
```c
animationRow = weaponLevel * 2 + direction;
// direction: 0 = right, 1 = left
// Supports 10 total animation frames (5 levels × 2 directions)
```

### Sprite Sheet Layout
- **File**: `res/gfx/weapon_shots.png`
- **Palette**: PAL1 (Weapon colors - Cyan/Yellow tones)
- **Size**: 192×240 pixels (3×4 sprite grid)
- **Layers**: 10 animation rows (5 levels × 2 directions)

### Game States
- **STATE_NORMAL**: Active gameplay - standard physics and collision
- **STATE_TELEPORT**: Player is teleporting - rendering frozen, animation playing

### Heat Management Code
```c
// Check for overheat before allowing shot
if (weaponHeat >= 5)
    return;  // Block shot

// Apply heat cost
if (weaponHeat + heatIncrease[weaponLevel] > 5)
    weaponHeat = 5;  // Cap at maximum
else
    weaponHeat += heatIncrease[weaponLevel];
```

### Hitbox Configuration
```c
static const u8 shotHitboxLeft[5][2] = {
    {5, 5},    // Level 0 (Impulse): Left/Right
    {1, 6},    // Level 1 (Pulse)
    {1, 8},    // Level 2 (Beam)
    {1, 11},   // Level 3 (Burst)
    {2, 10}    // Level 4 (Wave)
};
static const u8 shotHitboxTop[5] = {11, 8, 9, 10, 6};
static const u8 shotHitboxWidth[5] = {14, 17, 15, 12, 20};
static const u8 shotHitboxHeight[5] = {2, 8, 5, 3, 12};
static const u8 shotAnimationFrameCounts[5] = {8, 4, 3, 2, 6};
```

## Gameplay Tips

1. **Early Weapons**: Use Impulse (Level 0) for rapid-fire attacks with minimal heat
2. **High-Tier Weapons**: Wait for heat to cool before unleashing Wave attack (Level 4)
3. **Mixed Strategy**: Switch between weapon levels as heat allows
4. **Overheat Avoidance**: Watch the HUD heat bar to anticipate cooldown
5. **Wave Attack**: Most powerful - only use when necessary and heat bar is clear

## Implementation Files

- **src/main.c**: Core weapon logic, heat system, animation (5-level support)
- **tools/extract_level.py**: Sprite asset generation (animation frame mappings)
- **res/gfx/weapon_shots.png**: Weapon sprite sheet (PAL1 palette)
- **res/resources.res**: SGDK resource configuration

## Recent Updates

### Version 5 - Five-Level Weapon System
- Expanded from 4 levels to full 5-level system (0-4)
- Level 4 (Wave): New ultimate weapon with massive 20×12 hitbox
- Animation frame support: 8, 4, 3, 2, 6 frames per level
- Heat cost progression: 1, 1, 2, 3, 5 units
- Weapon sprite palette changed from PAL3 to PAL1 for better color differentiation
- First battery (Level 0) now gives weakest shot
- Proper animation indexing: `animationRow = weaponLevel * 2 + direction`

## Future Enhancements

- Alternative heat management mechanics (manual cooldown activation)
- Weapon special effects (screen shake on Wave attack)
- Heat-based visual effects (weapon glow intensity with heat level)
- Difficulty scaling (heat generation multipliers)
- Additional weapon tiers beyond Wave
