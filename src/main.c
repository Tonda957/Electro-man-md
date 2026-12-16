#include <genesis.h>
#include "resources.h"

#define COLLISION_CELL_SIZE 24
#define PLAYER_WIDTH 24
#define PLAYER_HEIGHT 48
#define PLAYER_COLLISION_X 8
#define PLAYER_COLLISION_Y 6
#define PLAYER_COLLISION_WIDTH 8
#define PLAYER_COLLISION_HEIGHT 42
#define PLAYER_JUMP_INITIAL_VELOCITY -11
#define SCREEN_SEAM_SUPPORT_RANGE 8
#define SCREEN_SEAM_SUPPORT_OFFSET 4
#define SPRITE_VRAM_TILE_COUNT 384
#define LEVEL1_TILE_INDEX (TILE_USERINDEX + SPRITE_VRAM_TILE_COUNT)
#define HUD_TILE_INDEX (LEVEL1_TILE_INDEX + Level1Tiles.numTile)
/* weapon_shots.png cells are 24x48: levels 1-4 are centered, level 5 (bow) fills the cell. */
#define SHOT_SPRITE_WIDTH 24
#define SHOT_SPRITE_HEIGHT 48
#define SHOT_ANIMATION_FRAME_DELAY 2
/* Level 1 (Impulse) is short ranged: it vanishes after one animation cycle. */
#define SHOT_SHORT_RANGE_LEVEL 1
#define PLAYER_LEFT_MUZZLE_X 2
#define PLAYER_RIGHT_MUZZLE_X 23
#define LEVEL_SCREEN_COLUMNS 13
#define LEVEL_SCREEN_ROWS 8
#define LEVEL_SCREEN_WIDTH 320
#define LEVEL_SCREEN_HEIGHT 224
#define LEVEL_SCREEN_OFFSET_X 8
#define LEVEL_SCREEN_OFFSET_Y 16
#define MAX_LEVEL_OBJECTS 255
#define MAX_SCREEN_OBJECTS 32
/* Object record (written by tools/extract_level.py): 0 type, 1 screen, 2 x,
 * 3 y, 4 first sheet frame, 5-7 teleport target (screen, x, y), 8 sheet,
 * 9 palette, 10 animation mode, 11 frame count, 12 start frame,
 * 13 hidden-phase delay, 14 initial delay (0xFF = random), 15-17 per-frame
 * delays. Delays are in original game ticks (20 per second). */
#define OBJECT_RECORD_SIZE 20
#define OBJECT_FIELD_FRAME 4
#define OBJECT_FIELD_SHEET 8
#define OBJECT_FIELD_PALETTE 9
#define OBJECT_FIELD_ANIMATION 10
#define OBJECT_FIELD_FRAME_COUNT 11
#define OBJECT_FIELD_START_FRAME 12
#define OBJECT_FIELD_OFF_DELAY 13
#define OBJECT_FIELD_INITIAL_DELAY 14
#define OBJECT_FIELD_DELAYS 15
#define OBJECT_TYPE_TELEPORT 2
#define OBJECT_TYPE_BATTERY 1
#define OBJECT_TYPE_DISK 5
#define OBJECT_TYPE_EXIT 6
#define OBJECT_TYPE_EXIT_INDICATOR 7
#define OBJECT_SHEET_OBJECTS 0
#define OBJECT_SHEET_BATTERIES 1
#define OBJECT_SHEET_DECORATIONS 2
#define MAX_ANIMATION_FRAMES 3
#define RANDOM_INITIAL_DELAY 0xFF
/* The original game animates at 20 ticks per second: one tick every 3 frames. */
#define LEVEL_TICK_FRAMES 3
/* Wall impact flashes (weapon_explosion.png): 8 frames of 24x24, one frame
 * per game tick, so an impact lives IMPACT_LIFETIME frames. */
#define MAX_IMPACTS 8
#define IMPACT_FRAME_COUNT 8
#define IMPACT_FRAME_DELAY LEVEL_TICK_FRAMES
#define IMPACT_LIFETIME (IMPACT_FRAME_COUNT * IMPACT_FRAME_DELAY)
#define IMPACT_SIZE 24
/* weaponLevel: 0 = no weapon, 1..5 = weapon types (sheet rows 0..4). */
#define MAX_WEAPON_LEVEL 5
#define WEAPON_TYPE_COUNT MAX_WEAPON_LEVEL
#define HUD_LED_COUNT 6
#define HUD_MAX_VALUE 5
#define HUD_DISK_COUNT 3
#define HUD_X_LEFT 8
#define HUD_X_DISKS 72
#define HUD_X_RIGHT 256
/* Rooms occupy y 16..208; the HUD sits in the empty 16 px band below them. */
#define HUD_Y 212
#define TELEPORT_DURATION 42
#define TELEPORT_HALF_DURATION (TELEPORT_DURATION / 2)
#define TELEPORT_FRAME_DURATION 4
#define TELEPORT_FRAME_OFFSET 1
#define TITLE_HOLD_FRAMES 120
/* The image wraps at the plane edge so a -320 pixel scroll centers it. */
#define TITLE_MAP_X 40
#define TITLE_SCROLL_OUT_END -512
#define TITLE_SCROLL_IN_START -192
#define TITLE_SCROLL_IN_END -320
#define TITLE_SCROLL_STEP 4

enum
{
    ANIM_LEFT_STAND,
    ANIM_RIGHT_STAND,
    ANIM_LEFT_RUN,
    ANIM_RIGHT_RUN,
    ANIM_LEFT_JUMP,
    ANIM_RIGHT_JUMP
};

enum
{
    STATE_NORMAL,
    STATE_TELEPORT
};

enum
{
    TITLE_SHOW,
    TITLE_SCROLL_OUT,
    TITLE_SCROLL_IN
};

/* Object animation modes, matching the original EB_ENEM.C shape procedures. */
enum
{
    ANIMATION_NONE,
    ANIMATION_CYCLE,
    ANIMATION_PULSE,
    ANIMATION_CYCLE_PLUS,
    ANIMATION_FLASH,
    ANIMATION_EXIT_INDICATOR
};

static const u8* collisionShapes;
static const u8* collisionGrid;
static u16 collisionWidth;
static u16 collisionHeight;
static u16 collisionShapeCount;
static u32 collisionGridSize;
static u32 worldWidth;
static u32 worldHeight;
static const u8* levelObjects;
static u16 levelObjectCount;
static bool collectedObjects[MAX_LEVEL_OBJECTS];
static u8 collectedDiskCount;
static u8 weaponLevel;
static u8 weaponHeat;
static u8 weaponHeatCooldown;
static u8 hudFrameCounter;
static bool levelComplete;

static s16 playerX = 176;
static s16 playerY = 136;
static s16 playerVelocityY;
static bool playerOnGround;
static u8 playerState;
static u8 teleportTimer;
static s16 teleportTargetX;
static s16 teleportTargetY;
static bool facingRight = TRUE;
static s16 animation = -1;
static u8 animationFrame;
static u8 runAnimationTimer;
static u8 shootingTimer;

/* Hitboxes inside the 24x48 sheet cell, indexed by weaponLevel - 1
 * (1 Impulse blue bolt, 2 Burst pink bar, 3 Pulse fireballs, 4 Beam green, 5 Bow). */
static const u8 shotHitboxLeft[WEAPON_TYPE_COUNT][2] = {
    {5, 5}, {1, 11}, {1, 6}, {1, 8}, {1, 8}
};
static const u8 shotHitboxTop[WEAPON_TYPE_COUNT] = {23, 22, 20, 21, 6};
static const u8 shotHitboxWidth[WEAPON_TYPE_COUNT] = {14, 12, 17, 15, 15};
static const u8 shotHitboxHeight[WEAPON_TYPE_COUNT] = {2, 3, 8, 5, 36};
static bool shotActive;
static s16 shotWorldX;
static s16 shotWorldY;
static s16 shotVelocityX;
static u8 shotCooldown;
/* Sheet row index (0..4) of the active shot: weaponLevel - 1. */
static u8 shotWeaponIndex;
static u8 shotAnimationFrame;
static u8 shotAnimationTimer;
/* Frames per sheet row; the bow is a single static top+bottom frame. */
static const u8 shotAnimationFrameCounts[WEAPON_TYPE_COUNT] = {8, 2, 4, 3, 1};
static u16 visibleScreen = 0xFFFF;

// CRITICAL: Guard variables to detect buffer overflow
static u32 guardBefore = 0xDEADBEEF;

// Place arrays at the end to prevent buffer overflow from corrupting other variables
static Sprite* visibleObjectSprites[MAX_SCREEN_OBJECTS];
static u16 visibleObjectIndices[MAX_SCREEN_OBJECTS];
static u8 visibleObjectCount;
/* Animation state of each visible object; frame -1 is the hidden phase of
 * ANIMATION_CYCLE_PLUS. */
static s8 visibleObjectFrame[MAX_SCREEN_OBJECTS];
static u8 visibleObjectDelay[MAX_SCREEN_OBJECTS];
static s8 visibleObjectDirection[MAX_SCREEN_OBJECTS];
static bool visibleObjectShown[MAX_SCREEN_OBJECTS];
static u8 levelTickTimer;
static u16 levelTick;

typedef struct
{
    s16 x;          /* world position of the flash's top-left corner */
    s16 y;
    u8 timer;       /* frames remaining; 0 means the slot is free */
    Sprite* sprite;
} Impact;

static Impact impacts[MAX_IMPACTS];

// CRITICAL: Guard variable to detect array overflow
static u32 guardAfter = 0xCAFEBABE;

