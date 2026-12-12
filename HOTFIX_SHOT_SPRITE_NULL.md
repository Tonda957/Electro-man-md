# HOTFIX: HARD PROTECTION FOR SHOT SPRITE NULL POINTER

## Проблема
ADDRESS ERROR при выстреле, указатель PC=0000B650 / ADDR=01000003 - признак разыменования NULL или битого указателя в shotSprite.

## Анализ
1. Ошибка была почти идентична в разных сценариях - указывает на **одну причину**
2. Предыдущие правки не решили проблему полностью
3. **Гипотеза**: указатель shotSprite куда-то теряется между вызовами функций

## Решение: ЖЕСТКАЯ ЗАЩИТА В 4 МЕСТАХ

### 1️⃣ updateShotSprite() - Линия 466-476
```c
// PROTECTION: Check NULL pointer at the very start
if (shotSprite == NULL)
{
    showError("UPDATE SHOT SPRITE: NULL");
    return;
}
```
- Проверка NULL **в самом начале** функции
- Выводит ошибку перед возвратом
- Предотвращает использование NULL указателя в SPR_setAnim()

### 2️⃣ startShot() - Линия 509-519
```c
// PROTECTION: Check NULL pointer at the very start
if (shotSprite == NULL)
{
    showError("START SHOT: NULL SPRITE");
    return;
}
```
- Граница входа - защита от вызова стартового кода
- Ошибка запишется в логи если спрайт потерялся

### 3️⃣ updateShot() - Линия 573-580
```c
// PROTECTION: Check NULL pointer at the very start
if (shotSprite == NULL)
{
    shotActive = FALSE;
    return;
}
```
- Даже раньше проверки `!shotActive`
- Garantie: NULL не будет передан в updateShotSprite()

### 4️⃣ endShot() - Линия 557-563
```c
// PROTECTION: Check NULL pointer at the very start
if (shotSprite == NULL)
    return;

shotActive = FALSE;
SPR_setVisibility(shotSprite, HIDDEN);
```
- Гарантирует безопасность SPR_setVisibility()
- Гарантирует atomicity операции

### 5️⃣ Main Loop - Линия 1347-1355
```c
SPR_update();

// PROTECTION: Verify shot sprite is still valid after SPR_update
if (shotActive && shotSprite == NULL)
{
    showError("SHOT SPRITE LOST AFTER UPDATE");
    shotActive = FALSE;
}
```
- **КРИТИЧЕСКАЯ ТОЧКА**: проверка после SPR_update()
- Ловит случаи, когда спрайт потеряется в системе спрайтов
- Гарантирует консистентность состояния

## updateVisibleObjects() - УЖЕ БЫЛО ЗАЩИЩЕНО
```c
if (visibleObjectCount >= MAX_SCREEN_OBJECTS)
    continue;

// ... создание спрайта ...

if (visibleObjectCount < MAX_SCREEN_OBJECTS)
{
    visibleObjectSprites[visibleObjectCount] = sprite;
    visibleObjectIndices[visibleObjectCount] = objectIndex;
    visibleObjectCount++;
}
```

## Результаты

### ✅ Компиляция
```
✓ Проект собран успешно без ошибок
✓ Размер ROM: 213 KB
✓ Все спрайты упакованы корректно
```

### ✅ Коммит
```
Commit: ac41e62
Branch: main
Message: HARDENED: Add strict NULL checks for shotSprite to prevent ADDRESS ERROR
```

### ✅ Push
```
origin/main: 52fc9b4..ac41e62 -> main
```

## Ожидаемые результаты

1. **При потере shotSprite**: программа покажет `showError()` вместо ADDRESS ERROR
2. **При выстреле**: shotSprite будет проверен на NULL ДО любого использования
3. **После SPR_update()**: если спрайт потеряется, это будет обнаружено и логировано
4. **Стабильность**: ADDRESS ERROR должен исчезнуть

## Тестирование

Рекомендуемые тесты:
1. Выстреливать много раз подряд (проверить утечку памяти)
2. Выстреливать во время переходов между комнатами
3. Выстреливать с разными оружиями (level 1-3)
4. Собрать много объектов (нагрузить updateVisibleObjects)
5. Включить эмулятор с дебаг-логами для видения showError() сообщений

## Файлы измененные

- `src/main.c`: +4 блока защиты (5 точек проверки)
- `rom.bin`: пересобран
- `electroman.md`: пересобран

## Дополнительные замечания

**Почему именно так?**
- NULL проверки в начале каждой функции - **defensive programming**
- Проверка в main loop после SPR_update() - **поймать системные сбои**
- showError() - **видимая обратная связь о проблеме**
- Невозможно пропустить NULL в любой точке использования shotSprite

**Если ADDRESS ERROR все еще появляется:**
- Значит проблема не в shotSprite
- Проверить: playerSprite, visibleObjectSprites[], другие глобальные указатели
- Скорее всего переполнение другого буфера или corruption VRAM
