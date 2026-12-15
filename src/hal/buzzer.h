#ifndef BUZZER_H
#define BUZZER_H

/* Тоновые шаблоны бузера (ТЗ FR-07). */
typedef enum {
    BUZZER_CONFIRM = 0,
    BUZZER_ERROR = 1,
    BUZZER_ALARM = 2,
} buzzer_pattern_t;

void buzzer_beep(buzzer_pattern_t pattern);

#endif /* BUZZER_H */