// Sprite pointers - moved to end after all arrays and guard variables
static Sprite* playerSprite;
static Sprite* shotSprite;
static Sprite* hudLeftLeds[HUD_LED_COUNT];
static Sprite* hudRightLeds[HUD_LED_COUNT];
static Sprite* hudDisks[HUD_DISK_COUNT];

static void showError(const char* message);
static void endShot(void);
static void explodeShot(void);

static u16 readLittleEndian16(const u8* data)
{
    return (u16)data[0] | ((u16)data[1] << 8);
}

static const u8* getLevelObject(u16 objectIndex);

static bool loadCollisionData(void)
{
    const u8* data = Level1Collision;
    u32 gridOffset;
    u32 gridCellCount;

    if (data == NULL || sizeof(Level1Collision) < 6)
        return FALSE;

    collisionWidth = readLittleEndian16(data);
    collisionHeight = readLittleEndian16(data + 2);
    collisionShapeCount = readLittleEndian16(data + 4);
    if (collisionWidth == 0 || collisionHeight == 0
        || collisionWidth % LEVEL_SCREEN_COLUMNS != 0
        || collisionHeight % LEVEL_SCREEN_ROWS != 0
        || collisionShapeCount == 0
        || collisionShapeCount > (sizeof(Level1Collision) - 6) / 4)
        return FALSE;

    gridOffset = 6 + (u32)collisionShapeCount * 4;
    gridCellCount = (u32)collisionWidth * collisionHeight;
    if (gridCellCount > (sizeof(Level1Collision) - gridOffset) / 2)
        return FALSE;

    collisionShapes = data + 6;
    collisionGrid = data + gridOffset;
    collisionGridSize = gridCellCount * 2;
    worldWidth = (u32)(collisionWidth / LEVEL_SCREEN_COLUMNS)
        * LEVEL_SCREEN_WIDTH;
    worldHeight = (u32)(collisionHeight / LEVEL_SCREEN_ROWS)
        * LEVEL_SCREEN_HEIGHT;
    return TRUE;
}

static bool loadLevelObjects(void)
{
    u16 objectIndex;

    levelObjects = Level1ObjectData;
    if (levelObjects == NULL || sizeof(Level1ObjectData) < 2)
        return FALSE;

    levelObjectCount = readLittleEndian16(levelObjects);
    if (levelObjectCount > MAX_LEVEL_OBJECTS
        || levelObjectCount > (sizeof(Level1ObjectData) - 2)
            / OBJECT_RECORD_SIZE)
        return FALSE;

    for (objectIndex = 0; objectIndex < levelObjectCount; objectIndex++)
    {
        const u8* object = getLevelObject(objectIndex);
        u8 screen;

        if (object == NULL)
            return FALSE;
        screen = object[1];
        if (screen % 16 >= collisionWidth / LEVEL_SCREEN_COLUMNS
            || screen / 16 >= collisionHeight / LEVEL_SCREEN_ROWS
            || object[2] >= LEVEL_SCREEN_COLUMNS
            || object[3] >= LEVEL_SCREEN_ROWS)
            return FALSE;

        if (object[0] == OBJECT_TYPE_TELEPORT && object[5] != 0xFF
            && (object[5] % 16 >= collisionWidth / LEVEL_SCREEN_COLUMNS
                || object[5] / 16 >= collisionHeight / LEVEL_SCREEN_ROWS
                || object[6] >= LEVEL_SCREEN_COLUMNS
                || object[7] >= LEVEL_SCREEN_ROWS))
            return FALSE;

        if (object[OBJECT_FIELD_SHEET] > OBJECT_SHEET_DECORATIONS
            || object[OBJECT_FIELD_PALETTE] > 3
            || object[OBJECT_FIELD_ANIMATION] > ANIMATION_EXIT_INDICATOR
            || object[OBJECT_FIELD_FRAME_COUNT] == 0
            || object[OBJECT_FIELD_FRAME_COUNT] > MAX_ANIMATION_FRAMES
            || object[OBJECT_FIELD_START_FRAME]
                >= object[OBJECT_FIELD_FRAME_COUNT])
            return FALSE;
    }

    return TRUE;
}

static const u8* getLevelObject(u16 objectIndex)
{
    const u32 offset = 2 + (u32)objectIndex * OBJECT_RECORD_SIZE;

    if (levelObjects == NULL || objectIndex >= levelObjectCount
        || offset > sizeof(Level1ObjectData)
        || sizeof(Level1ObjectData) - offset < OBJECT_RECORD_SIZE)
        return NULL;

    return levelObjects + offset;
}

static u8 getObjectType(const u8* object)
{
    return object[0];
}

static u8 getObjectScreen(const u8* object)
{
    return object[1];
}

static u32 getObjectWorldX(const u8* object)
{
    return (u32)(getObjectScreen(object) % 16) * LEVEL_SCREEN_WIDTH
        + (u32)object[2] * COLLISION_CELL_SIZE
        + LEVEL_SCREEN_OFFSET_X;
}

static u32 getObjectWorldY(const u8* object)
{
    return (u32)(getObjectScreen(object) / 16) * LEVEL_SCREEN_HEIGHT
        + (u32)object[3] * COLLISION_CELL_SIZE
        + LEVEL_SCREEN_OFFSET_Y;
}

static bool rectangleHitsSolid(
    s16 x,
    s16 y,
    u8 offsetX,
    u8 offsetY,
    u8 width,
    u8 height
)
{
    const s16 left = x + offsetX;
    const s16 top = y + offsetY;
    const s16 right = left + width;
    const s16 bottom = top + height;
    s16 roomColumn;
    s16 roomRow;

    if (left < 0 || top < 0
        || (u32)right > worldWidth || (u32)bottom > worldHeight)
        return TRUE;

    for (roomRow = top / LEVEL_SCREEN_HEIGHT;
         roomRow <= (bottom - 1) / LEVEL_SCREEN_HEIGHT;
         roomRow++)
    {
        s16 cellY;

        for (cellY = 0; cellY < LEVEL_SCREEN_ROWS; cellY++)
        {
            const s16 cellTop =
                roomRow * LEVEL_SCREEN_HEIGHT + LEVEL_SCREEN_OFFSET_Y
                + cellY * COLLISION_CELL_SIZE;

            if (top >= cellTop + COLLISION_CELL_SIZE || bottom <= cellTop)
                continue;

            for (roomColumn = left / LEVEL_SCREEN_WIDTH;
                 roomColumn <= (right - 1) / LEVEL_SCREEN_WIDTH;
                 roomColumn++)
            {
                s16 cellX;

                for (cellX = 0; cellX < LEVEL_SCREEN_COLUMNS; cellX++)
                {
                    const s16 cellLeft =
                        roomColumn * LEVEL_SCREEN_WIDTH + LEVEL_SCREEN_OFFSET_X
                        + cellX * COLLISION_CELL_SIZE;
                    const s16 cellRight = cellLeft + COLLISION_CELL_SIZE;
                    const u32 mapCellX =
                        (u32)roomColumn * LEVEL_SCREEN_COLUMNS + cellX;
                    const u32 mapCellY =
                        (u32)roomRow * LEVEL_SCREEN_ROWS + cellY;
                    u32 cellOffset;
                    u8 slot;

                    if (left >= cellRight || right <= cellLeft)
                        continue;

                    if (collisionGrid == NULL || collisionShapes == NULL
                        || mapCellX >= collisionWidth
                        || mapCellY >= collisionHeight)
                        return TRUE;

                    cellOffset =
                        (mapCellY * collisionWidth + mapCellX) * 2;
                    if (cellOffset > collisionGridSize
                        || collisionGridSize - cellOffset < 2)
                        return TRUE;

                    for (slot = 0; slot < 2; slot++)
                    {
                        const u8 shapeId = collisionGrid[cellOffset + slot];
                        const u8* shape;
                        u32 shapeOffset;
                        s16 solidLeft;
                        s16 solidTop;
                        s16 solidRight;
                        s16 solidBottom;

                        if (shapeId == 0)
                            continue;

                        if (shapeId > collisionShapeCount)
                            return TRUE;

                        shapeOffset = (u32)(shapeId - 1) * 4;
                        if (shapeOffset > (u32)collisionShapeCount * 4
                            || (u32)collisionShapeCount * 4 - shapeOffset < 4)
                            return TRUE;

                        shape = collisionShapes + shapeOffset;
                        solidLeft = cellLeft + shape[0];
                        solidRight = cellLeft + shape[1];
                        solidTop = cellTop + shape[2];
                        solidBottom = cellTop + shape[3];

                        if (left < solidRight && right > solidLeft
                            && top < solidBottom && bottom > solidTop)
                            return TRUE;
                    }
                }
            }
        }
    }

    return FALSE;
}

static bool playerHasGroundSupportAt(s16 x, s16 y)
{
    const u32 centerX = x + PLAYER_WIDTH / 2;
    const u16 roomOffsetX = centerX % LEVEL_SCREEN_WIDTH;

    if (rectangleHitsSolid(
            x,
            y + 1,
            PLAYER_COLLISION_X,
            PLAYER_COLLISION_Y,
            PLAYER_COLLISION_WIDTH,
            PLAYER_COLLISION_HEIGHT))
        return TRUE;

    if (roomOffsetX > SCREEN_SEAM_SUPPORT_RANGE
        && roomOffsetX < LEVEL_SCREEN_WIDTH - SCREEN_SEAM_SUPPORT_RANGE)
        return FALSE;

    return (x >= SCREEN_SEAM_SUPPORT_OFFSET
            && rectangleHitsSolid(
                x - SCREEN_SEAM_SUPPORT_OFFSET,
                y + 1,
                PLAYER_COLLISION_X,
                PLAYER_COLLISION_Y,
                PLAYER_COLLISION_WIDTH,
                PLAYER_COLLISION_HEIGHT))
        || rectangleHitsSolid(
            x + SCREEN_SEAM_SUPPORT_OFFSET,
            y + 1,
            PLAYER_COLLISION_X,
            PLAYER_COLLISION_Y,
            PLAYER_COLLISION_WIDTH,
            PLAYER_COLLISION_HEIGHT);
}

