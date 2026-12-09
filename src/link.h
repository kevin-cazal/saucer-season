/*
 * link.h - Connection to another program, carrying framed messages.
 *
 * Each message is sent as [payload size: u16][type: u8][payload]. Sockets
 * never block: outgoing bytes wait in `outbox`, incoming ones are gathered
 * in `inbox` until a message is complete. Any error marks the link as
 * broken and the caller is expected to close it.
 *
 * The listening side accepts plain TCP peers (native games) as well as
 * WebSocket peers (browser games), encrypted or not when it has a
 * certificate (pages served over HTTPS): the first bytes tell which.
 */
#ifndef SS_LINK_H
#define SS_LINK_H

#include "tls.h"
#include "websocket.h"

#include <SFML/Network.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define LINK_MAX_PAYLOAD 32768
#define LINK_INBOX_SIZE  65536
#define LINK_OUTBOX_SIZE 131072
#define LINK_RAW_SIZE    8192
#define LINK_WIRE_SIZE   16384

typedef enum {
    LINK_CLOSED,
    LINK_LISTENING,  /* Waiting for a peer. */
    LINK_SNIFFING,   /* A peer arrived; is it a native or a browser game? */
    LINK_CONNECTING, /* Reaching out to a peer. */
    LINK_OPEN,
} link_state_t;

typedef struct {
    sfTcpListener *listener; /* Waiting for a peer, or NULL. */
    sfTcpSocket *socket;     /* The peer, or NULL. */
    link_state_t state;
    float patience; /* Seconds left to finish connecting or sniffing. */
    bool websocket; /* The peer is a browser. */
    tls_context_t *certificate;   /* Borrowed; NULL = no encrypted peers. */
    tls_session_t *tls;           /* Encryption of this peer, or NULL. */
    uint8_t wire[LINK_WIRE_SIZE]; /* Encrypted bytes waiting to be sent. */
    size_t wire_used;
    websocket_decoder_t decoder;
    uint8_t raw[LINK_RAW_SIZE]; /* Bytes not decoded yet (WebSocket only). */
    size_t raw_used;
    uint8_t inbox[LINK_INBOX_SIZE];
    size_t inbox_used;
    size_t inbox_read; /* Start of the first message not handed out yet. */
    uint8_t outbox[LINK_OUTBOX_SIZE];
    size_t outbox_used;
    bool broken;
} link_t;

/*
 * Starts waiting for a peer on `port`; false if the port is unavailable.
 * `certificate` may be NULL; it must outlive the link.
 */
bool link_listen(link_t *link, unsigned short port, tls_context_t *certificate);

/* Takes over a peer accepted elsewhere (servers with several clients). */
void link_adopt(link_t *link, sfTcpSocket *peer, tls_context_t *certificate);

/* Starts connecting to `address`; false if it cannot even be attempted. */
bool link_connect(link_t *link, const char *address, unsigned short port);
void link_close(link_t *link);

/*
 * Moves the link forward: accepts or reaches the peer, receives what has
 * arrived and sends what is waiting. Call once per frame; it invalidates
 * the payload pointers handed out earlier.
 */
void link_update(link_t *link, float dt);

/* True once messages can be exchanged with the peer. */
bool link_is_open(const link_t *link);

/* True when the connection failed or was lost. */
bool link_is_broken(const link_t *link);

/* Bytes still waiting to be sent. */
size_t link_backlog(const link_t *link);

/* Queues a message; a full outbox breaks the link. */
void link_send(link_t *link, uint8_t type, const uint8_t *payload, size_t size);

/*
 * Hands out the next complete message; false when there is none. The
 * payload stays valid until the next link_update().
 */
bool link_next(link_t *link, uint8_t *type, const uint8_t **payload,
               size_t *size);

#endif /* SS_LINK_H */
