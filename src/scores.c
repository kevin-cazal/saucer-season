/*
 * scores.c - Messages exchanged with the online score server.
 */
#include "scores.h"

#include <string.h>

#define SCORES_MAGIC 0x53534231 /* "SSB1" */
#define MAX_RANK     1000

bool scores_name_is_valid(const char *name)
{
    size_t length = strlen(name);

    if (length == 0 || length >= SCORES_NAME_LENGTH) {
        return false;
    }
    for (size_t i = 0; i < length; i++) {
        char c = name[i];
        bool allowed = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                       c == '-' || c == '_';

        if (!allowed) {
            return false;
        }
    }
    return true;
}

static void sync_entry(netbuf_t *buffer, score_entry_t *entry)
{
    sync_text(buffer, entry->name, sizeof(entry->name));
    sync_int(buffer, &entry->score, 0, SCORES_MAX_SCORE);
    sync_int(buffer, &entry->wave, 0, SCORES_MAX_WAVE);
    if (!buffer->writing && !scores_name_is_valid(entry->name)) {
        buffer->failed = true;
    }
}

void scores_sync_request(netbuf_t *buffer, score_request_t *request,
                         bool with_entry)
{
    int magic = SCORES_MAGIC;

    sync_int(buffer, &magic, SCORES_MAGIC, SCORES_MAGIC);
    sync_int(buffer, &request->mode, 0, MODE_SOLO_COUNT - 1);
    if (with_entry) {
        sync_entry(buffer, &request->entry);
    }
}

void scores_sync_table(netbuf_t *buffer, score_table_t *table)
{
    sync_int(buffer, &table->mode, 0, MODE_SOLO_COUNT - 1);
    sync_int(buffer, &table->rank, 0, MAX_RANK);
    sync_int(buffer, &table->count, 0, SCORES_TABLE_SIZE);
    for (int i = 0; i < table->count && !buffer->failed; i++) {
        sync_entry(buffer, &table->entries[i]);
    }
}