static bool playerHasGroundSupport(void)
{
    return playerHasGroundSupportAt(playerX, playerY);
}

static void movePlayerHorizontally(s16 distance)
{
    const s16 direction = (distance < 0) ? -1 : 1;
    s16 step;

    for (step = 0; step < (distance < 0 ? -distance : distance); step++)
    {
        if (rectangleHitsSolid(
                playerX + direction,
                playerY,
                PLAYER_COLLISION_X,
                PLAYER_COLLISION_Y,
                PLAYER_COLLISION_WIDTH,
                PLAYER_COLLISION_HEIGHT))
            break;
        playerX += direction;
    }
}

static void movePlayerVertically(s16 distance)
{
    const s16 direction = (distance < 0) ? -1 : 1;
    s16 step;

    playerOnGround = FALSE;
    for (step = 0; step < (distance < 0 ? -distance : distance); step++)
    {
        if (rectangleHitsSolid(
                playerX,
                playerY + direction,
                PLAYER_COLLISION_X,
                PLAYER_COLLISION_Y,
                PLAYER_COLLISION_WIDTH,
                PLAYER_COLLISION_HEIGHT))
        {
            if (direction > 0)
                playerOnGround = TRUE;
            playerVelocityY = 0;
            break;
        }
        if (direction > 0 && playerHasGroundSupportAt(playerX, playerY))
        {
            playerOnGround = TRUE;
            playerVelocityY = 0;
            break;
        }
        playerY += direction;
    }
}

static void updatePlayer(s16 horizontalInput, bool jumpPressed)
{
    if (horizontalInput != 0)
    {
        facingRight = horizontalInput > 0;
        movePlayerHorizontally(horizontalInput);
    }

    if (jumpPressed && playerOnGround)
    {
        playerVelocityY = PLAYER_JUMP_INITIAL_VELOCITY;
        playerOnGround = FALSE;
    }
    else if (playerOnGround && !playerHasGroundSupport())
    {
        playerOnGround = FALSE;
    }

    if (!playerOnGround)
    {
        if (playerVelocityY < 8)
            playerVelocityY++;
        movePlayerVertically(playerVelocityY);
    }
}

static void updateShotSprite(u32 cameraX, u32 cameraY)
{
    const u8 direction = shotVelocityX > 0 ? 0 : 1;
    u16 animationRow = (u16)shotWeaponIndex * 2 + direction;
    const Animation* shotAnimation;

    // CRITICAL: Check for corrupted pointer (odd address) at the very start
    if ((u32)shotSprite & 1)
    {
        showError("UPDATE SHOT SPRITE: ODD ADDRESS");
        shotActive = FALSE;
        return;
    }

    // PROTECTION: Check NULL pointer at the very start - HARDENED
    if (shotSprite == NULL)
    {
        showError("UPDATE SHOT SPRITE: NULL");
        shotActive = FALSE;
        return;
    }

    if (shotWeaponIndex >= WEAPON_TYPE_COUNT)
    {
        showError("SHOT SPRITE LEVEL ERROR");
        shotActive = FALSE;
        return;
    }

    if (WeaponShots.numAnimation == 0)
    {
        showError("WEAPON SHOTS ANIM COUNT ZERO");
        return;
    }
        
    if (animationRow >= WeaponShots.numAnimation)
    {
        showError("ANIMATION ROW OUT OF BOUNDS");
        animationRow = 0;
    }

    // PROTECTION: Check again before using shotSprite
    if (shotSprite == NULL)
    {
        showError("SHOT SPRITE BECAME NULL DURING UPDATE");
        shotActive = FALSE;
        return;
    }
    
    // PROTECTION: Verify animation row is valid before setting animation
    if (animationRow >= WeaponShots.numAnimation)
    {
        showError("ANIM ROW INVALID BEFORE SPR_SETANIM");
        return;
    }
    
    // PROTECTION: Check WeaponShots.animations array is not NULL
    if (WeaponShots.animations == NULL)
    {
        showError("WEAPON SHOTS ANIMATIONS NULL");
        return;
    }
    
    // DEBUG STEP 4: Add SPR_setFrame
    SPR_setAnim(shotSprite, animationRow);
    shotAnimation = WeaponShots.animations[animationRow];
    if (shotAnimation != NULL && shotAnimation->numFrame > 0)
    {
        // PROTECTION: Check shotSprite is not null and animation is valid before setting frame
        if (shotSprite != NULL)
        {
            if (shotAnimation->numFrame <= 0)
            {
                showError("BAD FRAME COUNT FOR SHOT ANIM");
                return;
            }
            u16 frameIndex = shotAnimationFrame % shotAnimation->numFrame;
            if (frameIndex >= shotAnimation->numFrame)
                frameIndex = 0;
            SPR_setFrame(shotSprite, frameIndex);
        }
    }

    // PROTECTION: Final check before positioning
    if (shotSprite != NULL)
    {
        // CRITICAL: Check for corrupted pointer (odd address)
        if ((u32)shotSprite & 1)
        {
            showError("SHOT SPRITE ODD AT END UPDATE");
            shotActive = FALSE;
            return;
        }
        
        SPR_setPosition(
            shotSprite,
            shotWorldX - (s16)cameraX,
            shotWorldY - (s16)cameraY);
        SPR_setVisibility(shotSprite, VISIBLE);
    }
    else
    {
        showError("SHOT SPRITE NULL AT END OF UPDATE");
        shotActive = FALSE;
    }
}

static void startShot(u32 cameraX, u32 cameraY)
{
    const u8 direction = facingRight ? 0 : 1;
    static const u8 heatIncrease[MAX_WEAPON_LEVEL + 1] = {0, 1, 1, 2, 3, 5};

    // Block shots if weapon is overheated
    if (weaponHeat >= 5)
        return;

    // CRITICAL: Check for corrupted pointer (odd address) at the very start
    if ((u32)shotSprite & 1)
    {
        showError("START SHOT: ODD ADDRESS");
        shotActive = FALSE;
        return;
    }

    // PROTECTION: Check NULL pointer at the very start - HARDENED
    if (shotSprite == NULL)
    {
        showError("START SHOT: NULL SPRITE");
        shotActive = FALSE;
        return;
    }

    if (weaponLevel == 0 || weaponLevel > MAX_WEAPON_LEVEL)
    {
        showError("WEAPON LEVEL ERROR");
        return;
    }

    shotWeaponIndex = weaponLevel - 1;

    shotActive = TRUE;
    
    shotVelocityX = facingRight ? 6 : -6;
    shotWorldX = playerX
        + (facingRight ? PLAYER_RIGHT_MUZZLE_X : PLAYER_LEFT_MUZZLE_X)
        - shotHitboxLeft[shotWeaponIndex][direction]
        - shotHitboxWidth[shotWeaponIndex] / 2;
    shotWorldY = playerY + PLAYER_HEIGHT / 2
        - shotHitboxTop[shotWeaponIndex]
        - shotHitboxHeight[shotWeaponIndex] / 2;
    shotAnimationFrame = 0;
    shotAnimationTimer = 0;
    shotCooldown = 8;
    shootingTimer = 8;
    if (weaponHeat + heatIncrease[weaponLevel] > 5)
        weaponHeat = 5;
    else
        weaponHeat += heatIncrease[weaponLevel];
    weaponHeatCooldown = 4;
    if (rectangleHitsSolid(
            shotWorldX + shotHitboxLeft[shotWeaponIndex][direction],
            shotWorldY + shotHitboxTop[shotWeaponIndex],
            0,
            0,
            shotHitboxWidth[shotWeaponIndex],
            shotHitboxHeight[shotWeaponIndex]))
    {
        explodeShot();
        endShot();
        return;
    }

    // PROTECTION: Final check before updating sprite
    if (shotSprite == NULL)
    {
        showError("START SHOT: SPRITE NULL");
        shotActive = FALSE;
        return;
    }

    updateShotSprite(cameraX, cameraY);
    
    // PROTECTION: Verify shotSprite is still valid after updateShotSprite
    if (shotSprite == NULL)
    {
        showError("SHOT SPRITE LOST AFTER UPDATE IN START");
        shotActive = FALSE;
        return;
    }
    
    // CRITICAL: Check for corrupted pointer (odd address)
    if ((u32)shotSprite & 1)
    {
        showError("SHOT SPRITE CORRUPTED IN START");
        shotActive = FALSE;
        shotSprite = NULL;
    }
}

static void endShot(void)
{
    // PROTECTION: Check NULL pointer at the very start
    if (shotSprite == NULL)
    {
        shotActive = FALSE;
        return;
    }
    
    // CRITICAL: Check for odd address before using sprite
    if ((u32)shotSprite & 1)
    {
        showError("SHOT SPRITE ODD IN END");
        shotSprite = NULL;
        shotActive = FALSE;
        return;
    }
    
    shotActive = FALSE;
    SPR_setVisibility(shotSprite, HIDDEN);
}

