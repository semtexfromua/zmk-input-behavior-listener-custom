# `zmk,input-behavior-tog-layer`

**Джерело:** `src/input_behavior_tog_layer.c` · **Биндінг:** `dts/bindings/zmk,input-behavior-tog-layer.yaml` · **Upstream behavior (badjeff), без змін**

Auto-mouse-layer: будь-який рух кулі вмикає вказаний шар, а через `time-to-live-ms` без руху — вимикає. Дозволяє не тримати клавішу для мишачого шару: торкнувся кулі — шар з кнопками миші вже активний.

## Як працює

1. На кожну input-подію behavior отримує виклик `binding_pressed`. Шар береться з `param1` binding'а.
2. Якщо шар ще не активний — активується (через work queue, негайно).
3. Таймер деактивації **перепланується** на `time-to-live-ms` від поточного моменту — кожен рух продовжує життя шару.
4. Після `time-to-live-ms` тиші шар деактивується (якщо досі активний).

Завжди повертає `TRANSPARENT` — подія йде далі по конвеєру (рух не зʼїдається, курсор рухається).

## Параметри

| Параметр | Тип | Дефолт | Опис |
|---|---|---|---|
| `time-to-live-ms` | int | 500 | Скільки тримати шар активним після останнього руху |

`#binding-cells = <1>` — параметр binding'а = індекс шару: `<&ib_tog_layer 4>`.

## Приклад

```dts
trackball_listener {
    compatible = "zmk,input-behavior-listener";
    device = <&vtrackball>;
    layers = <0 4>;                      /* база + сам mouse-шар */
    evt-type = <INPUT_EV_REL>;
    x-input-code = <INPUT_REL_X>;
    y-input-code = <INPUT_REL_Y>;
    bindings = <&ib_tog_layer 4>;        /* рух вмикає шар 4 */
};

ib_tog_layer: ib_tog_layer {
    compatible = "zmk,input-behavior-tog-layer";
    #binding-cells = <1>;
    time-to-live-ms = <500>;
};
```

## Нюанси

- Listener має слухати **і базовий шар, і цільовий** (`layers = <0 4>`), інакше після активації шару 4 рух перестане до нього доходити (listener фільтрує по найвищому активному шару) і шар одразу згасне.
- Активуєте поверх mouse-шару ще вищий (momentary) — рух перестане продовжувати TTL, шар може згаснути під пальцем; тримайте це в голові при дизайні шарів.
