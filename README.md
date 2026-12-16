# Electro Man MD

A Sega Mega Drive port prototype for Electro Man, built with SGDK in Docker.
The first level is converted from the original `.ggc`/`.ggs` assets in
`reference_python/conversion/olddata`.

## Build

Run `make` from the repository root to regenerate Level 1 resources from the
original data and compile with `zerasul/sgdk:latest`. The output is saved as
both `rom.bin` and `electroman.md`.

Run `make assets` to regenerate the indexed map, tile atlas, palettes, Jacek's
animation sheet, Level 1 collision map, interactive objects, battery sprites,
five weapon-shot tiers (Impulse, Pulse, Beam, Burst, Wave), the two title 
screens, and the original loading animation in `res/gfx/`. At startup the 
loading animation appears briefly, then the original title images alternate 
with a smooth horizontal scroll until Start, A, B, or C is pressed. The 
title-to-level transition waits for pending DMA work and restores the 
level's 64x32 plane and scrolling configuration. Level backgrounds use PAL0
for structural colors and PAL2 for bright accents; Jacek uses PAL1, with
neutral suit shades converted to blue and silver while preserving the original
skin colors. Interactive objects, batteries, and weapon shots use PAL3; their
art and battery coordinates come from the original level and sprite metadata.
This requires the PyElectroMan source data in
`reference_python/conversion/olddata`. At runtime, the sprite engine reserves a
bounded 256-tile VRAM region starting at SGDK's user tile index; level tiles
start immediately after it, are checked against the plane-table addresses,
and are loaded with DMA. The first map screen is force-redrawn even when the
camera starts at (0, 0).

The camera stays fixed within each original room and snaps to an adjacent room
when Jacek crosses a room boundary; map scrolling is only submitted when that
room changes. Visible interactive objects use the original level's assigned
sprite frames and remain static.
Collecting batteries raises the weapon one tier at a time through its five
shot tiers in order (1 Impulse blue bolt → 2 Burst pink bar → 3 Pulse fireballs →
4 Beam green → 5 Bow red wave). The Impulse is short ranged and fades after one
animation cycle; the Bow is a static 24×48 shape built from the original top and
bottom sprites. The HUD displays weapon level and heat using 6-segment bars. Weapon heat increases with each shot and prevents
firing when overheated.
Rooms use the 320x224 Mega Drive screen
size, with the original 13x8 level cells centered inside each room. Solid
collision shapes are indexed in global level-cell coordinates, so collision
checks include neighboring rooms at screen boundaries; downward movement also
uses the horizontal seam support when landing across the narrow room margin.
The jump arc reaches about 55 pixels, and shots spawn at the muzzle and are
removed at the room edges before their collision checks, after the full shot
sprite leaves the screen. Firing shows and animates the selected shot tier in
the facing direction; the PAL0-PAL3 palettes remain loaded and no VDP reset
occurs during gameplay.
On Level 1, use Left/Right to run, A or C to jump, B to shoot, and Down while
grounded and touching a teleporter to activate it. Collect original battery
pickups to upgrade through five shot strengths, from the starting impulse to
the ultimate wave weapon. For detailed weapon level descriptions, see 
[WEAPON_LEVELS.md](WEAPON_LEVELS.md). Portal pairs and destinations follow
PyElectroMan's nearest-portal-above rule at the same X coordinate, including
vertical wraparound. Teleporting plays the original dematerialization and
rematerialization animation over 42 frames (about 0.7 seconds), switches rooms
midway, and aligns Jacek's feet with the exit portal. Collect the three disks
and press Down while touching the exit to complete the level. The prototype
uses the original idle, run, jump, and teleport frames; because the source has
no separate firing pose, shooting uses the standing pose and a visible
projectile. Gravity and solid Level 1 blocks/crates use collision data decoded
from the original sprite metadata.

At the end of each frame the game verifies that the VDP is enabled and restores
any changed level palettes. Collision-grid and object-data accesses are bounds
checked. Bus and address errors show a high-contrast 68000 diagnostic screen
with the saved PC and fault address.

Run `make clean` to remove generated build files and ROM outputs.

## Asset attribution

Electro Man was developed by xLand (1992). The converted level graphics come
from the original game data used by PyElectroMan; its README identifies the
game art as CC BY-SA 4.0. The converted art remains subject to that license:
https://creativecommons.org/licenses/by-sa/4.0/