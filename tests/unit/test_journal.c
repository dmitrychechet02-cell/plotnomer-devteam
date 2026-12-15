#include <string.h>

#include "../../src/journal/journal.h"
#include "tt.h"

static journal_entry_t storage[3];
static journal_t j;

static journal_entry_t make(uint32_t ts, int32_t density, uint8_t src)
{
    journal_entry_t e;
    memset(&e, 0, sizeof e);
    e.timestamp = ts;
    e.density_mkg_m3 = density;
    e.temp_c100 = 2500;
    e.status = 1u;
    e.quality = 99u;
    e.src = src;
    return e;
}

TT_TEST(journal_entry_is_32_bytes)
{
    TT_ASSERT_EQ(sizeof(journal_entry_t), JOURNAL_ENTRY_SIZE);
}

TT_TEST(journal_append_and_read)
{
    journal_init(&j, storage, 3u);
    for (uint32_t i = 0; i < 3u; i++) {
        journal_entry_t e = make(1000u + i, (int32_t)(1000000 + i), JOURNAL_SRC_INTERVAL);
        TT_ASSERT(journal_append(&j, &e) != NULL);
    }
    TT_ASSERT_EQ(j.count, 3u);
    for (uint32_t i = 0; i < 3u; i++) {
        const journal_entry_t *e = journal_at(&j, i);
        TT_ASSERT(e != NULL);
        TT_ASSERT_EQ(e->seq, i + 1u);
        TT_ASSERT_EQ(e->density_mkg_m3, (int32_t)(1000000 + i));
        TT_ASSERT(journal_entry_valid(e));
    }
    TT_ASSERT(journal_at(&j, 3u) == NULL);
}

TT_TEST(journal_ring_overwrites_oldest)
{
    journal_init(&j, storage, 3u);
    for (uint32_t i = 0; i < 5u; i++) {
        journal_entry_t e = make(i, (int32_t)i, JOURNAL_SRC_ALARM);
        journal_append(&j, &e);
    }
    TT_ASSERT_EQ(j.count, 3u);
    TT_ASSERT_EQ(journal_at(&j, 0u)->seq, 3u);
    TT_ASSERT_EQ(journal_at(&j, 2u)->seq, 5u);
    TT_ASSERT_EQ(journal_at(&j, 0u)->timestamp, 2u);
}

TT_TEST(journal_crc_detects_corruption)
{
    journal_init(&j, storage, 3u);
    journal_entry_t e = make(1u, 1000000, JOURNAL_SRC_INTERVAL);
    journal_entry_t *stored = journal_append(&j, &e);
    TT_ASSERT(stored != NULL);
    TT_ASSERT(journal_entry_valid(stored));
    stored->density_mkg_m3 ^= 1;
    TT_ASSERT(!journal_entry_valid(stored));
}

TT_TEST(journal_clear_and_empty_limits)
{
    journal_init(&j, storage, 3u);
    TT_ASSERT(journal_at(&j, 0u) == NULL);
    journal_entry_t e = make(1u, 1000000, JOURNAL_SRC_INTERVAL);
    journal_append(&j, &e);
    journal_clear(&j);
    TT_ASSERT_EQ(j.count, 0u);
    TT_ASSERT(journal_at(&j, 0u) == NULL);
    journal_init(&j, NULL, 3u);
    TT_ASSERT(journal_append(&j, &e) == NULL);
    journal_init(&j, storage, 0u);
    TT_ASSERT(journal_append(&j, &e) == NULL);
}