static void spawnImpact(s16 worldX, s16 worldY)
{
    u8 slot = 0;
    u8 index;

    /* Reuse the impact closest to expiring when every slot is busy. */
    for (index = 0; index < MAX_IMPACTS; index++)
    {
        if (impacts[index].timer == 0)
        {
            slot = index;
            break;
        }
        if (impacts[index].timer < impacts[slot].timer)
            slot = index;
    }

    if (impacts[slot].sprite == NULL)
        return;

    impacts[slot].x = worldX;
    impacts[slot].y = worldY;
    impacts[slot].timer = IMPACT_LIFETIME;
    SPR_setFrame(impacts[slot].sprite, 0);
}

/* Visual-only wall hit, as xplode()/bow_end_proc in the original: the bow
 * bursts into three flashes along its height, other shots into one. */
static void explodeShot(void)
{
    const s16 direction = shotVelocityX > 0 ? 1 : -1;

    if (shotWeaponIndex == MAX_WEAPON_LEVEL - 1)
    {
        spawnImpact(shotWorldX - direction, shotWorldY);
        spawnImpact(shotWorldX + direction * 8, shotWorldY + 12);
        spawnImpact(shotWorldX + direction, shotWorldY + 24);
    }
    else
    {
        /* Single shots sit in the middle of the 24x48 sheet cell. */
        spawnImpact(
            shotWorldX,
            shotWorldY + (SHOT_SPRITE_HEIGHT - IMPACT_SIZE) / 2);
    }
}

static void removeImpact(Impact* impact)
{
    impact->timer = 0;
    if (impact->sprite != NULL)
        SPR_setVisibility(impact->sprite, HIDDEN);
}

/* Runs every frame: counts each impact down, picks its animation frame from
 * the remaining time and frees it once the timer runs out or it scrolls out. */
static void updateImpacts(u32 cameraX, u32 cameraY)
{
    u8 index;

    for (index = 0; index < MAX_IMPACTS; index++)
    {
        Impact* impact = &impacts[index];
        s16 screenX;
        s16 screenY;
        u8 frame;

        if (impact->timer == 0 || impact->sprite == NULL)
            continue;

        impact->timer--;
        if (impact->timer == 0)
        {
            removeImpact(impact);
            continue;
        }

        screenX = impact->x - (s16)cameraX;
        screenY = impact->y - (s16)cameraY;
        /* Impacts left behind in another room are dropped. */
        if (screenX + IMPACT_SIZE <= 0 || screenX >= LEVEL_SCREEN_WIDTH
            || screenY + IMPACT_SIZE <= 0 || screenY >= LEVEL_SCREEN_HEIGHT)
        {
            removeImpact(impact);
            continue;
        }

        frame = (IMPACT_LIFETIME - impact->timer) / IMPACT_FRAME_DELAY;
        if (frame >= IMPACT_FRAME_COUNT)
            frame = IMPACT_FRAME_COUNT - 1;
        SPR_setFrame(impact->sprite, frame);
        SPR_setPosition(impact->sprite, screenX, screenY);
        SPR_setVisibility(impact->sprite, VISIBLE);
    }
}

static void updateShot(u32 cameraX, u32 cameraY)
{
    const s16 screenLeft = (s16)cameraX;
    const u8 direction = (shotVelocityX > 0) ? 0 : 1;
    s16 shotScreenX;
    s16 shotScreenY;

    // CRITICAL: Check for corrupted pointer (odd address) at the very start
    if ((u32)shotSprite & 1)
    {
        showError("UPDATE SHOT: ODD ADDRESS");
        shotActive = FALSE;
        return;
    }

    // PROTECTION: Check NULL pointer at the very start
    if (shotSprite == NULL)
    {
        shotActive = FALSE;
        return;
    }

    if (shotCooldown > 0)
        shotCooldown--;

    if (!shotActive)
        return;

    // PROTECTION: Double-check after checking shotActive
    if (shotSprite == NULL)
    {
        shotActive = FALSE;
        return;
    }

    if (shotWeaponIndex >= WEAPON_TYPE_COUNT)
    {
        showError("SHOT: WEAPON LEVEL OVERFLOW");
        endShot();
        return;
    }

    shotWorldX += shotVelocityX;
    shotScreenX = shotWorldX - screenLeft;
    shotScreenY = shotWorldY - (s16)cameraY;
    /* Leaving the room just removes the shot, like the original OBJ_OUT path. */
    if (shotScreenX + SHOT_SPRITE_WIDTH <= 0
        || shotScreenX >= LEVEL_SCREEN_WIDTH
        || shotScreenY < 0
        || shotWorldX + SHOT_SPRITE_WIDTH > screenLeft + LEVEL_SCREEN_WIDTH
        || shotScreenY + SHOT_SPRITE_HEIGHT > LEVEL_SCREEN_HEIGHT)
    {
        endShot();
        return;
    }
    if (rectangleHitsSolid(
            shotWorldX + shotHitboxLeft[shotWeaponIndex][direction],
            shotWorldY + shotHitboxTop[shotWeaponIndex],
            0,
            0,
            shotHitboxWidth[shotWeaponIndex],
            shotHitboxHeight[shotWeaponIndex]))
    {
        explodeShot();
        endShot();
        return;
    }

    shotAnimationTimer++;
    if (shotAnimationTimer >= SHOT_ANIMATION_FRAME_DELAY)
    {
        shotAnimationTimer = 0;
        shotAnimationFrame++;
        if (shotAnimationFrame >= shotAnimationFrameCounts[shotWeaponIndex])
        {
            shotAnimationFrame = 0;
            if (shotWeaponIndex == SHOT_SHORT_RANGE_LEVEL - 1)
            {
                endShot();
                return;
            }
        }
    }
    
    // PROTECTION: Check before calling updateShotSprite
    if (shotSprite == NULL)
    {
        showError("SHOT SPRITE NULL BEFORE UPDATE");
        shotActive = FALSE;
        return;
    }
    
    updateShotSprite(cameraX, cameraY);
}

static void updatePlayerAnimation(bool moving)
{
    s16 nextAnimation;

    if (playerState == STATE_TELEPORT)
        return;

    if (!playerOnGround)
        nextAnimation = facingRight ? ANIM_RIGHT_JUMP : ANIM_LEFT_JUMP;
    else if (shootingTimer > 0)
        nextAnimation = facingRight ? ANIM_RIGHT_STAND : ANIM_LEFT_STAND;
    else if (moving)
        nextAnimation = facingRight ? ANIM_RIGHT_RUN : ANIM_LEFT_RUN;
    else
        nextAnimation = facingRight ? ANIM_RIGHT_STAND : ANIM_LEFT_STAND;

    if (nextAnimation != animation)
    {
        animation = nextAnimation;
        animationFrame = 0;
        runAnimationTimer = 0;
        if (playerSprite != NULL)
            SPR_setAnim(playerSprite, animation);
    }
    else if (moving && playerOnGround)
    {
        runAnimationTimer++;
        if (runAnimationTimer >= 4)
        {
            runAnimationTimer = 0;
            animationFrame = (animationFrame + 1) % 10;
        }
    }
    else
    {
        animationFrame = 0;
    }

    if (playerSprite != NULL)
        SPR_setFrame(playerSprite, animationFrame);
}

static void beginTeleport(const u8* object)
{
    u32 targetX;
    u32 targetY;

    if (object == NULL)
        return;

    targetX =
        (u32)(object[5] % 16) * LEVEL_SCREEN_WIDTH
        + LEVEL_SCREEN_OFFSET_X
        + (u32)object[6] * COLLISION_CELL_SIZE;
    targetY =
        (u32)(object[5] / 16) * LEVEL_SCREEN_HEIGHT
        + LEVEL_SCREEN_OFFSET_Y
        + (u32)object[7] * COLLISION_CELL_SIZE;

    teleportTargetX = targetX;
    teleportTargetY = (targetY > PLAYER_HEIGHT)
        ? targetY - PLAYER_HEIGHT : 0;
    teleportTimer = 0;
    playerState = STATE_TELEPORT;
    playerVelocityY = 0;
    playerOnGround = FALSE;
    endShot();
    animation = -1;
    animationFrame = 0;
    if (playerSprite != NULL)
    {
        SPR_setAnim(playerSprite, ANIM_LEFT_STAND);
        SPR_setFrame(playerSprite, TELEPORT_FRAME_OFFSET);
        SPR_setVisibility(playerSprite, VISIBLE);
    }
}

static void updateTeleport(void)
{
    u8 frame;

    if (teleportTimer == TELEPORT_HALF_DURATION)
    {
        playerX = teleportTargetX;
        playerY = teleportTargetY;
        playerVelocityY = 0;
        playerOnGround = playerHasGroundSupport();
    }

    if (teleportTimer < TELEPORT_HALF_DURATION)
    {
        frame = teleportTimer / TELEPORT_FRAME_DURATION;
    }
    else
    {
        frame = (TELEPORT_DURATION - 1 - teleportTimer)
            / TELEPORT_FRAME_DURATION;
    }
    if (frame >= 6)
        frame = 5;

    if (playerSprite != NULL)
        SPR_setFrame(playerSprite, frame + TELEPORT_FRAME_OFFSET);
    teleportTimer++;
    if (teleportTimer >= TELEPORT_DURATION)
    {
        playerState = STATE_NORMAL;
        playerOnGround = playerHasGroundSupport();
        playerVelocityY = 0;
    }
}

