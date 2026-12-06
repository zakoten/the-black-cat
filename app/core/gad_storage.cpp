// gad_storage.cpp
#include "gad_storage.h"
#include <string.h>

static uint32_t s_seq = 0;        // number of the last valid copy
static int      s_base = 0;       // slot pair in use: 0-1, or 2-3, 4-5... (see gad_storage_load)
static int      s_next_slot = 0;  // where to write next time (the older copy), 0 or 1
#define MAX_PAIRS 4

uint32_t gad_crc32(const void *data, size_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    uint32_t crc = 0xFFFFFFFFu;
    while (len--) {
        crc ^= *p++;
        for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

static bool record_valid(const gad_save_record_t *r)
{
    return r->magic == GAD_SAVE_MAGIC
        && r->version == GAD_SAVE_VERSION
        && r->size == sizeof(gad_state_t)
        && r->crc == gad_crc32(r, offsetof(gad_save_record_t, crc));
}

// Each slot pair is checked like this: if it has a valid save, use it; if it is empty, use it for
// a new pet; if it holds data we cannot read (a save from an older or newer
// firmware, with another structure) NEVER touch it and move to the next pair. This way a
// firmware update does not erase data: going back to the previous firmware finds it again.
bool gad_storage_load(gad_state_t *out)
{
    static gad_save_record_t r[2];   // static: no 1 KB on the stack
    bool ok[2];
    for (s_base = 0; s_base < 2 * MAX_PAIRS; s_base += 2) {
        bool any = gad_platform_storage_exists(s_base) || gad_platform_storage_exists(s_base + 1);
        if (!any) break;                                   // empty pair: we use it
        bool valid = false;
        for (int i = 0; i < 2; i++)
            valid |= gad_platform_storage_read(s_base + i, &r[i], sizeof(r[i])) && record_valid(&r[i]);
        if (valid) break;                                  // good save: we load it
    }
    if (s_base >= 2 * MAX_PAIRS) {                         // all taken by unreadable data:
        s_base = -1;                                       // nothing is overwritten (see save)
        return false;
    }
    for (int i = 0; i < 2; i++)
        ok[i] = gad_platform_storage_read(s_base + i, &r[i], sizeof(r[i])) && record_valid(&r[i]);
    s_next_slot = 0;

    int best = -1;
    if (ok[0] && ok[1]) best = (r[1].seq > r[0].seq) ? 1 : 0;
    else if (ok[0])     best = 0;
    else if (ok[1])     best = 1;
    if (best < 0) return false;

    memcpy(out, &r[best].state, sizeof(*out));
    s_seq = r[best].seq;
    s_next_slot = 1 - best;          // never overwrite the good copy
    return true;
}

uint32_t gad_storage_seq(void) { return s_seq; }

bool gad_storage_save(const gad_state_t *s)
{
    static gad_save_record_t r;
    if (s_base < 0) return false;    // no free space without erasing data: better not to save
    memset(&r, 0, sizeof(r));        // padding bytes at zero: CRC always the same
    r.magic = GAD_SAVE_MAGIC;
    r.version = GAD_SAVE_VERSION;
    r.size = (uint16_t)sizeof(gad_state_t);
    r.seq = s_seq + 1;
    memcpy(&r.state, s, sizeof(*s));
    r.crc = gad_crc32(&r, offsetof(gad_save_record_t, crc));

    if (!gad_platform_storage_write(s_base + s_next_slot, &r, sizeof(r)))
        return false;                // retry on the same slot: the other stays good
    s_seq = r.seq;
    s_next_slot = 1 - s_next_slot;
    return true;
}
