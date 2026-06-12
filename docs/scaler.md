# `zmk,input-behavior-scaler`

**Джерело:** `src/input_behavior_scaler.c` · **Биндінг:** `dts/bindings/zmk,input-behavior-scaler.yaml` · **Upstream behavior (badjeff), без змін**

Акумулюючий дільник для **однієї осі/коду**: збирає дельту подій, поки масштабований результат не стане ненульовим, тоді віддає його однією подією. Історично використовувався для зниження роздільності скролу (`×1/14`). У цьому форку для скролу заміщений [`scroll-axis-lock`](scroll-axis-lock.md), але лишається в модулі для інших задач масштабування.

## Як працює

1. Фільтр: подія має збігтися з `evt-type` **і** `input-code` ноди — інакше `TRANSPARENT` (інші осі/коди behavior не чіпає).
2. Дельта події додається в акумулятор (приймаються `REL_X/Y/WHEEL/HWHEEL/MISC`).
3. `sval = delta × param1 / param2` (цілочисельно):
   - `sval == 0` → подія поглинається (`OPAQUE`), дельта чекає наступних подій;
   - `sval != 0` → `evt->value = sval`, акумулятор **скидається повністю**, подія йде далі (`TRANSPARENT`).
4. `param1 == 0` — вимикач: усе поглинається, вісь заглушена.

**Особливість:** при еміті скидається вся накопичена дельта, а не лише "витрачена" на `sval` частина — остача втрачається. Для дрібних значень це дає помітну нелінійність (на відміну від скейлінгу listener'а, який у цьому форку остачу зберігає).

## Параметри

| Параметр | Тип | Дефолт | Опис |
|---|---|---|---|
| `evt-type` | int | `-1` | Тип подій (звичайно `INPUT_EV_REL`) |
| `input-code` | int | `-1` | Єдиний код, який обробляється (наприклад `INPUT_REL_WHEEL`) |

`#binding-cells = <2>`: `param1` = множник, `param2` = дільник — задаються в binding'у.

## Приклад

```dts
trackball_scroll_listener {
    compatible = "zmk,input-behavior-listener";
    device = <&vtrackball>;
    layers = <1>;
    evt-type = <INPUT_EV_REL>;
    x-input-code = <INPUT_REL_MISC>;     /* X викинути (MISC не акумулюється) */
    y-input-code = <INPUT_REL_WHEEL>;
    bindings = <&ib_wheel_scaler 1 14>;  /* WHEEL × 1/14 */
};

ib_wheel_scaler: ib_wheel_scaler {
    compatible = "zmk,input-behavior-scaler";
    #binding-cells = <2>;
    evt-type = <INPUT_EV_REL>;
    input-code = <INPUT_REL_WHEEL>;
};
```

## Обмеження (чому для скролу його замінили)

- Одна нода = одна вісь; осі нічого не знають одна про одну — двовісьовий скрол дрейфує по діагоналі.
- Втрата остачі при кожному еміті.
- Немає захисту від поперечних ривків.

Для скролу трекболом використовуйте [`scroll-axis-lock`](scroll-axis-lock.md); `scaler` доречний там, де треба просто знизити роздільність одного коду.