static void showError(const char* message)
{
    VDP_setEnable(TRUE);
    PAL_setColor(PAL0 * 16, RGB24_TO_VDPCOLOR(0x000000));
    PAL_setColor(PAL0 * 16 + 15, RGB24_TO_VDPCOLOR(0xFFFFFF));
    VDP_setTextPalette(PAL0);
    VDP_setTextPriority(1);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
    VDP_drawText("====ERROR====", 5, 10);
    VDP_drawText(message, 5, 12);
    VDP_drawText("==============", 5, 14);
    while (1)
        SYS_doVBlankProcess();
}

extern u32 pcState;
extern u32 addrState;

static void showHardwareError(const char* message)
{
    char pcText[] = "PC=00000000";
    char addressText[] = "ADDR=00000000";

    SYS_setInterruptMaskLevel(7);
    /* SGDK's default callbacks clear their earlier exception dump here. */
    VDP_init();
    PAL_setColor(PAL0 * 16, RGB24_TO_VDPCOLOR(0x003080));
    PAL_setColor(PAL0 * 16 + 15, RGB24_TO_VDPCOLOR(0xFFFFFF));
    VDP_setTextPalette(PAL0);
    intToHex(pcState, pcText + 3, 8);
    intToHex(addrState, addressText + 5, 8);
    VDP_drawText(message, 2, 3);
    VDP_drawText(pcText, 2, 6);
    VDP_drawText(addressText, 2, 8);

    while (1);
}

static void busErrorHandler(void)
{
    showHardwareError("BUS ERROR - 68000");
}

static void addressErrorHandler(void)
{
    showHardwareError("ADDRESS ERROR - 68000");
}

static bool drawTitleImage(const Image* image, VDPPlane plane)
{
    /* The title tiles share one VRAM bank; the caller hides the planes while it is replaced. */
    if (!VDP_loadTileSet(image->tileset, LEVEL1_TILE_INDEX, DMA))
        return FALSE;

    return VDP_setTileMapEx(
        plane,
        image->tilemap,
        TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, LEVEL1_TILE_INDEX),
        TITLE_MAP_X,
        0,
        0,
        0,
        image->tilemap->w,
        image->tilemap->h,
        CPU);
}

static void showTitleScreen(void)
{
    const u16 titleButtons = BUTTON_START | BUTTON_A | BUTTON_B | BUTTON_C;
    u16 previousJoy = JOY_readJoypad(JOY_1);
    u16 frameTimer = 0;
    s16 scrollPosition = TITLE_SCROLL_IN_END;
    const Image* currentImage = &ElectroManTitle1;
    const Image* nextImage;
    VDPPlane currentPlane = BG_A;
    VDPPlane nextPlane;
    u8 transition = TITLE_SHOW;

    VDP_setEnable(FALSE);
    VDP_setScrollingMode(HSCROLL_PLANE, VSCROLL_PLANE);
    PAL_setPalette(PAL0, ElectroManTitle1.palette->data, DMA);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
    if (!drawTitleImage(currentImage, currentPlane))
    {
        VDP_setEnable(TRUE);
        showError("TITLE IMAGE ERROR");
    }
    VDP_setHorizontalScroll(currentPlane, TITLE_SCROLL_IN_END);
    VDP_setHorizontalScroll(BG_B, 0);
    VDP_setEnable(TRUE);

    while (TRUE)
    {
        const u16 joy = JOY_readJoypad(JOY_1);

        if ((joy & titleButtons) && !(previousJoy & titleButtons))
            break;

        previousJoy = joy;

        if (transition == TITLE_SHOW)
        {
            if (++frameTimer >= TITLE_HOLD_FRAMES)
            {
                frameTimer = 0;
                scrollPosition = TITLE_SCROLL_IN_END;
                transition = TITLE_SCROLL_OUT;
            }
        }
        else if (transition == TITLE_SCROLL_OUT)
        {
            scrollPosition -= TITLE_SCROLL_STEP;
            VDP_setHorizontalScroll(currentPlane, scrollPosition);

            if (scrollPosition <= TITLE_SCROLL_OUT_END)
            {
                nextImage = (currentImage == &ElectroManTitle1)
                    ? &ElectroManTitle2 : &ElectroManTitle1;
                nextPlane = (currentPlane == BG_A) ? BG_B : BG_A;
                VDP_setEnable(FALSE);
                VDP_clearPlane(currentPlane, TRUE);
                if (!drawTitleImage(nextImage, nextPlane))
                {
                    VDP_setEnable(TRUE);
                    showError("TITLE IMAGE ERROR");
                }
                currentImage = nextImage;
                currentPlane = nextPlane;
                scrollPosition = TITLE_SCROLL_IN_START;
                VDP_setHorizontalScroll(currentPlane, scrollPosition);
                VDP_setEnable(TRUE);
                transition = TITLE_SCROLL_IN;
            }
        }
        else
        {
            scrollPosition -= TITLE_SCROLL_STEP;
            VDP_setHorizontalScroll(currentPlane, scrollPosition);

            if (scrollPosition <= TITLE_SCROLL_IN_END)
            {
                scrollPosition = TITLE_SCROLL_IN_END;
                VDP_setHorizontalScroll(currentPlane, scrollPosition);
                transition = TITLE_SHOW;
            }
        }

        SYS_doVBlankProcess();
    }

    VDP_setHorizontalScroll(BG_A, 0);
    VDP_setHorizontalScroll(BG_B, 0);
    VDP_setVerticalScroll(BG_A, 0);
    VDP_setVerticalScroll(BG_B, 0);
}

static void showLoadingScreen(void)
{
    const u16 spriteAttributes =
        TILE_ATTR_FULL(PAL0, TRUE, FALSE, FALSE, 0);
    Sprite* indicator;
    u8 frame;

    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
    PAL_setPalette(PAL0, LoadingPalette.data, CPU);
    VDP_drawImageEx(
        BG_B,
        &LoadingRow,
        TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, LEVEL1_TILE_INDEX),
        0,
        24,
        TRUE,
        TRUE);

    indicator = SPR_addSprite(
        &LoadingSprites, 12 * 24 - 6, 8 * 24, spriteAttributes);
    if (indicator == NULL)
        showError("LOADING SPRITE ERROR");

    for (frame = 0; frame < 24; frame++)
    {
        if ((frame % 3) == 0)
            SPR_setFrame(indicator, (frame / 3) & 1);
        SPR_update();
        SYS_doVBlankProcess();
    }

    SPR_releaseSprite(indicator);
    SPR_update();
}

static void releaseVisibleObjects(void)
{
    u8 index;

    // CRITICAL: Check guards before array operations
    if (guardBefore != 0xDEADBEEF)
        showError("GUARD BEFORE CORRUPTED IN RELEASE");
    if (guardAfter != 0xCAFEBABE)
        showError("GUARD AFTER CORRUPTED IN RELEASE");

    // CRITICAL: Clamp visibleObjectCount if corrupted
    if (visibleObjectCount > MAX_SCREEN_OBJECTS)
    {
        showError("VISIBLE COUNT CORRUPT IN RELEASE");
        visibleObjectCount = MAX_SCREEN_OBJECTS;
    }

    for (index = 0; index < MAX_SCREEN_OBJECTS; index++)
    {
        // PROTECTION: Always iterate through all slots to ensure cleanup
        // HARDENED: Verify pointer is valid before dereferencing
        if (visibleObjectSprites[index] != NULL)
        {
            // CRITICAL: Check for odd address before release
            if ((u32)visibleObjectSprites[index] & 1)
            {
                showError("OBJECT SPRITE ODD IN RELEASE");
                visibleObjectSprites[index] = NULL;
            }
            else
            {
                SPR_releaseSprite(visibleObjectSprites[index]);
                visibleObjectSprites[index] = NULL;
            }
        }
        visibleObjectIndices[index] = 0;
    }
    visibleObjectCount = 0;
}

static const SpriteDefinition* getObjectSheet(const u8* object)
{
    switch (object[OBJECT_FIELD_SHEET])
    {
        case OBJECT_SHEET_BATTERIES:
            return &Level1Batteries;
        case OBJECT_SHEET_DECORATIONS:
            return &Level1Decorations;
        default:
            return &Level1Objects;
    }
}

static bool exitIndicatorShown(void)
{
    return collectedDiskCount >= HUD_DISK_COUNT && (levelTick & 0x04);
}

static void showVisibleObject(u8 index, const u8* object)
{
    Sprite* sprite = visibleObjectSprites[index];
    s8 frame = visibleObjectFrame[index];

    if (sprite == NULL)
        return;

    if (frame < 0)
        frame = 0;
    SPR_setFrame(sprite, object[OBJECT_FIELD_FRAME] + frame);
    SPR_setVisibility(
        sprite, visibleObjectShown[index] ? VISIBLE : HIDDEN);
}

/* Mirrors the *_init procedures: cycling objects start on their placed
 * frame, "plus" cycles and flashing objects start hidden. */
static void initObjectAnimation(u8 index, const u8* object)
{
    const u8 mode = object[OBJECT_FIELD_ANIMATION];
    const u8 startFrame = object[OBJECT_FIELD_START_FRAME];
    u8 delay = object[OBJECT_FIELD_INITIAL_DELAY];

    if (delay == RANDOM_INITIAL_DELAY)
    {
        const u8 period = (mode == ANIMATION_CYCLE_PLUS)
            ? object[OBJECT_FIELD_OFF_DELAY]
            : object[OBJECT_FIELD_DELAYS + startFrame];
        delay = random() % ((u16)period + 1);
    }

    visibleObjectFrame[index] = startFrame;
    visibleObjectDelay[index] = delay;
    visibleObjectDirection[index] = 1;
    visibleObjectShown[index] = TRUE;
    switch (mode)
    {
        case ANIMATION_CYCLE_PLUS:
            visibleObjectFrame[index] = -1;
            visibleObjectShown[index] = FALSE;
            break;
        case ANIMATION_FLASH:
            visibleObjectShown[index] = FALSE;
            break;
        case ANIMATION_EXIT_INDICATOR:
            visibleObjectShown[index] = exitIndicatorShown();
            break;
        default:
            break;
    }
    showVisibleObject(index, object);
}

