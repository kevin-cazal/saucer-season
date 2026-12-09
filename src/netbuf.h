/*
 * netbuf.h - Bounds-checked byte buffer for network messages.
 *
 * Data read from the network is never trusted: every read is checked
 * against the buffer size and every value against its valid range. The
 * first violation sets `failed`, after which reads return harmless zeroes.
 *
 * The sync_* functions read or write depending on `writing`, so that one
 * function describes a structure for both directions and they can never
 * get out of step.
 */
#ifndef SS_NETBUF_H
#define SS_NETBUF_H

#include <SFML/Graphics.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t *data;
    size_t size;
    size_t used;  /* Bytes written, or read so far. */
    bool writing; /* Direction of the sync_* functions. */
    bool failed;  /* Overflow, truncated or invalid data. */
} netbuf_t;

/* Empty buffer to write a message into. */
netbuf_t netbuf_writer(uint8_t *data, size_t size);

/* Buffer positioned at the start of a received message. */
netbuf_t netbuf_reader(const uint8_t *data, size_t size);

void netbuf_put_u8(netbuf_t *buffer, uint8_t value);
void netbuf_put_u16(netbuf_t *buffer, uint16_t value);
void netbuf_put_u32(netbuf_t *buffer, uint32_t value);
uint8_t netbuf_get_u8(netbuf_t *buffer);
uint16_t netbuf_get_u16(netbuf_t *buffer);
uint32_t netbuf_get_u32(netbuf_t *buffer);

/* Integer that must lie in [low, high]. */
void sync_int(netbuf_t *buffer, int *value, int low, int high);

/* Finite number. */
void sync_float(netbuf_t *buffer, float *value);
void sync_bool(netbuf_t *buffer, bool *value);
void sync_vector(netbuf_t *buffer, sfVector2f *value);
void sync_color(netbuf_t *buffer, sfColor *value);

/* NUL-terminated text in a fixed array of `size` bytes. */
void sync_text(netbuf_t *buffer, char *text, size_t size);

#endif /* SS_NETBUF_H */
