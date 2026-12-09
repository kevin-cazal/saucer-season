/*
 * websocket.h - Server side of the WebSocket protocol (RFC 6455).
 *
 * Browsers cannot open plain TCP connections, so the WebAssembly build
 * talks to native games and to the score server through WebSockets. This
 * module answers the opening handshake and converts between WebSocket
 * frames and the plain byte stream the rest of the game works with.
 */
#ifndef SS_WEBSOCKET_H
#define SS_WEBSOCKET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define WEBSOCKET_MAX_HEADER   14
#define WEBSOCKET_RESPONSE_MAX 160

typedef enum {
    WEBSOCKET_INCOMPLETE, /* The request has not fully arrived yet. */
    WEBSOCKET_ACCEPTED,
    WEBSOCKET_REJECTED, /* Not a WebSocket upgrade request. */
} websocket_result_t;

/* Decodes the frames a browser sends into their payload bytes. */
typedef struct {
    uint8_t header[WEBSOCKET_MAX_HEADER];
    size_t header_used;
    uint64_t remaining; /* Payload bytes left in the current frame. */
    size_t offset;      /* Payload bytes of the frame already decoded. */
    bool in_payload;
    bool closed; /* The peer said goodbye or broke the protocol. */
} websocket_decoder_t;

/* True if the first bytes of a connection look like an HTTP request. */
bool websocket_is_request(const uint8_t *bytes, size_t size);

/*
 * Parses an upgrade request. Once ACCEPTED, `response` holds the text to
 * send back (NUL-terminated) and `consumed` the size of the request.
 */
websocket_result_t websocket_handshake(const uint8_t *request, size_t size,
                                       char response[WEBSOCKET_RESPONSE_MAX],
                                       size_t *consumed);

/* Writes the header of a binary frame of `size` bytes; returns its size. */
size_t websocket_header(uint8_t header[WEBSOCKET_MAX_HEADER], size_t size);

/*
 * Decodes as much of `input` as fits in `output`. Returns the number of
 * input bytes used and stores the number of payload bytes in `written`.
 */
size_t websocket_decode(websocket_decoder_t *decoder, const uint8_t *input,
                        size_t size, uint8_t *output, size_t capacity,
                        size_t *written);

#endif /* SS_WEBSOCKET_H */