/* One 20 Hz step of every visible object's animation (EB_ENEM.C shape procs). */
static void tickObjectAnimations(void)
{
    u8 index;

    for (index = 0; index < visibleObjectCount && index < MAX_SCREEN_OBJECTS;
         index++)
    {
        const u8* object;
        const u8* delays;
        u8 frameCount;
        s8 frame;

        if (visibleObjectSprites[index] == NULL)
            continue;
        object = getLevelObject(visibleObjectIndices[index]);
        if (object == NULL)
            continue;

        delays = object + OBJECT_FIELD_DELAYS;
        frameCount = object[OBJECT_FIELD_FRAME_COUNT];
        frame = visibleObjectFrame[index];
        switch (object[OBJECT_FIELD_ANIMATION])
        {
            case ANIMATION_CYCLE:
                if (visibleObjectDelay[index] > 0)
                    visibleObjectDelay[index]--;
                else
                {
                    frame = (frame + 1) % frameCount;
                    visibleObjectDelay[index] = delays[(u8)frame];
                }
                break;

            case ANIMATION_PULSE:
                if (visibleObjectDelay[index] > 0)
                    visibleObjectDelay[index]--;
                else
                {
                    frame += visibleObjectDirection[index];
                    if (frame < 0)
                    {
                        frame = 0;
                        visibleObjectDirection[index] = 1;
                    }
                    else if (frame >= frameCount)
                    {
                        frame = frameCount - 1;
                        visibleObjectDirection[index] = -1;
                    }
                    visibleObjectDelay[index] = delays[(u8)frame];
                }
                break;

            case ANIMATION_CYCLE_PLUS:
                if (visibleObjectDelay[index] > 0)
                {
                    visibleObjectDelay[index]--;
                    break;
                }
                visibleObjectShown[index] = TRUE;
                frame++;
                if (frame >= frameCount)
                {
                    frame = -1;
                    visibleObjectShown[index] = FALSE;
                    visibleObjectDelay[index] = object[OBJECT_FIELD_OFF_DELAY];
                }
                else
                    visibleObjectDelay[index] = delays[(u8)frame];
                break;

            case ANIMATION_FLASH:
                if (visibleObjectDelay[index] > 0)
                    visibleObjectDelay[index]--;
                else
                {
                    visibleObjectShown[index] = !visibleObjectShown[index];
                    visibleObjectDelay[index] = delays[0];
                }
                break;

            case ANIMATION_EXIT_INDICATOR:
                visibleObjectShown[index] = exitIndicatorShown();
                break;

            default:
                continue;
        }
        visibleObjectFrame[index] = frame;
        showVisibleObject(index, object);
    }
}

/* TRUE on the frames where the 20 Hz game tick advances. */
static bool advanceLevelTick(void)
{
    levelTickTimer++;
    if (levelTickTimer < LEVEL_TICK_FRAMES)
        return FALSE;
    levelTickTimer = 0;
    levelTick++;
    return TRUE;
}

static void updateVisibleObjects(u16 screenNumber, u32 cameraX, u32 cameraY)
{
    u16 objectIndex;

    // CRITICAL: Check guards before array operations
    if (guardBefore != 0xDEADBEEF)
        showError("GUARD BEFORE CORRUPTED IN UPDATE");
    if (guardAfter != 0xCAFEBABE)
        showError("GUARD AFTER CORRUPTED IN UPDATE");

    if (screenNumber == visibleScreen)
        return;

    // CRITICAL: Bounds check before release
    if (visibleObjectCount > MAX_SCREEN_OBJECTS)
    {
        showError("VISIBLE COUNT CORRUPT BEFORE RELEASE");
        visibleObjectCount = 0;
    }

    releaseVisibleObjects();
    visibleScreen = screenNumber;
    visibleObjectCount = 0;
    
    // HARDENED: Verify array is clean after release
    {
        u8 verifyIndex;
        for (verifyIndex = 0; verifyIndex < MAX_SCREEN_OBJECTS; verifyIndex++)
        {
            if (visibleObjectSprites[verifyIndex] != NULL)
            {
                showError("SPRITE NOT CLEARED AFTER RELEASE");
                visibleObjectSprites[verifyIndex] = NULL;
            }
            visibleObjectIndices[verifyIndex] = 0;
        }
    }
    
    for (objectIndex = 0; objectIndex < levelObjectCount; objectIndex++)
    {
        const u8* object = getLevelObject(objectIndex);
        const SpriteDefinition* definition;
        Sprite* sprite;

        if (object == NULL)
            showError("LEVEL OBJECT DATA ERROR");
        if (getObjectScreen(object) != screenNumber
            || collectedObjects[objectIndex])
            continue;
        
        // HARDENED: Stop loading objects if array is full to prevent overflow
        if (visibleObjectCount >= MAX_SCREEN_OBJECTS)
        {
            showError("TOO MANY ROOM OBJECTS");
            break;
        }

        definition = getObjectSheet(object);
        if (definition == NULL)
        {
            showError("OBJECT DEFINITION ERROR");
            continue;
        }
        sprite = SPR_addSprite(definition,
            getObjectWorldX(object) - cameraX,
            getObjectWorldY(object) - cameraY,
            TILE_ATTR_FULL(object[OBJECT_FIELD_PALETTE], TRUE, FALSE, FALSE, 0));
        if (sprite == NULL)
            showError("OBJECT SPRITE ERROR");
        // CRITICAL: Check for odd address immediately after creation
        if (sprite != NULL && ((u32)sprite & 1))
        {
            showError("OBJECT SPRITE CREATED WITH ODD ADDRESS");
            sprite = NULL;
        }
        if (sprite != NULL)
        {
            const Animation* objectAnimation;

            if (definition->numAnimation == 0
                || definition->animations == NULL)
                showError("OBJECT ANIMATION ERROR");
            objectAnimation = definition->animations[0];
            if (objectAnimation == NULL
                || object[OBJECT_FIELD_FRAME] + object[OBJECT_FIELD_FRAME_COUNT]
                    > objectAnimation->numFrame)
                showError("OBJECT ANIMATION ERROR");
            SPR_setAnim(sprite, 0);
            SPR_setFrame(sprite, object[OBJECT_FIELD_FRAME]);
        }
        
        // HARDENED: Triple-check bounds before writing to arrays
        // This is the absolute final check before array access
        if (visibleObjectCount >= MAX_SCREEN_OBJECTS)
        {
            showError("OBJECT COUNT OVERFLOW AT WRITE");
            break;
        }
        
        // PROTECTION: Defensive write with explicit validation
        if (visibleObjectCount < MAX_SCREEN_OBJECTS)
        {
            visibleObjectSprites[visibleObjectCount] = sprite;
            visibleObjectIndices[visibleObjectCount] = objectIndex;
            initObjectAnimation(visibleObjectCount, object);
            visibleObjectCount++;
        }
        else
        {
            showError("ARRAY BOUNDARY VIOLATION AT WRITE");
            break;
        }
        
        // HARDENED: Verify count is still valid after increment
        if (visibleObjectCount > MAX_SCREEN_OBJECTS)
        {
            showError("OBJECT COUNT OVERFLOW AFTER INCREMENT");
            visibleObjectCount = MAX_SCREEN_OBJECTS;
            break;
        }
    }
    
    // CRITICAL: Verify that static variables were not corrupted by buffer overflow
    // Check the pointer directly - odd address means corruption
    if (shotSprite != NULL && ((u32)shotSprite & 1))
    {
        showError("SHOT SPRITE CORRUPTED BY BUFFER OVERFLOW");
        shotSprite = NULL;
        shotActive = FALSE;
    }
}

static bool playerTouchesObject(const u8* object)
{
    const s16 playerLeft = playerX + PLAYER_COLLISION_X;
    const s16 playerTop = playerY + PLAYER_COLLISION_Y;
    const s16 playerRight = playerLeft + PLAYER_COLLISION_WIDTH;
    const s16 playerBottom = playerTop + PLAYER_COLLISION_HEIGHT;
    s16 objectLeft;
    s16 objectTop;

    if (object == NULL)
        return FALSE;

    objectLeft = getObjectWorldX(object);
    objectTop = getObjectWorldY(object);

    return playerLeft < objectLeft + COLLISION_CELL_SIZE
        && playerRight > objectLeft
        && playerTop < objectTop + COLLISION_CELL_SIZE
        && playerBottom > objectTop;
}

static bool playerNearTeleport(const u8* object)
{
    const s16 playerLeft = playerX + PLAYER_COLLISION_X;
    const s16 playerTop = playerY + PLAYER_COLLISION_Y;
    const s16 playerRight = playerLeft + PLAYER_COLLISION_WIDTH;
    const s16 playerBottom = playerTop + PLAYER_COLLISION_HEIGHT;
    s16 objectLeft;
    s16 objectTop;

    if (object == NULL)
        return FALSE;

    objectLeft = getObjectWorldX(object) - 16;
    objectTop = getObjectWorldY(object) - 16;

    return playerLeft < objectLeft + COLLISION_CELL_SIZE + 32
        && playerRight > objectLeft
        && playerTop < objectTop + COLLISION_CELL_SIZE + 32
        && playerBottom > objectTop;
}

