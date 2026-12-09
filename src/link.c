/*
 * link.c - Connection to another program, carrying framed messages.
 */
#include "link.h"

#include <string.h>

#define HEADER_SIZE       3
#define CONNECT_TIMEOUT   5.0f
#define SNIFF_TIMEOUT     5.0f
#define SNIFF_SIZE        4 /* Bytes needed to tell HTTP from a game message. */
#define TLS_CHUNK         4096
#define TLS_BACKLOG_LIMIT 65536 /* Encrypted bytes held before decoding. */

bool link_listen(link_t *link, unsigned short port, tls_context_t *certificate)
{
    link_close(link);
    link->listener = sfTcpListener_create();
    if (link->listener == NULL) {
        return false;
    }
    sfTcpListener_setBlocking(link->listener, sfFalse);
    if (sfTcpListener_listen(link->listener, port, sfIpAddress_Any) !=
        sfSocketDone) {
        link_close(link);
        return false;
    }
    link->certificate = certificate;
    link->state = LINK_LISTENING;
    return true;
}

void link_adopt(link_t *link, sfTcpSocket *peer, tls_context_t *certificate)
{
    link_close(link);
    link->socket = peer;
    sfTcpSocket_setBlocking(link->socket, sfFalse);
    link->certificate = certificate;
    link->state = LINK_SNIFFING;
    link->patience = SNIFF_TIMEOUT;
    memset(&link->decoder, 0, sizeof(link->decoder));
}

bool link_connect(link_t *link, const char *address, unsigned short port)
{
    sfIpAddress ip = sfIpAddress_fromString(address);
    sfSocketStatus status = sfSocketError;

    link_close(link);
    if (sfIpAddress_toInteger(ip) == 0) {
        return false; /* Unknown host or malformed address. */
    }
    link->socket = sfTcpSocket_create();
    if (link->socket == NULL) {
        return false;
    }
    sfTcpSocket_setBlocking(link->socket, sfFalse);
    status = sfTcpSocket_connect(link->socket, ip, port, sfTime_Zero);
    if (status != sfSocketDone && status != sfSocketNotReady) {
        link_close(link);
        return false;
    }
    link->state = LINK_CONNECTING;
    link->patience = CONNECT_TIMEOUT;
    return true;
}

void link_close(link_t *link)
{
    if (link->listener != NULL) {
        sfTcpListener_destroy(link->listener);
    }
    if (link->socket != NULL) {
        sfTcpSocket_disconnect(link->socket);
        sfTcpSocket_destroy(link->socket);
    }
    tls_session_destroy(link->tls); /* NULL is accepted. */
    link->listener = NULL;
    link->socket = NULL;
    link->certificate = NULL;
    link->tls = NULL;
    link->wire_used = 0;
    link->state = LINK_CLOSED;
    link->websocket = false;
    link->raw_used = 0;
    link->inbox_used = 0;
    link->inbox_read = 0;
    link->outbox_used = 0;
    link->broken = false;
}

bool link_is_open(const link_t *link)
{
    return link->state == LINK_OPEN && !link->broken;
}

bool link_is_broken(const link_t *link)
{
    return link->broken;
}

size_t link_backlog(const link_t *link)
{
    return link->outbox_used;
}

/* Appends raw bytes to the outbox; a full outbox breaks the link. */
static void queue(link_t *link, const uint8_t *bytes, size_t size)
{
    if (size > LINK_OUTBOX_SIZE - link->outbox_used) {
        link->broken = true; /* The peer stopped reading. */
        return;
    }
    if (size > 0) {
        memcpy(link->outbox + link->outbox_used, bytes, size);
        link->outbox_used += size;
    }
}

void link_send(link_t *link, uint8_t type, const uint8_t *payload, size_t size)
{
    uint8_t header[WEBSOCKET_MAX_HEADER + HEADER_SIZE];
    size_t used = 0;

    if (!link_is_open(link)) {
        return;
    }
    if (size > LINK_MAX_PAYLOAD) {
        link->broken = true;
        return;
    }
    if (link->websocket) { /* One WebSocket frame per message. */
        used = websocket_header(header, size + HEADER_SIZE);
    }
    header[used++] = (uint8_t)(size & 0xFFu);
    header[used++] = (uint8_t)(size >> 8);
    header[used++] = type;
    if (used + size > LINK_OUTBOX_SIZE - link->outbox_used) {
        link->broken = true; /* Never queue half a message. */
        return;
    }
    queue(link, header, used);
    queue(link, payload, size);
}

