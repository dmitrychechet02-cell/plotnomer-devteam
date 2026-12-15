#include "../../src/input/buttons.h"
#include "tt.h"

static int count_events(btn_event_t ev)
{
    int n = 0;
    btn_event_t e;
    while ((e = buttons_pop()) != BTN_EV_NONE) {
        if (e == ev) {
            n++;
        }
    }
    return n;
}

TT_TEST(buttons_ok_short_emitted_on_release)
{
    buttons_init();
    buttons_set(BTN_OK, true);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_NONE);
    buttons_set(BTN_OK, true); /* повтор уровня игнорируется */
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_NONE);
    buttons_tick(BUTTONS_OK_HOLD_MS - 1u); /* ОК не повторяется */
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_NONE);
    buttons_set(BTN_OK, false);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_OK);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_NONE);
    buttons_tick(1000);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_NONE);
}

TT_TEST(buttons_ok_hold_fires_once_without_ok)
{
    buttons_init();
    buttons_set(BTN_OK, true);
    buttons_tick(BUTTONS_OK_HOLD_MS - 1u);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_NONE);
    buttons_tick(1);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_OK_HOLD);
    buttons_tick(5000);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_NONE);
    buttons_set(BTN_OK, false);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_NONE);
}

TT_TEST(buttons_arrows_autorepeat)
{
    buttons_init();
    buttons_set(BTN_UP, true);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_UP);
    buttons_tick(BUTTONS_REPEAT_DELAY_MS - 1u);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_NONE);
    buttons_tick(1);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_UP);
    TT_ASSERT_EQ(buttons_repeats(BTN_UP), 1);
    for (int i = 0; i < 5; i++) {
        buttons_tick(BUTTONS_REPEAT_MS);
    }
    TT_ASSERT_EQ(count_events(BTN_EV_UP), 5);
    TT_ASSERT_EQ(buttons_repeats(BTN_UP), 6);
    buttons_set(BTN_UP, false);
    buttons_tick(1000);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_NONE);
}

TT_TEST(buttons_left_right_back_charge)
{
    buttons_init();
    buttons_set(BTN_LEFT, true);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_LEFT);
    buttons_set(BTN_LEFT, false);
    buttons_set(BTN_RIGHT, true);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_RIGHT);
    buttons_set(BTN_RIGHT, false);
    buttons_set(BTN_BACK, true);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_BACK);
    buttons_set(BTN_BACK, false);
    buttons_set(BTN_CHARGE, true);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_CHARGE);
    buttons_set(BTN_CHARGE, false);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_NONE);
}

TT_TEST(buttons_power_short_and_hold)
{
    buttons_init();
    buttons_set(BTN_POWER, true);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_NONE); /* решение — только при отпускании */
    buttons_tick(BUTTONS_HOLD_MS - 100u);
    buttons_set(BTN_POWER, false);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_POWER);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_NONE);

    buttons_set(BTN_POWER, true);
    buttons_tick(BUTTONS_HOLD_MS);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_POWER_HOLD);
    buttons_tick(5000);
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_NONE);
    buttons_set(BTN_POWER, false); /* после удержания короткое не приходит */
    TT_ASSERT_EQ(buttons_pop(), BTN_EV_NONE);
}

TT_TEST(buttons_queue_does_not_overflow)
{
    buttons_init();
    buttons_set(BTN_DOWN, true);
    buttons_tick(60000); /* огромный шаг времени */
    int n = count_events(BTN_EV_DOWN);
    TT_ASSERT(n >= 1);
    TT_ASSERT(n <= (int)BUTTONS_QUEUE_SIZE);
    TT_ASSERT(buttons_is_down(BTN_DOWN));
    TT_ASSERT(buttons_any_down());
    buttons_set(BTN_DOWN, false);
    TT_ASSERT(!buttons_any_down());
}
