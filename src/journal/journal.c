#include "journal.h"

#define JOURNAL_CRC_SPAN 24u /* байты magic..reserved */

static uint16_t crc16_ccitt(const uint8_t *data, uint32_t len)
{
    uint16_t crc = 0xFFFFu;
    for (uint32_t i = 0; i < len; i++) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8);
        for (uint8_t bit = 0; bit < 8u; bit++) {
            crc = (crc & 0x8000u) != 0u ? (uint16_t)((uint16_t)(crc << 1) ^ 0x1021u)
                                        : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

uint16_t journal_entry_crc(const journal_entry_t *e)
{
    return crc16_ccitt((const uint8_t *)e, JOURNAL_CRC_SPAN);
}

void journal_init(journal_t *j, journal_entry_t *entries, uint32_t capacity)
{
    j->entries = entries;
    j->capacity = capacity;
    j->head = 0u;
    j->count = 0u;
    j->next_seq = 0u;
}

journal_entry_t *journal_append(journal_t *j, const journal_entry_t *src)
{
    if (j->entries == 0 || j->capacity == 0u) {
        return 0;
    }
    journal_entry_t e;
    e.magic = JOURNAL_MAGIC;
    e.version = JOURNAL_VERSION;
    e.flags = src->flags;
    j->next_seq++;
    e.seq = j->next_seq;
    e.timestamp = src->timestamp;
    e.density_mkg_m3 = src->density_mkg_m3;
    e.temp_c100 = src->temp_c100;
    e.status = src->status;
    e.quality = src->quality;
    e.src = src->src;
    e.reserved = src->reserved;
    e.crc = 0u;
    for (uint8_t i = 0; i < 6u; i++) {
        e.pad[i] = 0u;
    }
    e.crc = journal_entry_crc(&e);

    uint32_t idx;
    if (j->count < j->capacity) {
        idx = (j->head + j->count) % j->capacity;
        j->count++;
    } else {
        idx = j->head;
        j->head = (j->head + 1u) % j->capacity;
    }
    j->entries[idx] = e;
    return &j->entries[idx];
}

const journal_entry_t *journal_at(const journal_t *j, uint32_t idx)
{
    if (idx >= j->count || j->entries == 0 || j->capacity == 0u) {
        return 0;
    }
    return &j->entries[(j->head + idx) % j->capacity];
}

void journal_clear(journal_t *j)
{
    j->head = 0u;
    j->count = 0u;
    j->next_seq = 0u;
}

bool journal_entry_valid(const journal_entry_t *e)
{
    if (e == 0) {
        return false;
    }
    if (e->magic != JOURNAL_MAGIC || e->version != JOURNAL_VERSION) {
        return false;
    }
    return e->crc == journal_entry_crc(e);
}
