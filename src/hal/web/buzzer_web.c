/* Реализация buzzer.h для эмулятора: копит события для web/emulator.js. */
#include "buzzer_web.h"

#include "../buzzer.h"

static uint32_t beep_seq;
static uint32_t beep_pattern;

void buzzer_web_reset(void)
{
    beep_seq = 0u;
    beep_pattern = 0u;
}

void buzzer_beep(buzzer_pattern_t pattern)
{
    beep_seq++;
    beep_pattern = (uint32_t)pattern;
}

uint32_t buzzer_web_seq(void)
{
    return beep_seq;
}

uint32_t buzzer_web_pattern(void)
{
    return beep_pattern;
}
