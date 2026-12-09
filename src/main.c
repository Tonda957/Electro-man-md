#include <genesis.h>
#include "resources.h"

#define COLLISION_CELL_SIZE 24
#define PLAYER_WIDTH 24
#define PLAYER_HEIGHT 48
#define PLAYER_COLLISION_X 8
#define PLAYER_COLLISION_Y 6
#define PLAYER_COLLISION_WIDTH 8
#define PLAYER_COLLISION_HEIGHT 42
#define SHOT_SIZE 8

enum
{
    ANIM_LEFT_STAND,
    ANIM_RIGHT_STAND,
    ANIM_LEFT_RUN,
    ANIM_RIGHT_RUN,
    ANIM_LEFT_JUMP,
    ANIM_RIGHT_JUMP,
    ANIM_LEFT_SHOOT,
    ANIM_RIGHT_SHOOT
};

static const u8* collisionShapes;
static const u8* collisionGrid;
static u16 collisionWidth;
static u16 collisionHeight;
static u16 collisionShapeCount;
static u32 worldWidth;
static u32 worldHeight;

static s16 playerX = 12;
static s16 playerY = 0;
static s16 playerVelocityY;
static bool playerOnGround;
static bool facingRight = TRUE;
static s16 animation = -1;
static u8 animationFrame;
static u8 runAnimationTimer;
static u8 shootingTimer;

static Sprite* playerSprite;
static Sprite* shotSprite;
static bool shotActive;
static s16 shotX;
static s16 shotY;
static s16 shotVelocityX;
static u8 shotCooldown;

static u16 readLittleEndian16(const u8* data)
{
    return (u16)data[0] | ((u16)data[1] << 8);
}

static bool loadCollisionData(void)
{
    const u8* data = Level1Collision;

    if (data == NULL)
        return FALSE;

    collisionWidth = readLittleEndian16(data);
    collisionHeight = readLittleEndian16(data + 2);
    collisionShapeCount = readLittleEndian16(data + 4);
    collisionShapes = data + 6;
    collisionGrid = collisionShapes + collisionShapeCount * 4;

    worldWidth = (u32)Level1Map.w * 128;
    worldHeight = (u32)Level1Map.h * 128;
    return collisionWidth == worldWidth / COLLISION_CELL_SIZE
        && collisionHeight == worldHeight / COLLISION_CELL_SIZE;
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
    s16 cellX;
    s16 cellY;

    if (left < 0 || top < 0
        || (u32)right > worldWidth || (u32)bottom > worldHeight)
        return TRUE;

    for (cellY = top / COLLISION_CELL_SIZE;
         cellY <= (bottom - 1) / COLLISION_CELL_SIZE;
         cellY++)
    {
        for (cellX = left / COLLISION_CELL_SIZE;
             cellX <= (right - 1) / COLLISION_CELL_SIZE;
             cellX++)
        {
            const u32 cellOffset =
                ((u32)cellY * collisionWidth + cellX) * 2;
            u8 slot;

            for (slot = 0; slot < 2; slot++)
            {
                const u8 shapeId = collisionGrid[cellOffset + slot];
                const u8* shape;
                s16 solidLeft;
                s16 solidTop;
                s16 solidRight;
                s16 solidBottom;

                if (shapeId == 0)
                    continue;

                if (shapeId > collisionShapeCount)
                    return TRUE;

                shape = collisionShapes + ((shapeId - 1) * 4);
                solidLeft = cellX * COLLISION_CELL_SIZE + shape[0];
                solidRight = cellX * COLLISION_CELL_SIZE + shape[1];
                solidTop = cellY * COLLISION_CELL_SIZE + shape[2];
                solidBottom = cellY * COLLISION_CELL_SIZE + shape[3];

                if (left < solidRight && right > solidLeft
                    && top < solidBottom && bottom > solidTop)
                    return TRUE;
            }
        }
    }

    return FALSE;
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
        playerVelocityY = -9;
        playerOnGround = FALSE;
    }
    else if (playerOnGround
             && !rectangleHitsSolid(
                    playerX,
                    playerY + 1,
                    PLAYER_COLLISION_X,
                    PLAYER_COLLISION_Y,
                    PLAYER_COLLISION_WIDTH,
                    PLAYER_COLLISION_HEIGHT))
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

static void startShot(void)
{
    shotActive = TRUE;
    shotVelocityX = facingRight ? 6 : -6;
    shotX = facingRight ? playerX + PLAYER_WIDTH : playerX - SHOT_SIZE;
    shotY = playerY + 20;
    shotCooldown = 8;
    shootingTimer = 8;
}

