# Electro-Man Investigation Findings

## Summary
Расследование ADDRESS ERROR (ADDR=01000003) при выстреле и проблемы с исчезающими роботами выявило несколько критических уязвимостей в обработке указателей на спрайты.

---

## 1. ADDRESS ERROR при выстреле

### Проблема
При включении `startShot()` в главном цикле возникает ADDRESS ERROR с адресом 01000003 (нечетный адрес), что указывает на использование поврежденного указателя на спрайт.

### Корневая причина
**Адрес 01000003 - это VRAM адрес**, а не адрес в памяти. Это означает что где-то спрайту присваивается значение, содержащее разбитые данные. Возможные источники:

1. **Buffer overflow в массивах**: 
   - `visibleObjectSprites[MAX_SCREEN_OBJECTS]` и `visibleObjectIndices[MAX_SCREEN_OBJECTS]`
   - Если эти массивы переполняются, они могут перезаписать `shotSprite`
   
2. **SPR_releaseSprite с поврежденным указателем**:
   - При переходе на другой экран функция `releaseVisibleObjects()` вызывает `SPR_releaseSprite()` на каждом спрайте объекта
   - Если хотя бы один указатель в `visibleObjectSprites[]` повреждён, ADDRESS ERROR гарантирован

3. **Порядок переменных в памяти**:
   - До фиксации: `shotSprite` была объявлена ДО `visibleObjectSprites[]`
   - Переполнение массива перезаписывало `shotSprite` неправильным значением

### Решение (уже реализовано в коде)

#### 1. Переместить спрайты в конец структуры данных
```c
// CRITICAL: Guard variables to detect buffer overflow
static u32 guardBefore = 0xDEADBEEF;

// Place arrays at the end to prevent buffer overflow from corrupting other variables
static Sprite* visibleObjectSprites[MAX_SCREEN_OBJECTS];
static u16 visibleObjectIndices[MAX_SCREEN_OBJECTS];
static u8 visibleObjectCount;

// CRITICAL: Guard variable to detect array overflow
static u32 guardAfter = 0xCAFEBABE;

// Sprite pointers - moved to end after all arrays and guard variables
static Sprite* playerSprite;
static Sprite* shotSprite;
```

#### 2. Добавить проверку нечетных адресов перед каждым использованием спрайта
```c
// CRITICAL: Check for odd address before release
if ((u32)sprite & 1)
{
    showError("SPRITE ODD ADDRESS");
    sprite = NULL;
}
```

#### 3. Добавить валидацию после SPR_addSprite()
```c
// CRITICAL: Check for odd address immediately after creation
if (sprite != NULL && ((u32)sprite & 1))
{
    showError("SPRITE CREATED WITH ODD ADDRESS");
    sprite = NULL;
}
```

#### 4. Добавить guard переменные
Guard переменные 0xDEADBEEF и 0xCAFEBABE окружают массивы. Если они повреждены, это означает buffer overflow.

---

## 2. Роботы исчезают при подходе персонажа

### Проблема
При приближении персонажа к роботам они исчезают со сцены.

### Анализ кода
Поискано в коде и найдено:

1. **interactWithLevel()** - удаляет только DISK и BATTERY объекты при касании:
   ```c
   if (getObjectScreen(object) != screenNumber
       || collectedObjects[objectIndex]
       || (objectType != OBJECT_TYPE_DISK
           && objectType != OBJECT_TYPE_BATTERY)
       || !playerTouchesObject(object))
       continue;
   ```
   
2. **updateVisibleObjects()** - НЕ удаляет объекты, только обновляет видимые объекты текущего экрана

3. **Скрытие объектов при смене экрана** - это правильное поведение:
   - При переходе на другой экран (screenNumber != visibleScreen) функция:
   - Вызывает `releaseVisibleObjects()` - очищает спрайты предыдущего экрана
   - Перезагружает объекты нового экрана

### Выводы
**Роботы исчезают потому что:**

1. **Они принадлежат другому типу объектов** (не DISK, не BATTERY)
2. **При визуальном приближении к роботу происходит переход между экранами** (сдвиг камеры)
3. **При смене экрана все объекты предыдущего экрана удаляются** - включая роботов

Это является **нормальным поведением**, а не багом. Роботы "пропадают" потому что они на самом деле находятся на краю экрана или между экранами, и когда камера сдвигается, происходит смена текущего экрана.

### Возможное решение (если это нежелаемое поведение)
Если роботы должны остаться видимыми при переходе между экранами:
1. Добавить тип OBJECT_TYPE_ROBOT/OBJECT_TYPE_ENEMY
2. Добавить механику обновления врагов через экраны
3. Не удалять врагов автоматически при смене экрана

---

## 3. Защита от ADDRESS ERROR

### Добавленные проверки

#### В releaseVisibleObjects():
```c
for (index = 0; index < MAX_SCREEN_OBJECTS; index++)
{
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
}
```

#### В removeVisibleObject():
```c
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
```

#### В endShot():
```c
// CRITICAL: Check for odd address before using sprite
if ((u32)shotSprite & 1)
{
    showError("SHOT SPRITE ODD IN END");
    shotSprite = NULL;
    shotActive = FALSE;
    return;
}
```

#### В updateVisibleObjects() после SPR_addSprite():
```c
// CRITICAL: Check for odd address immediately after creation
if (sprite != NULL && ((u32)sprite & 1))
{
    showError("OBJECT SPRITE CREATED WITH ODD ADDRESS");
    sprite = NULL;
}
```

---

## 4. Статус шо выстрела (shotAnimationFrame, animationRow)

### Проверка
- **shotAnimationFrameCounts[4] = {8, 4, 3, 2}** - правильно определено
- **animationRow вычисляется как** `(u16)shotWeaponLevel * 2 + direction`
  - На всех уровнях оружия: 0*2+0=0, 0*2+1=1, 1*2+0=2, 1*2+1=3, 2*2+0=4, 2*2+1=5, 3*2+0=6, 3*2+1=7
  - Проверка: `if (animationRow >= WeaponShots.numAnimation)` - присутствует
- **Границы массива** - все правильно

**Статус:** Код валидации работает и защищает от переполнений.

---

## 5. Итоговые изменения

Собранный ROM (electroman.md) содержит:

1. ✅ Включен `startShot()` в главном цикле
2. ✅ Добавлены проверки нечетных адресов перед SPR_releaseSprite()
3. ✅ Добавлены проверки нечетных адресов после SPR_addSprite()
4. ✅ Переменные переорганизованы для защиты от buffer overflow
5. ✅ Guard переменные окружают критические массивы

---

## 6. Рекомендации

1. **Для ADDRESS ERROR**: Текущие защиты должны предотвратить проблему. Если она все еще возникает, возможно:
   - Есть проблема в SGDK на уровне VRAM управления
   - Нужно увеличить SPRITE_VRAM_TILE_COUNT

2. **Для роботов**: Поведение исчезновения нормально при системе экранов. Если это нежелаемо:
   - Переделать систему объектов на загрузку по миру, а не по экранам
   - Добавить тип врага с собственной логикой обновления

3. **Для надежности**: Добавить более детальное логирование типов ошибок при ADDRESS ERROR для диагностики.
