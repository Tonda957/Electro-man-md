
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