static void updateShot(void)
{
    if (shotCooldown > 0)
        shotCooldown--;

    if (!shotActive)
        return;

    shotX += shotVelocityX;
    if (shotX < 0 || (u32)(shotX + SHOT_SIZE) > worldWidth
        || rectangleHitsSolid(shotX, shotY, 0, 0, SHOT_SIZE, SHOT_SIZE))
    {
        shotActive = FALSE;
        SPR_setPosition(shotSprite, -32, -32);
        return;
    }
}

static void updatePlayerAnimation(bool moving)
{
    s16 nextAnimation;

    if (!playerOnGround)
        nextAnimation = facingRight ? ANIM_RIGHT_JUMP : ANIM_LEFT_JUMP;
    else if (shootingTimer > 0)
        nextAnimation = facingRight ? ANIM_RIGHT_SHOOT : ANIM_LEFT_SHOOT;
    else if (moving)
        nextAnimation = facingRight ? ANIM_RIGHT_RUN : ANIM_LEFT_RUN;
    else
        nextAnimation = facingRight ? ANIM_RIGHT_STAND : ANIM_LEFT_STAND;

    if (nextAnimation != animation)
    {
        animation = nextAnimation;
        animationFrame = 0;
        runAnimationTimer = 0;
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

    SPR_setFrame(playerSprite, animationFrame);
}

static void showError(const char* message)
{
    VDP_drawText(message, 6, 13);
    while (1)
        SYS_doVBlankProcess();
}

int main(bool hardReset)
{
    const u16 spriteAttributes =
        TILE_ATTR_FULL(PAL1, TRUE, FALSE, FALSE, 0);
    Map* levelMap;
    u32 maxCameraX;
    u32 maxCameraY;
    u32 cameraX = 0;
    u32 cameraY = 0;
    u16 previousJoy = 0;

    (void)hardReset;

    VDP_setScreenWidth320();
    VDP_setScreenHeight224();
    PAL_setPalette(PAL0, Level1Palette0.data, DMA);
    PAL_setPalette(PAL1, JacekPalette.data, DMA);
    PAL_setPalette(PAL2, Level1Palette2.data, DMA);
    VDP_loadTileSet(&Level1Tiles, 1, DMA);

    levelMap = MAP_create(
        &Level1Map, BG_A, TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, 1));
    if (levelMap == NULL)
        showError("LEVEL MAP ERROR");
    if (!loadCollisionData())
        showError("COLLISION DATA ERROR");

    maxCameraX = (worldWidth > 320) ? worldWidth - 320 : 0;
    maxCameraY = (worldHeight > 224) ? worldHeight - 224 : 0;

    SPR_init();
    playerSprite = SPR_addSprite(
        &JacekSprite, playerX, playerY, spriteAttributes);
    shotSprite = SPR_addSprite(
        &JacekShot, -32, -32, spriteAttributes);
    if (playerSprite == NULL || shotSprite == NULL)
        showError("SPRITE MEMORY ERROR");

    while (1)
    {
        const u16 joy = JOY_readJoypad(JOY_1);
        const u16 jumpButtons = BUTTON_A | BUTTON_C;
        const bool jumpPressed =
            (joy & jumpButtons) && !(previousJoy & jumpButtons);
        const s16 horizontalInput =
            (joy & BUTTON_LEFT) ? -2 : ((joy & BUTTON_RIGHT) ? 2 : 0);
        const bool moving = horizontalInput != 0;
        s16 playerScreenX;
        s16 playerScreenY;

        previousJoy = joy;
        updatePlayer(horizontalInput, jumpPressed);
        if ((joy & BUTTON_B) && !shotActive && shotCooldown == 0)
            startShot();
        updateShot();
        if (shootingTimer > 0)
            shootingTimer--;
        updatePlayerAnimation(moving);

        cameraX = (playerX + PLAYER_WIDTH / 2 > 160)
            ? playerX + PLAYER_WIDTH / 2 - 160 : 0;
        cameraY = (playerY + PLAYER_HEIGHT / 2 > 112)
            ? playerY + PLAYER_HEIGHT / 2 - 112 : 0;
        if (cameraX > maxCameraX)
            cameraX = maxCameraX;
        if (cameraY > maxCameraY)
            cameraY = maxCameraY;

        MAP_scrollTo(levelMap, cameraX, cameraY);
        playerScreenX = playerX - cameraX;
        playerScreenY = playerY - cameraY;
        SPR_setPosition(playerSprite, playerScreenX, playerScreenY);
        if (shotActive)
            SPR_setPosition(shotSprite, shotX - cameraX, shotY - cameraY);

        SPR_update();
        SYS_doVBlankProcess();
    }

    return 0;
}