static void removeVisibleObject(u16 objectIndex)
{
    u8 index;

    // CRITICAL: Check visibleObjectCount is valid
    if (visibleObjectCount > MAX_SCREEN_OBJECTS)
    {
        showError("VISIBLE COUNT CORRUPT IN REMOVE");
        visibleObjectCount = MAX_SCREEN_OBJECTS;
    }

    for (index = 0; index < visibleObjectCount; index++)
    {
        // PROTECTION: Double bounds check before array access
        if (index >= MAX_SCREEN_OBJECTS)
        {
            showError("INDEX OUT OF BOUNDS IN REMOVE");
            break;
        }
        
        if (visibleObjectIndices[index] == objectIndex)
        {
            // HARDENED: Release sprite safely - check for corrupted pointer
            if (visibleObjectSprites[index] != NULL)
            {
                // CRITICAL: Check for odd address before release
                if ((u32)visibleObjectSprites[index] & 1)
                {
                    showError("OBJECT SPRITE ODD ADDRESS IN REMOVE");
                    visibleObjectSprites[index] = NULL;
                }
                else
                {
                    SPR_releaseSprite(visibleObjectSprites[index]);
                    visibleObjectSprites[index] = NULL;
                }
            }
            visibleObjectIndices[index] = 0;
            break;
        }
    }
}

static u16 getPlayerScreen(void)
{
    u32 centerX = playerX + PLAYER_WIDTH / 2;
    u32 centerY = playerY + PLAYER_HEIGHT / 2;
    u32 screenColumn = centerX / LEVEL_SCREEN_WIDTH;
    u32 screenRow = centerY / LEVEL_SCREEN_HEIGHT;

    if (screenColumn > 15)
        screenColumn = 15;
    if (screenRow > 15)
        screenRow = 15;
    return screenRow * 16 + screenColumn;
}

static const u8 hudHeatMapping[HUD_MAX_VALUE + 1][HUD_LED_COUNT] = {
    {2, 3, 3, 3, 3, 3},
    {0, 3, 3, 3, 3, 3},
    {0, 0, 3, 3, 3, 3},
    {0, 0, 1, 3, 3, 3},
    {0, 0, 1, 2, 3, 3},
    {0, 0, 1, 2, 2, 3}
};

static const u8 hudWeaponMapping[HUD_MAX_VALUE + 1][HUD_LED_COUNT] = {
    {2, 3, 3, 3, 3, 3},
    {2, 1, 3, 3, 3, 3},
    {2, 1, 0, 3, 3, 3},
    {2, 1, 0, 0, 3, 3},
    {2, 1, 0, 0, 0, 3},
    {2, 1, 0, 0, 0, 0}
};

static void drawHudBar(Sprite** leds,
                       const u8 mapping[HUD_MAX_VALUE + 1][HUD_LED_COUNT],
                       u8 value, s16 x)
{
    u8 led;

    if (value > HUD_MAX_VALUE)
        value = HUD_MAX_VALUE;

    for (led = 0; led < HUD_LED_COUNT; led++)
    {
        if (leds[led] == NULL)
            showError("HUD SPRITE ERROR");
        else
        {
            SPR_setFrame(leds[led], mapping[value][led]);
            SPR_setPosition(leds[led], x + led * 8, HUD_Y);
        }
    }
}

static void updateHud(void)
{
    u8 disk;
    bool showDisks = collectedDiskCount < HUD_DISK_COUNT
        || (hudFrameCounter & 0x04);

    drawHudBar(hudLeftLeds, hudHeatMapping, weaponHeat, HUD_X_LEFT);
    drawHudBar(hudRightLeds, hudWeaponMapping, weaponLevel, HUD_X_RIGHT);
    for (disk = 0; disk < HUD_DISK_COUNT; disk++)
    {
        if (hudDisks[disk] == NULL)
            showError("HUD SPRITE ERROR");
        else
        {
            SPR_setPosition(hudDisks[disk], HUD_X_DISKS + disk * 11, HUD_Y);
            SPR_setVisibility(
                hudDisks[disk],
                disk < collectedDiskCount && showDisks ? VISIBLE : HIDDEN);
        }
    }
    hudFrameCounter++;
}

static void updateWeaponHeat(void)
{
    if (weaponLevel > 0 && weaponHeat == 0)
        weaponHeat = 1;

    if (weaponHeat > 1)
    {
        if (weaponHeatCooldown > 0)
            weaponHeatCooldown--;
        else
        {
            weaponHeat--;
            weaponHeatCooldown = 4;
        }
    }
}

static void createHudSprites(void)
{
    const u16 attributes =
        TILE_ATTR_FULL(PAL3, TRUE, FALSE, FALSE, 0);
    u8 led;
    u8 disk;

    for (led = 0; led < HUD_LED_COUNT; led++)
    {
        hudLeftLeds[led] = SPR_addSprite(
            &HudLedSprites, HUD_X_LEFT + led * 8, HUD_Y, attributes);
        hudRightLeds[led] = SPR_addSprite(
            &HudLedSprites, HUD_X_RIGHT + led * 8, HUD_Y, attributes);
        if (hudLeftLeds[led] == NULL || hudRightLeds[led] == NULL)
            showError("HUD SPRITE MEMORY ERROR");
    }
    for (disk = 0; disk < HUD_DISK_COUNT; disk++)
    {
        hudDisks[disk] = SPR_addSprite(
            &HudDiskSprite, HUD_X_DISKS + disk * 11, HUD_Y, attributes);
        if (hudDisks[disk] == NULL)
            showError("HUD SPRITE ERROR");
        else
            SPR_setVisibility(hudDisks[disk], HIDDEN);
    }
}

static void interactWithLevel(u16 screenNumber, bool downHeld)
{
    u16 objectIndex;
    bool hudUpdated = FALSE;

    for (objectIndex = 0; objectIndex < levelObjectCount; objectIndex++)
    {
        const u8* object = getLevelObject(objectIndex);
        u8 objectType;

        if (object == NULL)
            showError("LEVEL OBJECT DATA ERROR");
        
        // PROTECTION: Bounds check before accessing collectedObjects
        if (objectIndex >= MAX_LEVEL_OBJECTS)
        {
            showError("OBJECT INDEX OUT OF BOUNDS");
            break;
        }
        
        objectType = getObjectType(object);

        if (getObjectScreen(object) != screenNumber
            || collectedObjects[objectIndex]
            || (objectType != OBJECT_TYPE_DISK
                && objectType != OBJECT_TYPE_BATTERY)
            || !playerTouchesObject(object))
            continue;

        // PROTECTION: Double-check bounds before writing
        if (objectIndex >= MAX_LEVEL_OBJECTS)
        {
            showError("OBJECT INDEX OUT OF BOUNDS AT WRITE");
            break;
        }
        
        collectedObjects[objectIndex] = TRUE;
        removeVisibleObject(objectIndex);
        if (objectType == OBJECT_TYPE_DISK && collectedDiskCount < 3)
        {
            collectedDiskCount++;
            hudUpdated = TRUE;
        }
        else if (objectType == OBJECT_TYPE_BATTERY
                 && weaponLevel < MAX_WEAPON_LEVEL)
        {
            weaponLevel++;
            hudUpdated = TRUE;
        }
    }

    if (hudUpdated)
        updateHud();

    if (!downHeld)
        return;

    for (objectIndex = 0; objectIndex < levelObjectCount; objectIndex++)
    {
        const u8* object = getLevelObject(objectIndex);

        if (object == NULL)
            showError("LEVEL OBJECT DATA ERROR");
        if (getObjectScreen(object) != screenNumber
            || collectedObjects[objectIndex])
            continue;

        if (getObjectType(object) == OBJECT_TYPE_TELEPORT
            && object[5] != 0xFF
            && playerOnGround
            && playerNearTeleport(object))
        {
            beginTeleport(object);
            return;
        }

        if (getObjectType(object) == OBJECT_TYPE_EXIT)
        {
            if (!playerOnGround || !playerTouchesObject(object))
                continue;
            if (collectedDiskCount == 3)
            {
                levelComplete = TRUE;
            }
            return;
        }
    }
}