/* Sends the start of `bytes` and keeps what the socket did not take. */
static void send_some(link_t *link, uint8_t *bytes, size_t *used)
{
    size_t sent = 0;
    sfSocketStatus status = sfSocketDone;

    if (link->broken || *used == 0) {
        return;
    }
    status = sfTcpSocket_sendPartial(link->socket, bytes, *used, &sent);
    if (status == sfSocketDisconnected || status == sfSocketError ||
        sent > *used) {
        link->broken = true;
        return;
    }
    memmove(bytes, bytes + sent, *used - sent);
    *used -= sent;
}

/* Encrypted peer: the outbox goes through TLS, then onto the wire. */
static void flush_encrypted(link_t *link)
{
    size_t queued = 0;

    if (link->wire_used == 0) { /* Never encrypt faster than we send. */
        size_t taken = tls_write(link->tls, link->outbox, link->outbox_used);

        memmove(link->outbox, link->outbox + taken, link->outbox_used - taken);
        link->outbox_used -= taken;
    }
    do {
        if (link->wire_used == 0) {
            link->wire_used = tls_drain(link->tls, link->wire, LINK_WIRE_SIZE);
        }
        queued = link->wire_used;
        send_some(link, link->wire, &link->wire_used);
    } while (queued > 0 && link->wire_used == 0 && !link->broken);
}

/* Sends as much of the outbox as the socket accepts. */
static void flush(link_t *link)
{
    if (link->tls != NULL) {
        flush_encrypted(link);
    } else {
        send_some(link, link->outbox, &link->outbox_used);
    }
}

/* Receives up to `room` bytes from the socket; 0 when none or broken.
 */
static size_t receive_socket(link_t *link, uint8_t *bytes, size_t room)
{
    size_t received = 0;
    sfSocketStatus status = sfSocketDone;

    if (room == 0 || link->broken) {
        return 0;
    }
    status = sfTcpSocket_receive(link->socket, bytes, room, &received);
    if (status == sfSocketDisconnected || status == sfSocketError ||
        received > room) {
        link->broken = true;
        return 0;
    }
    return received;
}

/* Receives up to `room` bytes of the peer's data, decrypted if needed.
 */
static size_t receive(link_t *link, uint8_t *bytes, size_t room)
{
    uint8_t chunk[TLS_CHUNK];
    size_t received = 0;

    if (link->tls == NULL) {
        return receive_socket(link, bytes, room);
    }
    do {
        received = (tls_backlog(link->tls) < TLS_BACKLOG_LIMIT)
                       ? receive_socket(link, chunk, sizeof(chunk))
                       : 0;
        tls_feed(link->tls, chunk, received);
    } while (received > 0);
    received = link->broken ? 0 : tls_read(link->tls, bytes, room);
    if (tls_has_failed(link->tls)) {
        link->broken = true;
    }
    return received;
}

/* Turns the WebSocket frames gathered in `raw` into inbox bytes. */
static void decode_raw(link_t *link)
{
    size_t written = 0;
    size_t used =
        websocket_decode(&link->decoder, link->raw, link->raw_used,
                         link->inbox + link->inbox_used,
                         LINK_INBOX_SIZE - link->inbox_used, &written);

    link->inbox_used += written;
    memmove(link->raw, link->raw + used, link->raw_used - used);
    link->raw_used -= used;
    if (link->decoder.closed) {
        link->broken = true;
    }
}

/* Forgets the messages already handed out. */
static void compact(link_t *link)
{
    memmove(link->inbox, link->inbox + link->inbox_read,
            link->inbox_used - link->inbox_read);
    link->inbox_used -= link->inbox_read;
    link->inbox_read = 0;
}

/* Receives whatever has arrived into the inbox. */
static void pump(link_t *link)
{
    size_t received = 0;

    do {
        if (link->websocket) {
            received = receive(link, link->raw + link->raw_used,
                               LINK_RAW_SIZE - link->raw_used);
            link->raw_used += received;
            decode_raw(link);
        } else {
            received = receive(link, link->inbox + link->inbox_used,
                               LINK_INBOX_SIZE - link->inbox_used);
            link->inbox_used += received;
        }
    } while (received > 0 && !link->broken);
}

