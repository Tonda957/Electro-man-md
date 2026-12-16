# Electro Man Weapon System

## Overview

The Electro Man weapon system features **5 progressive tiers** with increasingly powerful attacks but higher heat generation. The weapon starts at Level 0 (Impulse) and can be upgraded to Level 4 (Wave) by collecting battery pickups scattered throughout Level 1.

## Weapon Tiers

| Level | Name  | Heat Cost | Description |
|-------|-------|-----------|-------------|
| 0     | Impulse | 1 | Weak, fast shots. Minimum cooldown. |
| 1     | Pulse   | 1 | Standard shots with moderate spread. |
| 2     | Beam    | 2 | Focused energy beam. |
| 3     | Burst   | 3 | Rapid burst of energy. |
| 4     | Wave    | 5 | Ultimate weapon - generates massive energy wave. |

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

## Gameplay Tips

1. **Early Weapons**: Use Impulse and Pulse for rapid-fire attacks
2. **High-Tier Weapons**: Wait for heat to cool before unleashing Wave attack
3. **Mixed Strategy**: Switch between weapon levels as heat allows
4. **Overheat Avoidance**: Watch the HUD heat bar to anticipate cooldown

## Implementation Files

- **src/main.c**: Core weapon logic, heat system, animation
- **tools/extract_level.py**: Sprite asset generation (animation frame mappings)
- **res/gfx/weapon_shots.png**: Weapon sprite sheet
- **res/resources.res**: SGDK resource configuration

## Future Enhancements

- Alternative heat management mechanics (manual cooldown activation)
- Weapon special effects (screen shake on Wave attack)
- Heat-based visual effects (weapon glow intensity with heat level)
- Difficulty scaling (heat generation multipliers)
