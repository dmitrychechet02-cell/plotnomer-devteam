#include "buttons.h"

typedef struct {
    bool down;
    bool hold_fired; /* удержание уже сработало — отпускание не даёт короткого события */
    uint32_t held_ms;
    uint32_t next_repeat_ms;
    uint16_t repeats;
} btn_state_t;

static btn_state_t state[BTN_COUNT];
static btn_event_t queue[BUTTONS_QUEUE_SIZE];
static uint8_t q_head;
static uint8_t q_len;

static void push(btn_event_t ev)
{
    if (q_len >= BUTTONS_QUEUE_SIZE) {
        return; /* переполнение: лишние события теряются, как на настоящем приборе */
    }
    queue[(uint8_t)((q_head + q_len) % BUTTONS_QUEUE_SIZE)] = ev;
    q_len++;
}

void buttons_init(void)
{
    for (uint8_t i = 0; i < BTN_COUNT; i++) {
        state[i].down = false;
        state[i].hold_fired = false;
        state[i].held_ms = 0u;
        state[i].next_repeat_ms = 0u;
        state[i].repeats = 0u;
    }
    q_head = 0u;
    q_len = 0u;
}

static bool is_arrow(btn_id_t btn)
{
    return btn == BTN_UP || btn == BTN_DOWN || btn == BTN_LEFT || btn == BTN_RIGHT;
}

static btn_event_t press_event(btn_id_t btn)
{
    switch (btn) {
    case BTN_UP:
        return BTN_EV_UP;
    case BTN_DOWN:
        return BTN_EV_DOWN;
    case BTN_LEFT:
        return BTN_EV_LEFT;
    case BTN_RIGHT:
        return BTN_EV_RIGHT;
    case BTN_BACK:
        return BTN_EV_BACK;
    case BTN_CHARGE:
        return BTN_EV_CHARGE;
    case BTN_OK:
    case BTN_POWER:
    case BTN_COUNT:
        break;
    }
    return BTN_EV_NONE;
}

void buttons_set(btn_id_t btn, bool down)
{
    if (btn >= BTN_COUNT) {
        return;
    }
    btn_state_t *s = &state[btn];
    if (down == s->down) {
        return; /* повтор того же уровня (автоповтор клавиатуры ПК и т.п.) */
    }
    s->down = down;
    if (down) {
        s->held_ms = 0u;
        s->next_repeat_ms = BUTTONS_REPEAT_DELAY_MS;
        s->repeats = 0u;
        s->hold_fired = false;
        btn_event_t ev = press_event(btn);
        if (ev != BTN_EV_NONE) {
            push(ev);
        }
        return;
    }
    if (s->hold_fired) {
        return;
    }
    if (btn == BTN_OK) {
        push(BTN_EV_OK);
    } else if (btn == BTN_POWER) {
        push(BTN_EV_POWER);
    }
}

void buttons_tick(uint32_t elapsed_ms)
{
    for (uint8_t i = 0; i < BTN_COUNT; i++) {
        btn_state_t *s = &state[i];
        if (!s->down) {
            continue;
        }
        s->held_ms += elapsed_ms;
        if (i == BTN_POWER) {
            if (!s->hold_fired && s->held_ms >= BUTTONS_HOLD_MS) {
                s->hold_fired = true;
                push(BTN_EV_POWER_HOLD);
            }
        } else if (i == BTN_OK) {
            if (!s->hold_fired && s->held_ms >= BUTTONS_OK_HOLD_MS) {
                s->hold_fired = true;
                push(BTN_EV_OK_HOLD);
            }
        } else if (is_arrow((btn_id_t)i)) {
            while (s->held_ms >= s->next_repeat_ms && q_len < BUTTONS_QUEUE_SIZE) {
                s->next_repeat_ms += BUTTONS_REPEAT_MS;
                if (s->repeats < UINT16_MAX) {
                    s->repeats++;
                }
                push(press_event((btn_id_t)i));
            }
            if (s->held_ms >= s->next_repeat_ms) {
                /* Очередь полна: пропускаем накопившиеся повторы, без «догоняния». */
                s->next_repeat_ms = s->held_ms + BUTTONS_REPEAT_MS;
            }
        }
    }
}

btn_event_t buttons_pop(void)
{
    if (q_len == 0u) {
        return BTN_EV_NONE;
    }
    btn_event_t ev = queue[q_head];
    q_head = (uint8_t)((q_head + 1u) % BUTTONS_QUEUE_SIZE);
    q_len--;
    return ev;
}

uint16_t buttons_repeats(btn_id_t btn)
{
    return btn < BTN_COUNT ? state[btn].repeats : 0u;
}

bool buttons_is_down(btn_id_t btn)
{
    return btn < BTN_COUNT && state[btn].down;
}

bool buttons_any_down(void)
{
    for (uint8_t i = 0; i < BTN_COUNT; i++) {
        if (state[i].down) {
            return true;
        }
    }
    return false;
}
