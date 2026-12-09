/*
 * websocket.c - Server side of the WebSocket protocol (RFC 6455).
 */
#include "websocket.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define SHA1_SIZE     20
#define SHA1_BLOCK    64
#define KEY_MAX       64
#define ACCEPT_SIZE   29 /* Base64 of 20 bytes, plus the final NUL. */
#define OPCODE_MASK   0x0Fu
#define OPCODE_BINARY 0x02u
#define OPCODE_CLOSE  0x08u
#define FINAL_FRAME   0x80u
#define MASKED        0x80u
#define LENGTH_MASK   0x7Fu
#define LENGTH_16     126u
#define LENGTH_64     127u

static const char GUID[] = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
static const char KEY_HEADER[] = "sec-websocket-key:";
static const char REQUEST_END[] = "\r\n\r\n";

static uint32_t rotate(uint32_t value, unsigned bits)
{
    return (value << bits) | (value >> (32u - bits));
}

/* Mixes one 64-byte block into the SHA-1 state. */
static void sha1_block(uint32_t state[5], const uint8_t block[SHA1_BLOCK])
{
    uint32_t w[80];
    uint32_t a = state[0];
    uint32_t b = state[1];
    uint32_t c = state[2];
    uint32_t d = state[3];
    uint32_t e = state[4];

    for (int i = 0; i < 16; i++) {
        w[i] = ((uint32_t)block[i * 4] << 24) |
               ((uint32_t)block[i * 4 + 1] << 16) |
               ((uint32_t)block[i * 4 + 2] << 8) | (uint32_t)block[i * 4 + 3];
    }
    for (int i = 16; i < 80; i++) {
        w[i] = rotate(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    }
    for (int i = 0; i < 80; i++) {
        uint32_t f = b ^ c ^ d;
        uint32_t k = (i < 40) ? 0x6ED9EBA1u : 0xCA62C1D6u;
        uint32_t next = 0;

        if (i < 20) {
            f = (b & c) | (~b & d);
            k = 0x5A827999u;
        } else if (i >= 40 && i < 60) {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8F1BBCDCu;
        }
        next = rotate(a, 5) + f + e + k + w[i];
        e = d;
        d = c;
        c = rotate(b, 30);
        b = a;
        a = next;
    }
    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
}

/* SHA-1 of a short message (the handshake only hashes about 60 bytes). */
static void sha1(const uint8_t *message, size_t size, uint8_t digest[SHA1_SIZE])
{
    uint32_t state[5] = {0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u,
                         0xC3D2E1F0u};
    uint8_t padded[SHA1_BLOCK * 2] = {0};
    size_t total = (size + 9 <= SHA1_BLOCK) ? SHA1_BLOCK : SHA1_BLOCK * 2;
    uint64_t bits = (uint64_t)size * 8u;

    if (size + 9 > sizeof(padded)) {
        memset(digest, 0, SHA1_SIZE); /* Never happens: see websocket_key. */
        return;
    }
    memcpy(padded, message, size);
    padded[size] = 0x80u;
    for (int i = 0; i < 8; i++) {
        padded[total - 1 - (size_t)i] = (uint8_t)(bits >> (8 * i));
    }
    for (size_t offset = 0; offset < total; offset += SHA1_BLOCK) {
        sha1_block(state, padded + offset);
    }
    for (int i = 0; i < SHA1_SIZE; i++) {
        digest[i] = (uint8_t)(state[i / 4] >> (24 - 8 * (i % 4)));
    }
}

/* Base64 of the 20-byte digest: always 28 characters. */
static void base64_digest(const uint8_t digest[SHA1_SIZE],
                          char text[ACCEPT_SIZE])
{
    static const char ALPHABET[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                                   "abcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t used = 0;

    for (int i = 0; i < SHA1_SIZE; i += 3) {
        uint32_t group = (uint32_t)digest[i] << 16;
        int bytes = (SHA1_SIZE - i >= 3) ? 3 : SHA1_SIZE - i;

        if (bytes > 1) {
            group |= (uint32_t)digest[i + 1] << 8;
        }
        if (bytes > 2) {
            group |= (uint32_t)digest[i + 2];
        }
        text[used++] = ALPHABET[(group >> 18) & 63u];
        text[used++] = ALPHABET[(group >> 12) & 63u];
        text[used++] = (bytes > 1) ? ALPHABET[(group >> 6) & 63u] : '=';
        text[used++] = (bytes > 2) ? ALPHABET[group & 63u] : '=';
    }
    text[used] = '\0';
}

bool websocket_is_request(const uint8_t *bytes, size_t size)
{
    return size >= 4 && memcmp(bytes, "GET ", 4) == 0;
}

/* Position of `needle` in the request, ignoring case; `size` if absent. */
static size_t find(const uint8_t *request, size_t size, const char *needle)
{
    size_t length = strlen(needle);

    for (size_t start = 0; start + length <= size; start++) {
        size_t matched = 0;

        while (matched < length &&
               tolower(request[start + matched]) == needle[matched]) {
            matched++;
        }
        if (matched == length) {
            return start;
        }
    }
    return size;
}

/* Copies the client's key out of the request; false if there is none. */
static bool websocket_key(const uint8_t *request, size_t size,
                          char key[KEY_MAX])
{
    size_t position = find(request, size, KEY_HEADER);
    size_t used = 0;

    if (position == size) {
        return false;
    }
    position += sizeof(KEY_HEADER) - 1;
    while (position < size && request[position] == ' ') {
        position++;
    }
    while (position < size && request[position] > ' ' &&
           request[position] < 127 && used + 1 < KEY_MAX) {
        key[used++] = (char)request[position++];
    }
    key[used] = '\0';
    return used > 0 && position < size && request[position] <= ' ';
}

websocket_result_t websocket_handshake(const uint8_t *request, size_t size,
                                       char response[WEBSOCKET_RESPONSE_MAX],
                                       size_t *consumed)
{
    size_t end = find(request, size, REQUEST_END);
    char key[KEY_MAX];
    char source[KEY_MAX + sizeof(GUID)];
    uint8_t digest[SHA1_SIZE];
    char accept[ACCEPT_SIZE];

    if (end == size) {
        return WEBSOCKET_INCOMPLETE;
    }
    if (!websocket_is_request(request, size) ||
        !websocket_key(request, end + 2, key)) {
        return WEBSOCKET_REJECTED;
    }
    snprintf(source, sizeof(source), "%s%s", key, GUID);
    sha1((const uint8_t *)source, strlen(source), digest);
    base64_digest(digest, accept);
    snprintf(response, WEBSOCKET_RESPONSE_MAX,
             "HTTP/1.1 101 Switching Protocols\r\n"
             "Upgrade: websocket\r\n"
             "Connection: Upgrade\r\n"
             "Sec-WebSocket-Accept: %s\r\n\r\n",
             accept);
    *consumed = end + sizeof(REQUEST_END) - 1;
    return WEBSOCKET_ACCEPTED;
}

size_t websocket_header(uint8_t header[WEBSOCKET_MAX_HEADER], size_t size)
{
    size_t used = 0;

    header[used++] = FINAL_FRAME | OPCODE_BINARY;
    if (size < LENGTH_16) {
        header[used++] = (uint8_t)size;
    } else if (size <= UINT16_MAX) {
        header[used++] = LENGTH_16;
        header[used++] = (uint8_t)(size >> 8);
        header[used++] = (uint8_t)(size & 0xFFu);
    } else {
        header[used++] = LENGTH_64;
        for (int i = 7; i >= 0; i--) {
            header[used++] = (uint8_t)((uint64_t)size >> (8 * i));
        }
    }
    return used;
}

/* Size of the header being received, as far as its first bytes tell. */
static size_t header_size(const websocket_decoder_t *decoder)
{
    unsigned length = 0;

    if (decoder->header_used < 2) {
        return 2;
    }
    length = decoder->header[1] & LENGTH_MASK;
    if (length == LENGTH_16) {
        return 2 + 2 + 4;
    }
    return (length == LENGTH_64) ? 2 + 8 + 4 : 2 + 4;
}

/* The whole header has arrived: reads the length of the payload. */
static void begin_payload(websocket_decoder_t *decoder)
{
    const uint8_t *header = decoder->header;
    unsigned length = header[1] & LENGTH_MASK;
    size_t extra = (length == LENGTH_16) ? 2 : (length == LENGTH_64) ? 8 : 0;

    decoder->remaining = (extra == 0) ? length : 0;
    for (size_t i = 0; i < extra; i++) {
        decoder->remaining = (decoder->remaining << 8) | header[2 + i];
    }
    decoder->offset = 0;
    decoder->in_payload = true;
    if (!(header[1] & MASKED) || (header[0] & OPCODE_MASK) == OPCODE_CLOSE) {
        decoder->closed = true; /* Browsers always mask their frames. */
    }
}

/* Unmasks payload bytes; control frames (ping, pong) are skipped. */
static size_t decode_payload(websocket_decoder_t *decoder, const uint8_t *input,
                             size_t size, uint8_t *output, size_t capacity,
                             size_t *written)
{
    const uint8_t *mask = decoder->header + decoder->header_used - 4;
    bool is_data = (decoder->header[0] & OPCODE_MASK) <= OPCODE_BINARY;
    size_t count = size;

    if (count > decoder->remaining) {
        count = (size_t)decoder->remaining;
    }
    if (is_data && count > capacity - *written) {
        count = capacity - *written;
    }
    for (size_t i = 0; is_data && i < count; i++) {
        output[*written + i] = input[i] ^ mask[(decoder->offset + i) % 4];
    }
    if (is_data) {
        *written += count;
    }
    decoder->offset += count;
    decoder->remaining -= count;
    return count;
}

size_t websocket_decode(websocket_decoder_t *decoder, const uint8_t *input,
                        size_t size, uint8_t *output, size_t capacity,
                        size_t *written)
{
    size_t used = 0;

    *written = 0;
    while (used < size && !decoder->closed) {
        if (decoder->in_payload) {
            size_t count = decode_payload(decoder, input + used, size - used,
                                          output, capacity, written);

            used += count;
            if (decoder->remaining == 0) {
                decoder->in_payload = false;
                decoder->header_used = 0;
            } else if (count == 0) {
                break; /* The output is full. */
            }
        } else {
            decoder->header[decoder->header_used++] = input[used++];
            if (decoder->header_used == header_size(decoder)) {
                begin_payload(decoder);
            }
        }
    }
    return used;
}
