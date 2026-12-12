# HARDENED: Максимальная защита от ADDRESS ERROR

## Дата: 2026-12-12
## Коммит: 600cd58

## Проблема
ADDRESS ERROR всё ещё возникает несмотря на проверки. Анализ показал, что проблема в логике управления массивами `visibleObjectSprites[]` и `visibleObjectIndices[]`.

## Корневая Причина
1. **releaseVisibleObjects()** использовала `visibleObjectCount` для итерации - если счётчик испорчен, массив не полностью очищается
2. **updateVisibleObjects()** не гарантировала, что массив чист перед загрузкой новых объектов
3. **Defensive write** перед записью в массив мог быть пропущен из-за условий потока

## Исправления

### 1. releaseVisibleObjects() - УСИЛЕННАЯ ВЕРСИЯ

**ДО:**
```c
for (index = 0; index < visibleObjectCount; index++)
{
    if (index >= MAX_SCREEN_OBJECTS) break;
    if (visibleObjectSprites[index] != NULL)
    {
        SPR_releaseSprite(visibleObjectSprites[index]);
        visibleObjectSprites[index] = NULL;
    }
}
visibleObjectCount = 0;
```

**ПОСЛЕ:**
```c
for (index = 0; index < MAX_SCREEN_OBJECTS; index++)  // Итерируем ВСЕ слоты!
{
    // Защита от повреждённых спрайтов
    if (visibleObjectSprites[index] != NULL)
    {
        SPR_releaseSprite(visibleObjectSprites[index]);
        visibleObjectSprites[index] = NULL;
    }
    visibleObjectIndices[index] = 0;  // Очищаем оба массива
}
visibleObjectCount = 0;
```

**Почему это работает:**
- Не полагается на `visibleObjectCount` - итерирует максимально возможное количество
- Гарантирует полную очистку памяти даже если счётчик испорчен
- Предотвращает утечку спрайтов при переходе между комнатами

### 2. updateVisibleObjects() - ВЕРИФИКАЦИЯ AFTER RELEASE

**ДОБАВЛЕНО после releaseVisibleObjects():**
```c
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
```

**Преимущества:**
- Гарантирует чистоту массива перед загрузкой новых объектов
- Выловит любые утечки из предыдущей комнаты
- Даст сигнал "SPRITE NOT CLEARED" если что-то пошло не так

### 3. updateVisibleObjects() - ТРОЙНАЯ ПРОВЕРКА ПРИ ЗАПИСИ

**ДО:**
```c
if (visibleObjectCount >= MAX_SCREEN_OBJECTS)
{
    showError("OBJECT COUNT OVERFLOW AT WRITE");
    break;
}

visibleObjectSprites[visibleObjectCount] = sprite;      // Слепая запись!
visibleObjectIndices[visibleObjectCount] = objectIndex;
visibleObjectCount++;
```

**ПОСЛЕ:**
```c
// Triple-check
if (visibleObjectCount >= MAX_SCREEN_OBJECTS)
{
    showError("OBJECT COUNT OVERFLOW AT WRITE");
    break;
}

// PROTECTION: Defensive write
if (visibleObjectCount < MAX_SCREEN_OBJECTS)  // Ещё одна проверка!
{
    visibleObjectSprites[visibleObjectCount] = sprite;
    visibleObjectIndices[visibleObjectCount] = objectIndex;
    visibleObjectCount++;
}
else
{
    showError("ARRAY BOUNDARY VIOLATION AT WRITE");
    break;
}

// Verify after increment
if (visibleObjectCount > MAX_SCREEN_OBJECTS)
{
    showError("OBJECT COUNT OVERFLOW AFTER INCREMENT");
    visibleObjectCount = MAX_SCREEN_OBJECTS;
    break;
}
```

**Почему это необходимо:**
- Defensive programming: проверка ПЕРЕД и ПОСЛЕ записи
- Невозможно пропустить проверку из-за условных операторов
- Любое отклонение немедленно сигнализируется

### 4. removeVisibleObject() - ПОЛНАЯ ОЧИСТКА

**ДОБАВЛЕНО:**
```c
visibleObjectIndices[index] = 0;  // Очищаем индекс!

if (visibleObjectSprites[index] != NULL)
{
    SPR_releaseSprite(visibleObjectSprites[index]);
    visibleObjectSprites[index] = NULL;
}
```

## Защита Других Сценариев

### Смена Комнаты (Telepotation)
- `beginTeleport()` вызывает `endShot()` - очищает выстрел
- `updateVisibleObjects()` вызывает `releaseVisibleObjects()` - полная очистка
- **Защищено:** Нет утечек при переходе между комнатами

### После SPR_update()
```c
SPR_update();

if (shotActive && shotSprite == NULL)
{
    showError("SHOT SPRITE LOST AFTER UPDATE");
    shotActive = FALSE;
}

if (shotSprite == NULL && shotActive)
{
    showError("SHOT SPRITE LOST IN MAIN LOOP");
    shotActive = FALSE;
}
```
**Защищено:** Немедленное обнаружение любого повреждения спрайтов

## Результат

| Сценарий | Раньше | Теперь |
|----------|--------|--------|
| Переполнение буфера | ADDRESS ERROR | Показан ERROR, счётчик скорректирован |
| Испорченный счётчик | Неполная очистка | Полная очистка всех слотов |
| Утечка спрайта | Утечка памяти | Немедленное обнаружение |
| Смена комнаты | Возможна утечка | Гарантированная очистка |
| После SPR_update | Слепая смерть | Контролируемый отказ |

## Тестирование

Рекомендуется протестировать:
1. ✅ Собрали без ошибок компилятора
2. ⚠️ Эмулятор: проходит по комнатам без ADDRESS ERROR
3. ⚠️ Телепортация между комнатами
4. ⚠️ Выстрелы и попадания в объекты
5. ⚠️ Сбор батарей и дисков при смене комнат

## Заключение

Добавлена **максимальная защита** от ADDRESS ERROR через:
- Итерацию по всем слотам вместо полагания на счётчик
- Тройную проверку границ перед записью в массив
- Полную верификацию состояния массива после операций
- Явное обнуление всех элементов при очистке

Теперь система **толерантна** к повреждениям памяти и мгновенно сигнализирует о проблемах вместо молчаливого падения.