int main(bool hardReset)
{
    const u16 spriteAttributes =
        TILE_ATTR_FULL(PAL1, TRUE, FALSE, FALSE, 0);
    const SpriteDefinition* playerDefinition = &JacekSprite;
    const SpriteDefinition* shotDefinition = &WeaponShots;
    Map* levelMap;
    u32 cameraX = 0;
    u32 cameraY = 0;
    u32 previousCameraX;
    u32 previousCameraY;
    u16 previousJoy = 0;
    u16 initialScreen;

    (void)hardReset;

    busErrorCB = busErrorHandler;
    addressErrorCB = addressErrorHandler;

    VDP_setScreenWidth320();
    VDP_setScreenHeight224();
    SPR_initEx(SPRITE_VRAM_TILE_COUNT);
    showLoadingScreen();
    showTitleScreen();
    DMA_waitCompletion();
    VDP_setPlaneSize(64, 32, TRUE);
    VDP_setScrollingMode(HSCROLL_PLANE, VSCROLL_PLANE);
    VDP_setHorizontalScroll(BG_A, 0);
    VDP_setHorizontalScroll(BG_B, 0);
    VDP_setVerticalScroll(BG_A, 0);
    VDP_setVerticalScroll(BG_B, 0);
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
    PAL_setPalette(PAL0, Level1Palette0.data, CPU);
    PAL_setPalette(PAL1, JacekPalette.data, CPU);
    PAL_setPalette(PAL2, Level1Palette2.data, CPU);
    PAL_setPalette(PAL3, Level1ObjectsPalette.data, CPU);
    {
        const u16 planeAAddress = VDP_getBGAAddress();
        const u16 planeBAddress = VDP_getBGBAddress();
        const u16 firstPlaneAddress = (planeAAddress < planeBAddress)
            ? planeAAddress : planeBAddress;
        const u32 tilesEndAddress =
            ((u32) LEVEL1_TILE_INDEX + Level1Tiles.numTile + 1) * 32;

        if (tilesEndAddress > firstPlaneAddress)
            showError("LEVEL TILE VRAM OVERFLOW");
    }
    VDP_loadTileSet(&Level1Tiles, LEVEL1_TILE_INDEX, DMA);
    {
        static const u32 hudTile[8] = {
            0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
            0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF
        };
        VDP_loadTileData(hudTile, HUD_TILE_INDEX, 1, CPU);
    }

    initialScreen = getPlayerScreen();
    cameraX = (initialScreen % 16) * LEVEL_SCREEN_WIDTH;
    cameraY = (initialScreen / 16) * LEVEL_SCREEN_HEIGHT;
    levelMap = MAP_create(
        &Level1Map,
        BG_B,
        TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, LEVEL1_TILE_INDEX));
    if (levelMap == NULL)
        showError("LEVEL MAP ERROR");
    MAP_scrollToEx(levelMap, cameraX, cameraY, TRUE);
    previousCameraX = cameraX;
    previousCameraY = cameraY;
    if (!loadCollisionData())
        showError("COLLISION DATA ERROR");
    if (!loadLevelObjects())
        showError("LEVEL OBJECT DATA ERROR");
    if (playerDefinition == NULL || shotDefinition == NULL)
        showError("SPRITE DEFINITION ERROR");
    if (playerDefinition != NULL)
        playerSprite = SPR_addSprite(
            playerDefinition, playerX, playerY, spriteAttributes);
    /* The shot sheet shares the level objects palette (PAL3), not the hero's. */
    if (shotDefinition != NULL)
        shotSprite = SPR_addSprite(
            shotDefinition,
            0,
            0,
            TILE_ATTR_FULL(PAL3, TRUE, FALSE, FALSE, 0));
    if ((u32)shotSprite & 1)
        showError("BAD SPRITE FROM ADD");
    if (playerSprite == NULL || shotSprite == NULL)
        showError("SPRITE MEMORY ERROR");
    if (shotSprite != NULL)
        SPR_setVisibility(shotSprite, HIDDEN);
    {
        u8 impactIndex;
        for (impactIndex = 0; impactIndex < MAX_IMPACTS; impactIndex++)
        {
            Impact* impact = &impacts[impactIndex];
            impact->sprite = SPR_addSprite(
                &WeaponExplosion,
                0,
                0,
                TILE_ATTR_FULL(PAL3, TRUE, FALSE, FALSE, 0));
            if (impact->sprite == NULL)
                showError("IMPACT SPRITE ERROR");
            else
                SPR_setVisibility(impact->sprite, HIDDEN);
            impact->x = 0;
            impact->y = 0;
            impact->timer = 0;
        }
    }
    
    // CRITICAL: Initialize visibleObjectSprites array to prevent ADDRESS ERROR on first release
    {
        u8 initIndex;
        for (initIndex = 0; initIndex < MAX_SCREEN_OBJECTS; initIndex++)
        {
            visibleObjectSprites[initIndex] = NULL;
            visibleObjectIndices[initIndex] = 0;
        }
    }
    visibleObjectCount = 0;
    visibleScreen = 0xFFFF;
    
    // CRITICAL: Check visible object count is valid
    if (visibleObjectCount > MAX_SCREEN_OBJECTS)
    showError("VISIBLE OBJECT COUNT OVERFLOW AT INIT");
    
    initialScreen = getPlayerScreen();
    updateVisibleObjects(initialScreen, cameraX, cameraY);
    
    // CRITICAL: Check visible object count after first update
    if (visibleObjectCount > MAX_SCREEN_OBJECTS)
    showError("VISIBLE OBJECT COUNT OVERFLOW AFTER INIT");
    
    createHudSprites();
    updateHud();

    // Start with teleport animation effect on level initialization
    {
        // Hardcoded spawn position: red checkpoint on platform at left side of room 0
        // Grid coordinates (4, 6) -> World coordinates (80, 160)
        const s16 spawnWorldX = 80;
        const s16 spawnWorldY = 160;
        
        teleportTargetX = spawnWorldX;
        teleportTargetY = (spawnWorldY > PLAYER_HEIGHT)
            ? spawnWorldY - PLAYER_HEIGHT : 0;
        playerX = teleportTargetX;
        playerY = teleportTargetY;
        
        playerState = STATE_TELEPORT;
        teleportTimer = 0;
        playerVelocityY = 0;
        playerOnGround = FALSE;
        animation = -1;
        animationFrame = 0;
        if (playerSprite != NULL)
        {
            SPR_setAnim(playerSprite, ANIM_LEFT_STAND);
            SPR_setFrame(playerSprite, TELEPORT_FRAME_OFFSET);
            SPR_setVisibility(playerSprite, VISIBLE);
        }
    }

    while (1)
    {
        const u16 joy = JOY_readJoypad(JOY_1);
        const u16 jumpButtons = BUTTON_A | BUTTON_C;
        const bool jumpPressed =
            (joy & jumpButtons) && !(previousJoy & jumpButtons);
        const bool downHeld = (joy & BUTTON_DOWN) != 0;
        const s16 horizontalInput =
            levelComplete ? 0
            : ((joy & BUTTON_LEFT) ? -2 : ((joy & BUTTON_RIGHT) ? 2 : 0));
        const bool moving = horizontalInput != 0;
        s16 playerScreenX;
        s16 playerScreenY;

        previousJoy = joy;
        if (!levelComplete && playerState != STATE_TELEPORT)
        {
            updatePlayer(horizontalInput, jumpPressed);
            interactWithLevel(getPlayerScreen(), downHeld);
            if ((joy & BUTTON_B) && !shotActive && shotCooldown == 0 && weaponLevel > 0)
            {
                // CRITICAL: Triple-layer guard against shotSprite corruption
                // 1. Check guard variables for array overflow
                if (guardBefore != 0xDEADBEEF)
                    showError("GUARD BEFORE CORRUPTED");
                if (guardAfter != 0xCAFEBABE)
                    showError("GUARD AFTER CORRUPTED");
                
                // 2. Check for corrupted shotSprite pointer (odd address = garbage)
                if (shotSprite != NULL && ((u32)shotSprite & 1))
                {
                    showError("SHOT SPRITE ODD ADDRESS");
                    shotSprite = NULL;
                }
                
                // 3. Only fire if shotSprite is properly initialized or NULL
                if (!shotActive)
                    startShot(cameraX, cameraY);
            }
        }
        if (playerState == STATE_TELEPORT)
            updateTeleport();
        if (shootingTimer > 0)
            shootingTimer--;
        updatePlayerAnimation(moving);

        initialScreen = getPlayerScreen();
        cameraX = (initialScreen % 16) * LEVEL_SCREEN_WIDTH;
        cameraY = (initialScreen / 16) * LEVEL_SCREEN_HEIGHT;
        updateShot(cameraX, cameraY);
        updateVisibleObjects(initialScreen, cameraX, cameraY);
        
        // CRITICAL: Check visible object count is valid
        if (visibleObjectCount > MAX_SCREEN_OBJECTS)
            showError("VISIBLE OBJECT COUNT OVERFLOW IN LOOP");

        {
            const bool tick = advanceLevelTick();

            if (tick)
                tickObjectAnimations();
            updateImpacts(cameraX, cameraY);
        }

        if (cameraX != previousCameraX || cameraY != previousCameraY)
        {
            MAP_scrollTo(levelMap, cameraX, cameraY);
            previousCameraX = cameraX;
            previousCameraY = cameraY;
        }
        playerScreenX = playerX - (s16)cameraX;
        playerScreenY = playerY - (s16)cameraY;
        if (playerSprite != NULL)
            SPR_setPosition(playerSprite, playerScreenX, playerScreenY);
        
        /* Restore palette and ensure VDP is enabled */
        if (!VDP_getEnable())
            VDP_setEnable(TRUE);
        PAL_setPalette(PAL0, Level1Palette0.data, CPU);
        PAL_setPalette(PAL1, JacekPalette.data, CPU);
        PAL_setPalette(PAL2, Level1Palette2.data, CPU);
        PAL_setPalette(PAL3, Level1ObjectsPalette.data, CPU);
        
        updateWeaponHeat();
        updateHud();
        SPR_update();
        
        // HARDENED: Verify shot sprite is still valid after SPR_update
        if (shotActive && shotSprite == NULL)
        {
            showError("SHOT SPRITE LOST AFTER UPDATE");
            shotActive = FALSE;
        }
        
        // HARDENED: Check if shotSprite became NULL during update
        if (shotSprite == NULL && shotActive)
        {
            showError("SHOT SPRITE LOST IN MAIN LOOP");
            shotActive = FALSE;
        }
        
        // HARDENED: Double-check visible object count after all updates
        if (visibleObjectCount > MAX_SCREEN_OBJECTS)
            showError("VISIBLE OBJ COUNT OVERFLOW AFTER SPR_UPDATE");
        
        SYS_doVBlankProcess();
    }

    return 0;
}
