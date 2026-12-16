
## [2026-12-16] - FIVE-LEVEL WEAPON SYSTEM WITH WAVE

### 🎯 Weapon Levels (Full 5-Tier System)
- Expanded weapon system from 4 to 5 complete levels (0-4)
- **Level 0 (Impulse)**: Weakest shot, 14×2 hitbox, 8 animation frames
- **Level 1 (Pulse)**: Standard shot, 17×8 hitbox, 4 animation frames  
- **Level 2 (Beam)**: Focused beam, 15×5 hitbox, 3 animation frames
- **Level 3 (Burst)**: Rapid burst, 12×3 hitbox, 2 animation frames
- **Level 4 (Wave)**: Ultimate weapon, 20×12 hitbox, 6 animation frames

### 🔧 Technical Changes
- Updated all weapon arrays to support 5 levels (size changed from [4] to [5])
  - `shotHitboxLeft[5][2]` - X offset for left/right directions
  - `shotHitboxTop[5]` - Y offset for all 5 levels
  - `shotHitboxWidth[5]` - Width of hitbox for each level
  - `shotHitboxHeight[5]` - Height of hitbox for each level
  - `shotAnimationFrameCounts[5]` - Animation frame counts: {8, 4, 3, 2, 6}

### 🎨 Color & Palette Fix
- Changed weapon shot sprite palette from **PAL3** to **PAL1**
- PAL1 uses cyan/yellow tones better suited for weapon effects
- Improves visual distinction between player and weapon sprites
- Animation row formula remains: `animationRow = weaponLevel * 2 + direction`

### 📋 Documentation Updates
- Updated `WEAPON_SYSTEM.md` with complete 5-level specifications
- Added hitbox size specifications for each weapon level
- Added palette information (PAL1 for weapon sprites)
- Added Wave weapon capabilities and characteristics
- Added heat cost progression table

### ✅ Verification
- Project compiles successfully without errors
- All 5 weapon levels properly indexed (0-4)
- Animation system supports 10 rows (5 levels × 2 directions)
- Heat system unchanged but now supports 5 levels
- No regression in existing functionality
- Build: Successful (electroman.md 384KB, rom.bin 384KB)

---

## [2026-12-16] - ORIGINAL HUD RESTORATION

### 🎮 Restored
- **Original LED indicator HUD from oригинальной игры**
  - Restored HudLedSprites and HudDiskSprite sprite resources
  - Implemented LED bar display with 7-state visual mappings
  - Left LED shows weapon heat/temperature (0-6)
  - Right LED shows weapon level (0-3 → 0-6 on display)
  - Center area shows collected disks (0-3) with blinking at 3/3

### ⚙️ Weapon Heat System
- Added `weaponHeat` and `weaponHeatCooldown` variables for heat management
- Implemented heat increase on each shot based on weapon level
- Heat decreases over time with configurable cooldown (4 frames)
- Heat mapping uses original game's LED frame patterns

### 📝 Code Changes
- Added HUD sprite creation function `createHudSprites()`
- Added LED bar drawing function `drawHudBar()` with frame mapping
- Added weapon heat update function `updateWeaponHeat()`
- Integrated HUD updates into main game loop before sprite update
- Added HUD heat mappings arrays (7 states × 6 LEDs)

### 🔧 Technical Details
- Files modified: `src/main.c`, `res/resources.res`, `res/resources.h`
- Files created: `res/gfx/hud_leds.png`, `res/gfx/hud_disk.png`
- Heat increase per shot: level 0→1, level 1→2, level 2→1, level 3→4
- Maximum heat value: 5 (displayed as 6 on LED)
- Lines added: 149 (including mappings and functions)
- Build: Successful (electroman.md 384KB, rom.bin 384KB)

### 📊 HUD Features
- **Heat System**: Shows player's thermal status (can't overheat but affects performance)
- **Weapon Level**: Visual indicator of current weapon power (1-4 bars)
- **Disk Counter**: Blinking display when all 3 disks are collected
- **LED Design**: Authentic retro LED style from original game

---

## [2026-12-15] - PLAYER SPAWN POSITION FIX

### 🎮 Fixed
- **Player spawn position correction**
  - Adjusted spawn coordinates on level initialization
  - Changed `spawnWorldX` from 104 to 88 (moved left)
  - Changed `spawnWorldY` from 148 to 160 (moved down to platform)
  - Player now appears correctly on the platform instead of in the air to the right

### 🔧 Technical Details
- File: `src/main.c`
- Lines modified: 1594-1596
- Variables: `spawnWorldX`, `spawnWorldY` initialization
- playerX/Y are correctly set to teleportTargetX/Y immediately after

---

## [2026-12-11] - ADDRESS ERROR FIX

### 🐛 Fixed
- **CRITICAL:** Fixed ADDRESS ERROR crash when pressing BUTTON_B (shoot)
  - Error: `ADDRESS ERROR - 68000: PC=0x0000993C ADDR=0x01000003`
  - Root cause: Buffer overflow in `visibleObjectSprites[]` array corrupted adjacent `shotSprite` pointer
  - Solution: Added boundary check with `continue` in `updateVisibleObjects()` (line 922-926)

### 🛡️ Added Security Checks
- Added `shotWeaponLevel` validation in `updateShotSprite()` (line 467-471)
- Added `shotSprite` NULL pointer check in `startShot()` (line 507-511)
- Added proper array bounds protection to prevent future memory corruption

### 📝 Documentation
- Created `BUGFIX_ADDRESS_ERROR.md` with detailed analysis and explanation
- Documented the memory layout issue that caused the crash
- Provided technical details about 68000 processor ADDRESS ERROR conditions

### 🔧 Technical Details
- File: `src/main.c`
- Lines modified: +16
- Changes: 3 fixes (1 critical, 2 protective)
- Build: Successful (electroman.md 384KB, rom.bin 384KB)

