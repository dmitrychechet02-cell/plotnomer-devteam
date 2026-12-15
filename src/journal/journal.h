#ifndef JOURNAL_H
#define JOURNAL_H

#include <stdbool.h>
#include <stdint.h>

/* Журнал измерений: кольцевой буфер записей по 32 байта (ТЗ FR-04). */

#define JOURNAL_CAPACITY   100000u
#define JOURNAL_ENTRY_SIZE 32u
#define JOURNAL_MAGIC      0x4C47u /* 'L' | 'G' << 8 */
#define JOURNAL_VERSION    1u

/* Источник записи. */
typedef enum {
    JOURNAL_SRC_INTERVAL = 0,
    JOURNAL_SRC_ALARM = 1,
    JOURNAL_SRC_ERROR = 2,
    JOURNAL_SRC_MANUAL = 3,
} journal_src_t;

typedef struct {
    uint16_t magic;
    uint8_t version;
    uint8_t flags;
    uint32_t seq;
    uint32_t timestamp;
    int32_t density_mkg_m3;
    int16_t temp_c100;
    uint16_t status;
    uint8_t quality;
    uint8_t src;
    uint16_t reserved;
    uint16_t crc;
    uint8_t pad[6];
} journal_entry_t;

typedef struct {
    journal_entry_t *entries;
    uint32_t capacity;
    uint32_t head; /* индекс самой старой записи */
    uint32_t count;
    uint32_t next_seq;
} journal_t;

void journal_init(journal_t *j, journal_entry_t *entries, uint32_t capacity);
/* Добавить запись. Поля magic/version/seq/crc заполняет сама функция. */
journal_entry_t *journal_append(journal_t *j, const journal_entry_t *src);
const journal_entry_t *journal_at(const journal_t *j, uint32_t idx); /* 0 — самая старая */
void journal_clear(journal_t *j);
bool journal_entry_valid(const journal_entry_t *e);
uint16_t journal_entry_crc(const journal_entry_t *e);

#endif /* JOURNAL_H */
