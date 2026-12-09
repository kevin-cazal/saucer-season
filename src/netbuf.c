/*
 * netbuf.c - Bounds-checked byte buffer for network messages.
 */
#include "netbuf.h"

#include <math.h>
#include <string.h>

netbuf_t netbuf_writer(uint8_t *data, size_t size)
{
    netbuf_t buffer = {data, size, 0, true, false};

    return buffer;
}

netbuf_t netbuf_reader(const uint8_t *data, size_t size)
{
    /*
     * The reader never writes through `data`; the cast only lets both
     * directions share one structure.
     */
    netbuf_t buffer = {(uint8_t *)(uintptr_t)data, size, 0, false, false};

    return buffer;
}

/* Reserves `count` bytes; returns NULL (and fails) when they do not fit. */
static uint8_t *take(netbuf_t *buffer, size_t count)
{
    uint8_t *bytes = NULL;

    if (buffer->failed || count > buffer->size - buffer->used) {
        buffer->failed = true;
        return NULL;
    }
    bytes = buffer->data + buffer->used;
    buffer->used += count;
    return bytes;
}

void netbuf_put_u8(netbuf_t *buffer, uint8_t value)
{
    uint8_t *bytes = take(buffer, 1);

    if (bytes != NULL) {
        bytes[0] = value;
    }
}

void netbuf_put_u16(netbuf_t *buffer, uint16_t value)
{
    uint8_t *bytes = take(buffer, 2);

    if (bytes != NULL) {
        bytes[0] = (uint8_t)(value & 0xFFu);
        bytes[1] = (uint8_t)(value >> 8);
    }
}

void netbuf_put_u32(netbuf_t *buffer, uint32_t value)
{
    uint8_t *bytes = take(buffer, 4);

    if (bytes != NULL) {
        for (int i = 0; i < 4; i++) {
            bytes[i] = (uint8_t)((value >> (8 * i)) & 0xFFu);
        }
    }
}

uint8_t netbuf_get_u8(netbuf_t *buffer)
{
    const uint8_t *bytes = take(buffer, 1);

    return (bytes != NULL) ? bytes[0] : 0;
}

uint16_t netbuf_get_u16(netbuf_t *buffer)
{
    const uint8_t *bytes = take(buffer, 2);

    if (bytes == NULL) {
        return 0;
    }
    return (uint16_t)(bytes[0] | (bytes[1] << 8));
}

uint32_t netbuf_get_u32(netbuf_t *buffer)
{
    const uint8_t *bytes = take(buffer, 4);
    uint32_t value = 0;

    if (bytes == NULL) {
        return 0;
    }
    for (int i = 0; i < 4; i++) {
        value |= (uint32_t)bytes[i] << (8 * i);
    }
    return value;
}

void sync_int(netbuf_t *buffer, int *value, int low, int high)
{
    int32_t received = 0;

    if (buffer->writing) {
        netbuf_put_u32(buffer, (uint32_t)*value);
        return;
    }
    received = (int32_t)netbuf_get_u32(buffer);
    if (received < low || received > high) {
        buffer->failed = true;
        received = low;
    }
    *value = buffer->failed ? low : (int)received;
}

void sync_float(netbuf_t *buffer, float *value)
{
    uint32_t bits = 0;
    float received = 0.0f;

    if (buffer->writing) {
        memcpy(&bits, value, sizeof(bits));
        netbuf_put_u32(buffer, bits);
        return;
    }
    bits = netbuf_get_u32(buffer);
    memcpy(&received, &bits, sizeof(received));
    if (!isfinite(received)) {
        buffer->failed = true;
    }
    *value = buffer->failed ? 0.0f : received;
}

void sync_bool(netbuf_t *buffer, bool *value)
{
    uint8_t received = 0;

    if (buffer->writing) {
        netbuf_put_u8(buffer, *value ? 1 : 0);
        return;
    }
    received = netbuf_get_u8(buffer);
    if (received > 1) {
        buffer->failed = true;
    }
    *value = (received == 1) && !buffer->failed;
}

void sync_vector(netbuf_t *buffer, sfVector2f *value)
{
    sync_float(buffer, &value->x);
    sync_float(buffer, &value->y);
}

void sync_color(netbuf_t *buffer, sfColor *value)
{
    if (buffer->writing) {
        netbuf_put_u8(buffer, value->r);
        netbuf_put_u8(buffer, value->g);
        netbuf_put_u8(buffer, value->b);
        netbuf_put_u8(buffer, value->a);
        return;
    }
    value->r = netbuf_get_u8(buffer);
    value->g = netbuf_get_u8(buffer);
    value->b = netbuf_get_u8(buffer);
    value->a = netbuf_get_u8(buffer);
}

void sync_text(netbuf_t *buffer, char *text, size_t size)
{
    uint8_t *bytes = take(buffer, size);

    if (bytes == NULL) {
        if (!buffer->writing) {
            text[0] = '\0';
        }
        return;
    }
    if (buffer->writing) {
        memcpy(bytes, text, size);
        return;
    }
    memcpy(text, bytes, size);
    text[size - 1] = '\0';
    for (size_t i = 0; text[i] != '\0'; i++) {
        if (text[i] < ' ' || text[i] > '~') {
            text[i] = '?'; /* Only printable ASCII reaches the screen. */
        }
    }
}
