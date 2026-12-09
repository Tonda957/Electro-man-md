# Electro Man MD

A Sega Mega Drive port prototype for Electro Man, built with SGDK in Docker.
The first level is converted from the original `.ggc`/`.ggs` assets in
`reference_python/conversion/olddata`.

## Build

Run `make` from the repository root to compile the checked-in Level 1 graphics
with `zerasul/sgdk:latest`. The output is saved as both `rom.bin` and
`electroman.md`.

Run `make assets` to regenerate the indexed map, tile atlas, palettes, Jacek's
animation sheet, and Level 1 collision map in `res/gfx/`. Level backgrounds use
PAL0 for structural colors and PAL2 for bright accents; Jacek uses PAL1, with
neutral suit shades converted to blue and silver while preserving the original
skin colors. This requires the PyElectroMan source data in
`reference_python/conversion/olddata`.

On the ROM's first screen, use Left/Right to run, A or C to jump, and B to
shoot. The prototype uses the original idle, run, and jump frames; because the
source has no separate firing pose, shooting uses the standing pose and a
visible projectile. Gravity and solid Level 1 blocks/crates use collision data
decoded from the original sprite metadata.

Run `make clean` to remove generated build files and ROM outputs.

## Asset attribution

Electro Man was developed by xLand (1992). The converted level graphics come
from the original game data used by PyElectroMan; its README identifies the
game art as CC BY-SA 4.0. The converted art remains subject to that license:
https://creativecommons.org/licenses/by-sa/4.0/