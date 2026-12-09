#include <genesis.h>
#include "resources.h"

int main(bool hardReset)
{
    (void) hardReset;

    VDP_setScreenWidth320();
    VDP_setScreenHeight224();
    PAL_setPalette(PAL0, Level1Palette0.data, DMA);
    PAL_setPalette(PAL2, Level1Palette2.data, DMA);
    VDP_loadTileSet(&Level1Tiles, 1, DMA);

    Map *levelMap = MAP_create(
        &Level1Map, BG_A, TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, 1));
    if (levelMap == NULL)
    {
        VDP_drawText("LEVEL MAP ERROR", 10, 13);
        while (1)
        {
            SYS_doVBlankProcess();
        }
    }

    const u32 mapWidth = (u32) Level1Map.w * 128;
    const u32 mapHeight = (u32) Level1Map.h * 128;
    const u32 maxCameraX = (mapWidth > 320) ? mapWidth - 320 : 0;
    const u32 maxCameraY = (mapHeight > 224) ? mapHeight - 224 : 0;
    u32 cameraX = 0;
    u32 cameraY = 0;

    MAP_scrollTo(levelMap, cameraX, cameraY);
    while (1)
    {
        const u16 joy = JOY_readJoypad(JOY_1);
        if ((joy & BUTTON_LEFT) && cameraX > 0)
            cameraX = (cameraX > 2) ? cameraX - 2 : 0;
        if ((joy & BUTTON_RIGHT) && cameraX < maxCameraX)
            cameraX = (cameraX + 2 < maxCameraX) ? cameraX + 2 : maxCameraX;
        if ((joy & BUTTON_UP) && cameraY > 0)
            cameraY = (cameraY > 2) ? cameraY - 2 : 0;
        if ((joy & BUTTON_DOWN) && cameraY < maxCameraY)
            cameraY = (cameraY + 2 < maxCameraY) ? cameraY + 2 : maxCameraY;

        MAP_scrollTo(levelMap, cameraX, cameraY);
        SYS_doVBlankProcess();
    }

    return 0;
}
