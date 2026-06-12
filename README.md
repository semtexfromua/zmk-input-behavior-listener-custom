# ZMK Input Behavior Listener — custom fork

Форк [badjeff/zmk-input-behavior-listener](https://github.com/badjeff/zmk-input-behavior-listener) з кастомними behaviors під Charybdis-трекбол. Модуль перехоплює input-події сенсора, фільтрує їх по активних `layers` і пропускає через ланцюжок `input-behavior` bindings перед відправкою HID-репорта.

## Що додано в цьому форку

| Зміна | Тип | Файл |
|---|---|---|
| Lossless-скейлінг у listener (фікс мертвої зони) | **мод** upstream-коду | `src/input_behavior_listener.c` |
| `zmk,input-behavior-scroll-axis-lock` — скрол однією віссю | **новий** behavior | `src/input_behavior_scroll_axis_lock.c` |
| `zmk,input-behavior-move-to-keypress` — рух → натискання клавіш | **новий** behavior | `src/input_behavior_move_to_keypress.c` |

Upstream-behaviors (`tog-layer`, `scaler`) лишилися без змін. `scaler` для скролу більше не потрібен — його заміняє `scroll-axis-lock`.

Детальна документація по кожному компоненту: [listener](docs/listener.md) · [scroll-axis-lock](docs/scroll-axis-lock.md) · [move-to-keypress](docs/move-to-keypress.md) · [tog-layer](docs/tog-layer.md) · [scaler](docs/scaler.md)

---

## Фікс мертвої зони (listener)

**Проблема upstream:** `scale-divisor` ділив значення кожної події окремо з відкиданням остачі. При повільному веденні кулі події приходять по 1–5 каунтів → після `/6` це 0 → повільний рух **повністю зникав** (мертва зона), а на середніх швидкостях курсор систематично недобирав.

**Фікс:** остача від ділення зберігається per-axis і додається до наступної події. Повільний рух дає рівний потік одиничок, сумарна пропорція `multiplier/divisor` точна в часі. Середня чутливість не змінюється — тільки зникають втрати.

Працює автоматично для всіх listener'ів зі `scale-divisor` — окремого конфігу нема.

## `zmk,input-behavior-scroll-axis-lock`

Скрол у стилі [inorichi/zmk-pmw3610-driver](https://github.com/inorichi/zmk-pmw3610-driver): вертикаль і горизонталь активні одночасно, але **один тік = строго одна вісь**. Кулю неможливо крутити ідеально рівно — цей behavior робить скрол рівним за тебе.

Алгоритм:

1. Каунти обох осей накопичуються в окремі акумулятори.
2. Коли |акумулятор| домінантної осі перевищує `tick` — один тік `±1` по цій осі, **обидва** акумулятори скидаються (слабша вісь ніколи не доповзає до порога). Вертикаль має пріоритет на діагоналі.
3. Після тіку протилежна вісь заблокована на `lockout-ms`. Перпендикулярний ривок, що перетнув поріг під час лока, **викидається** (не відкладається) — захист від випадкових діагональних тіків.
4. Пауза >300 мс скидає акумулятори — залишки старого жесту не стріляють на початку нового.

Behavior сам формує і шле HID-репорт скролу (події завжди поглинаються listener'ом).

### Параметри

| Параметр | Дефолт | Опис |
|---|---|---|
| `tick` | 20 | Каунтів сенсора на один тік скролу. Менше = швидший скрол. При CPI 2200: `100` ≈ 1.2 мм поверхні кулі на тік |
| `lockout-ms` | 250 | Блокування протилежної осі після тіку. Більше = жорсткіша фіксація осі, повільніше перемикання між осями |

### Приклад

```dts
trackball_scroll_listener {
    compatible = "zmk,input-behavior-listener";
    device = <&vtrackball>;
    layers = <1>;
    evt-type = <INPUT_EV_REL>;
    x-input-code = <INPUT_REL_HWHEEL>;
    y-input-code = <INPUT_REL_WHEEL>;
    /* без scale-divisor: behavior працює із сирими каунтами */
    /* напрямок: x-invert / y-invert тут, на listener'і */
    bindings = <&ib_scroll_axis_lock>;
};

ib_scroll_axis_lock: ib_scroll_axis_lock {
    compatible = "zmk,input-behavior-scroll-axis-lock";
    #binding-cells = <0>;
    tick = <100>;
    lockout-ms = <250>;
};
```

## `zmk,input-behavior-move-to-keypress`

Конвертує рух трекбола в натискання клавіш: 4 bindings у порядку **RIGHT, LEFT, UP, DOWN**. Накопичує дельту до порога, тригерить binding через work queue (без блокування input-потоку), поріг віднімається (довгий рух = серія натискань у темпі `rate-limit-ms`), дельта клампиться на 3×threshold.

### Параметри

| Параметр | Дефолт | Опис |
|---|---|---|
| `threshold` | 50 | Каунтів до спрацювання (спільний для осей) |
| `x-threshold` / `y-threshold` | = threshold | Окремі пороги по осях |
| `rate-limit-ms` | 50 | Мінімальний інтервал між натисканнями |
| `x-invert` / `y-invert` | false | Інверсія осі |
| `reset-other-axis` | false | Скидати протилежну вісь при спрацюванні (без діагоналей) |

### Приклад 1: стрілки (точна навігація)

```dts
ib_arrow_nav: ib_arrow_nav {
    compatible = "zmk,input-behavior-move-to-keypress";
    #binding-cells = <0>;
    threshold = <250>;
    x-threshold = <200>;
    y-threshold = <300>;
    rate-limit-ms = <15>;
    reset-other-axis;
    bindings = <&kp RIGHT>, <&kp LEFT>, <&kp UP>, <&kp DOWN>;
};
```

### Приклад 2: жести робочих столів (KDE)

Великий поріг + повільний rate-limit = спрацьовує тільки свідомий флік кулею:

```dts
/* вліво/вправо = перемикання столів, вверх = Overview, вниз = Grid View */
ib_gesture_nav: ib_gesture_nav {
    compatible = "zmk,input-behavior-move-to-keypress";
    #binding-cells = <0>;
    threshold = <600>;
    rate-limit-ms = <250>;
    reset-other-axis;
    bindings = <&kp LG(LC(RIGHT))>, <&kp LG(LC(LEFT))>, <&kp LG(W)>, <&kp LG(G)>;
};
```

## Upstream behaviors

- `zmk,input-behavior-tog-layer` — auto-mouse-layer: вмикає шар при русі кулі, вимикає після `time-to-live-ms` неактивності.
- `zmk,input-behavior-scaler` — акумулюючий дільник для однієї осі (`bindings = <&ib_wheel_scaler 1 8>` = ×1/8). Для скролу заміщений `scroll-axis-lock`.

## Повний приклад розводки шарів

```dts
/ {
    /* шар 0: курсор (scale-divisor без мертвої зони завдяки фіксу) */
    trackball_listener {
        compatible = "zmk,input-behavior-listener";
        device = <&vtrackball>;
        layers = <0>;
        evt-type = <INPUT_EV_REL>;
        x-input-code = <INPUT_REL_X>;
        y-input-code = <INPUT_REL_Y>;
        scale-multiplier = <1>;
        scale-divisor = <6>;
    };

    /* шар 1: axis-locked скрол */
    trackball_scroll_listener { /* ...як у прикладі вище... */ };

    /* шар 2: стрілки */
    trackball_arrow_listener {
        compatible = "zmk,input-behavior-listener";
        device = <&vtrackball>;
        layers = <2>;
        evt-type = <INPUT_EV_REL>;
        x-input-code = <INPUT_REL_X>;
        y-input-code = <INPUT_REL_Y>;
        bindings = <&ib_arrow_nav>;
    };

    /* шар 3: жести столів */
    trackball_gesture_listener {
        compatible = "zmk,input-behavior-listener";
        device = <&vtrackball>;
        layers = <3>;
        evt-type = <INPUT_EV_REL>;
        x-input-code = <INPUT_REL_X>;
        y-input-code = <INPUT_REL_Y>;
        bindings = <&ib_gesture_nav>;
    };
};
```

## Встановлення

`config/west.yml` вашої прошивки:

```yaml
manifest:
  remotes:
    - name: semtexfromua
      url-base: https://github.com/semtexfromua
  projects:
    - name: zmk-input-behavior-listener-custom
      remote: semtexfromua
      revision: <sha>   # пінити конкретний коміт, бампати свідомо
```

Behaviors компілюються тільки там, де працює keymap-процесинг: на central-половині або донглі (див. guard у `CMakeLists.txt`). Після зміни ревізії модуля не забудьте перезібрати і перешити саме central.

## Подяки

- [badjeff](https://github.com/badjeff) — оригінальний модуль і вся інфраструктура input behaviors.
- [inorichi](https://github.com/inorichi/zmk-pmw3610-driver) — референсна семантика axis-locked скролу.