/* Answers a browser's upgrade request once it has fully arrived. */
static void answer_handshake(link_t *link)
{
    char response[WEBSOCKET_RESPONSE_MAX];
    size_t consumed = 0;
    websocket_result_t result =
        websocket_handshake(link->raw, link->raw_used, response, &consumed);

    if (result == WEBSOCKET_REJECTED ||
        (result == WEBSOCKET_INCOMPLETE && link->raw_used == LINK_RAW_SIZE)) {
        link->broken = true;
        return;
    }
    if (result == WEBSOCKET_INCOMPLETE) {
        return;
    }
    queue(link, (const uint8_t *)response, strlen(response));
    memmove(link->raw, link->raw + consumed, link->raw_used - consumed);
    link->raw_used -= consumed;
    link->websocket = true;
    link->state = LINK_OPEN;
}

/* The peer wants encryption: possible only with a certificate. */
static void begin_tls(link_t *link)
{
    if (link->certificate != NULL) {
        link->tls = tls_session_create(link->certificate);
    }
    if (link->tls == NULL) {
        link->broken = true;
        return;
    }
    tls_feed(link->tls, link->raw, link->raw_used);
    link->raw_used = 0;
}

/* Reads the first bytes of a new peer to learn what kind of game it is.
 */
static void sniff(link_t *link, float dt)
{
    link->raw_used += receive(link, link->raw + link->raw_used,
                              LINK_RAW_SIZE - link->raw_used);
    link->patience -= dt;
    if (link->patience <= 0.0f) {
        link->broken = true; /* Connected, then said nothing. */
    }
    if (link->broken || link->raw_used < SNIFF_SIZE) {
        return;
    }
    if (link->tls == NULL && tls_is_hello(link->raw, link->raw_used)) {
        begin_tls(link); /* Then sniff again, inside the encryption. */
        return;
    }
    if (websocket_is_request(link->raw, link->raw_used)) {
        answer_handshake(link);
        return;
    }
    memcpy(link->inbox, link->raw, link->raw_used); /* A native game. */
    link->inbox_used = link->raw_used;
    link->raw_used = 0;
    link->state = LINK_OPEN;
}

static void accept_peer(link_t *link)
{
    sfTcpSocket *peer = NULL;

    if (sfTcpListener_accept(link->listener, &peer) != sfSocketDone ||
        peer == NULL) {
        return;
    }
    sfTcpListener_destroy(link->listener);
    link->listener = NULL;
    link_adopt(link, peer, link->certificate);
}

/* A non-blocking connection is established once the peer has a port. */
static void finish_connecting(link_t *link, float dt)
{
    /* A refused connection shows up as a receive error. */
    link->inbox_used = receive(link, link->inbox, LINK_INBOX_SIZE);
    link->patience -= dt;
    if (link->patience <= 0.0f) {
        link->broken = true;
    } else if (!link->broken && sfTcpSocket_getRemotePort(link->socket) != 0) {
        link->state = LINK_OPEN;
    }
}

void link_update(link_t *link, float dt)
{
    if (link->broken) {
        return;
    }
    switch (link->state) {
    case LINK_LISTENING:
        accept_peer(link);
        break;
    case LINK_SNIFFING:
        sniff(link, dt);
        flush(link);
        break;
    case LINK_CONNECTING:
        finish_connecting(link, dt);
        break;
    case LINK_OPEN:
        compact(link);
        pump(link);
        flush(link);
        break;
    case LINK_CLOSED:
        break;
    }
}

bool link_next(link_t *link, uint8_t *type, const uint8_t **payload,
               size_t *size)
{
    const uint8_t *frame = link->inbox + link->inbox_read;
    size_t available = link->inbox_used - link->inbox_read;
    size_t length = 0;

    if (link->broken || available < HEADER_SIZE) {
        return false;
    }
    length = (size_t)frame[0] | ((size_t)frame[1] << 8);
    if (length > LINK_MAX_PAYLOAD) {
        link->broken = true; /* Not a message this game could have sent. */
        return false;
    }
    if (available < HEADER_SIZE + length) {
        return false;
    }
    *type = frame[2];
    *payload = frame + HEADER_SIZE;
    *size = length;
    link->inbox_read += HEADER_SIZE + length;
    return true;
}
