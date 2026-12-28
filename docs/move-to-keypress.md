# `zmk,input-behavior-move-to-keypress`

**Джерело:** `src/input_behavior_move_to_keypress.c` · **Биндінг:** `dts/bindings/zmk,input-behavior-move-to-keypress.yaml` · **Кастомний behavior цього форку**

Перетворює рух трекбола на натискання клавіш (або будь-яких ZMK-behaviors). Чотири напрямки — чотири bindings. Два головні застосування: **стрілочна навігація** (дрібні пороги, швидкий повтор) і **жести** на кшталт перемикання робочих столів (великі пороги, повільний повтор).

## Алгоритм

1. Кожна подія `REL_X`/`REL_Y` додається у дельту своєї осі (з урахуванням `x-invert`/`y-invert`). Дельти клампляться на ±3×поріг — довгий швидкий рух не накопичує "борг" більш ніж на три спрацювання. Після паузи понад **300 мс** дельти обнуляються: рух до паузи не дотискає клавішу.
2. **Rate-limit:** якщо від останнього спрацювання минуло менше `rate-limit-ms`, подія **викидається повністю** (не акумулюється). Це навмисно: пауза між натисканнями — це пауза, а не буферизація.
3. Перевірка порогів — **X першою** (горизонталь у пріоритеті на діагоналі):
   - `x_delta ≥ x-threshold` → bindings[0] (RIGHT); `≤ −x-threshold` → bindings[1] (LEFT);
   - інакше `y_delta ≥ y-threshold` → bindings[3] (DOWN); `≤ −y-threshold` → bindings[2] (UP).
4. При спрацюванні поріг **віднімається** від дельти (не повне скидання) — безперервне обертання дає серію натискань у темпі `rate-limit-ms`. З `reset-other-axis` протилежна дельта обнуляється — без діагонального дрейфу.
5. Натискання йде через work queue: press одразу, release через 10 мс після нього, без блокування input-потоку. Press перевіряє, що шар усе ще активний, тож хвіст руху після відпускання шару не дотискає клавіш. Release шар **не** перевіряє: натиснуте завжди відпускається. Поки клавіша натиснута, нова не спрацьовує.

Усі оброблені події руху поглинаються (`OPAQUE`) — курсор на цьому шарі не рухається.

## Параметри

| Параметр | Тип | Дефолт | Опис |
|---|---|---|---|
| `threshold` | int | 50 | Спільний поріг спрацювання (каунтів) |
| `x-threshold` / `y-threshold` | int | = `threshold` | Окремі пороги по осях |
| `rate-limit-ms` | int | 50 | Мінімальний інтервал між натисканнями; події в цьому вікні викидаються |
| `x-invert` / `y-invert` | bool | false | Інверсія осі |
| `accel-points` | array | — | Прискорення: до 8 пар «каунтів/с, %», як у [listener](listener.md#прискорення-курсора). Повільний рух важить менше (точніше по символу), різкий більше. З ним рух під час `rate-limit-ms` не викидається, а накопичується (до 3 порогів) |
| `reset-other-axis` | bool | false | Обнуляти протилежну дельту при спрацюванні |
| `bindings` | phandle-array | — | Рівно 4: **RIGHT, LEFT, UP, DOWN** |

`#binding-cells = <0>`.

## Приклад 1: стрілки

```dts
trackball_arrow_listener {
    compatible = "zmk,input-behavior-listener";
    device = <&vtrackball>;
    layers = <2>;
    evt-type = <INPUT_EV_REL>;
    x-input-code = <INPUT_REL_X>;
    y-input-code = <INPUT_REL_Y>;
    bindings = <&ib_arrow_nav>;
};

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

## Приклад 2: жести робочих столів (KDE Plasma)

Великий поріг (~7 мм поверхні кулі при CPI 2200) + повільний rate-limit: спрацьовує лише свідомий флік, довге обертання гортає столи по одному кожні 250 мс.

```dts
/* вліво/вправо = столи, вверх = Overview (Meta+W), вниз = Grid View (Meta+G) */
ib_gesture_nav: ib_gesture_nav {
    compatible = "zmk,input-behavior-move-to-keypress";
    #binding-cells = <0>;
    threshold = <600>;
    rate-limit-ms = <250>;
    reset-other-axis;
    bindings = <&kp LG(LC(RIGHT))>, <&kp LG(LC(LEFT))>, <&kp LG(W)>, <&kp LG(G)>;
};
```

## Тюнінг

- Пороги рахуються у **тих значеннях, що приходять від listener'а**: якщо там стоїть `scale-divisor`, сирі каунти вже поділені — поріг 10 при дільнику 8 означає ~80 сирих каунтів. Простіше тримати дільник 1 і налаштовувати лише пороги.
- Спрацьовує надто легко → підняти поріг; "проковтує" швидкі повтори → зменшити `rate-limit-ms`; випадкові перпендикулярні натискання → `reset-other-axis` плюс підняти поріг перпендикулярної осі.
- У bindings працює будь-який behavior із `binding_pressed/released` — `&kp`, макроси, моди.
