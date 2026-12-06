// gad_storage.h
// Saving the state safely even if the battery is unplugged (NFR-2, FR-3b).
//
// Idea: we keep TWO copies ("slots" 0 and 1) and always write to the older one.
// Each copy has a sequence number and a checksum (CRC32).
// If power drops mid-write, that copy is broken
// but the other is intact: on restart we resume from the last valid copy.
#pragma once

#include <stddef.h>
#include "gad_model.h"

#define GAD_SAVE_MAGIC   0x53444147u   // "GADS"
// 2: tasks with multiple dates (gad_task_def_t.dates). A version 1 save is not loaded:
//    fine as long as no device has been delivered. AFTER delivery every structure
//    change must convert the old save instead of discarding it (never lose data).
#define GAD_SAVE_VERSION 2

typedef struct {
    uint32_t    magic;
    uint16_t    version;
    uint16_t    size;      // sizeof(gad_state_t), extra check
    uint32_t    seq;       // grows with every save
    gad_state_t state;
    uint32_t    crc;       // CRC32 of everything before it
} gad_save_record_t;

// Number of the last save (1 = the very first, just created)
uint32_t gad_storage_seq(void);

// To implement on the platform (file on PC, flash on ESP32).
// They must return false if something goes wrong.
bool gad_platform_storage_read(int slot, void *buf, size_t len);
// true if the slot holds something (even a save we cannot read)
bool gad_platform_storage_exists(int slot);
bool gad_platform_storage_write(int slot, const void *buf, size_t len);

bool     gad_storage_load(gad_state_t *out);        // false = no valid save
bool     gad_storage_save(const gad_state_t *s);
uint32_t gad_crc32(const void *data, size_t len);
