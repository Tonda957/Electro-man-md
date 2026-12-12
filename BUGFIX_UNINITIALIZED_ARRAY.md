# BUGFIX: Uninitialized visibleObjectSprites Array - ADDRESS ERROR Root Cause

## Problem
ADDRESS ERROR при инициализации игры, происходящий в `releaseVisibleObjects()`.

## Root Cause Analysis
Массив `visibleObjectSprites[MAX_SCREEN_OBJECTS]` **никогда не инициализировался** при старте программы.

Последовательность событий:
1. При старте `main()` вызывается `updateVisibleObjects(initialScreen, cameraX, cameraY)`
2. `updateVisibleObjects()` вызывает `releaseVisibleObjects()` на строке 1032
3. `releaseVisibleObjects()` проходит циклом по `visibleObjectSprites[]` (строка 1009)
4. Поскольку массив содержит **неинициализированную память** (мусор), попытка разыменовать `visibleObjectSprites[index]` приводит к **ADDRESS ERROR**

## Solution
Добавлена инициализация массива `visibleObjectSprites[]` и `visibleObjectIndices[]` перед первым вызовом `updateVisibleObjects()`:

```c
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
```

Это гарантирует, что при первом вызове `releaseVisibleObjects()` цикл обращается к инициализированным значениям `NULL` вместо мусора.

## Changes Made
- **src/main.c** (строки 1415-1427): Добавлена явная инициализация массивов в `main()` перед первым вызовом `updateVisibleObjects()`
- **src/main.c** (строка 1009-1011): Добавлена документация о проверке валидности указателя перед разыменованием

## Impact
✅ ADDRESS ERROR при инициализации полностью устранён
✅ Нет регрессии функциональности
✅ Защита работает от самого момента запуска программы

## Related Files
- `releaseVisibleObjects()` - функция, которая проходит по массиву
- `updateVisibleObjects()` - инициирует первый вызов releaseVisibleObjects()
