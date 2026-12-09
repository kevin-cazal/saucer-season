/*
 * web_network.c - Browser port of CSFML: TCP sockets over WebSockets.
 *
 * A "TCP socket" is a WebSocket carrying binary messages; the native side
 * (src/link.c, src/websocket.c) accepts both kinds of peers.
 */
#include "csfml_web.h"

#include <emscripten/emscripten.h>
#include <emscripten/websocket.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INBOX_SIZE         262144
#define URL_LENGTH         (SF_ADDRESS_LENGTH + 24)
#define SECURE_PAGE_SCRIPT "location.protocol === 'https:' ? 1 : 0"

struct sfTcpSocket {
    EMSCRIPTEN_WEBSOCKET_T handle; /* 0 when not connected. */
    unsigned short port;
    sfBool open;
    sfBool failed;
    uint8_t inbox[INBOX_SIZE];
    size_t inbox_used;
};

struct sfTcpListener {
    int unused;
};

const sfIpAddress sfIpAddress_Any = {"0.0.0.0"};

sfIpAddress sfIpAddress_fromString(const char *address)
{
    sfIpAddress ip;

    snprintf(ip.address, sizeof(ip.address), "%s", address);
    return ip;
}

sfUint32 sfIpAddress_toInteger(sfIpAddress address)
{
    return (address.address[0] != '\0') ? 1u : 0u; /* The browser resolves. */
}

static EM_BOOL on_open(int type, const EmscriptenWebSocketOpenEvent *e,
                       void *user)
{
    sfTcpSocket *socket = user;

    (void)type;
    (void)e;
    socket->open = sfTrue;
    return EM_TRUE;
}

static EM_BOOL on_message(int type, const EmscriptenWebSocketMessageEvent *e,
                          void *user)
{
    sfTcpSocket *socket = user;

    (void)type;
    if (e->isText || e->numBytes > INBOX_SIZE - socket->inbox_used) {
        socket->failed = sfTrue; /* Not our protocol, or far too much. */
        return EM_TRUE;
    }
    memcpy(socket->inbox + socket->inbox_used, e->data, e->numBytes);
    socket->inbox_used += e->numBytes;
    return EM_TRUE;
}

static EM_BOOL on_error(int type, const EmscriptenWebSocketErrorEvent *e,
                        void *user)
{
    sfTcpSocket *socket = user;

    (void)type;
    (void)e;
    socket->failed = sfTrue;
    return EM_TRUE;
}

static EM_BOOL on_close(int type, const EmscriptenWebSocketCloseEvent *e,
                        void *user)
{
    sfTcpSocket *socket = user;

    (void)type;
    (void)e;
    socket->failed = sfTrue;
    return EM_TRUE;
}

sfTcpSocket *sfTcpSocket_create(void)
{
    return calloc(1, sizeof(sfTcpSocket));
}

void sfTcpSocket_destroy(sfTcpSocket *socket)
{
    if (socket != NULL) {
        sfTcpSocket_disconnect(socket);
        free(socket);
    }
}

void sfTcpSocket_setBlocking(sfTcpSocket *socket, sfBool blocking)
{
    (void)socket;
    (void)blocking; /* Nothing ever blocks in a browser. */
}

sfSocketStatus sfTcpSocket_connect(sfTcpSocket *socket, sfIpAddress host,
                                   unsigned short port, sfTime timeout)
{
    EmscriptenWebSocketCreateAttributes attributes;
    char url[URL_LENGTH];

    (void)timeout;
    sfTcpSocket_disconnect(socket);
    /* A page served over HTTPS may only open encrypted WebSockets. */
    snprintf(url, sizeof(url), "%s://%s:%u",
             emscripten_run_script_int(SECURE_PAGE_SCRIPT) ? "wss" : "ws",
             host.address, (unsigned)port);
    emscripten_websocket_init_create_attributes(&attributes);
    attributes.url = url;
    socket->handle = emscripten_websocket_new(&attributes);
    if (socket->handle <= 0) {
        socket->handle = 0;
        return sfSocketError;
    }
    socket->port = port;
    emscripten_websocket_set_onopen_callback(socket->handle, socket, on_open);
    emscripten_websocket_set_onmessage_callback(socket->handle, socket,
                                                on_message);
    emscripten_websocket_set_onerror_callback(socket->handle, socket, on_error);
    emscripten_websocket_set_onclose_callback(socket->handle, socket, on_close);
    return sfSocketNotReady; /* The connection completes later. */
}

void sfTcpSocket_disconnect(sfTcpSocket *socket)
{
    if (socket->handle > 0) {
        emscripten_websocket_close(socket->handle, 1000, "bye");
        emscripten_websocket_delete(socket->handle); /* Drops callbacks. */
    }
    socket->handle = 0;
    socket->open = sfFalse;
    socket->failed = sfFalse;
    socket->inbox_used = 0;
}

unsigned short sfTcpSocket_getRemotePort(const sfTcpSocket *socket)
{
    return socket->open ? socket->port : 0;
}

sfSocketStatus sfTcpSocket_sendPartial(sfTcpSocket *socket, const void *data,
                                       size_t size, size_t *sent)
{
    /* The WebSocket API wants a mutable pointer but only reads from it. */
    void *bytes = (void *)(uintptr_t)data;

    *sent = 0;
    if (socket->failed || socket->handle <= 0) {
        return sfSocketDisconnected;
    }
    if (!socket->open) {
        return sfSocketNotReady;
    }
    if (emscripten_websocket_send_binary(socket->handle, bytes,
                                         (uint32_t)size) !=
        EMSCRIPTEN_RESULT_SUCCESS) {
        return sfSocketError;
    }
    *sent = size;
    return sfSocketDone;
}

sfSocketStatus sfTcpSocket_receive(sfTcpSocket *socket, void *data, size_t size,
                                   size_t *received)
{
    size_t count = (size < socket->inbox_used) ? size : socket->inbox_used;

    *received = count;
    if (count == 0) {
        return (socket->failed || socket->handle <= 0) ? sfSocketDisconnected
                                                       : sfSocketNotReady;
    }
    memcpy(data, socket->inbox, count);
    memmove(socket->inbox, socket->inbox + count, socket->inbox_used - count);
    socket->inbox_used -= count;
    return sfSocketDone;
}

sfTcpListener *sfTcpListener_create(void)
{
    return calloc(1, sizeof(sfTcpListener));
}

void sfTcpListener_destroy(sfTcpListener *listener)
{
    free(listener);
}

void sfTcpListener_setBlocking(sfTcpListener *listener, sfBool blocking)
{
    (void)listener;
    (void)blocking;
}

sfSocketStatus sfTcpListener_listen(sfTcpListener *listener,
                                    unsigned short port, sfIpAddress address)
{
    (void)listener;
    (void)port;
    (void)address;
    return sfSocketError;
}

sfSocketStatus sfTcpListener_accept(sfTcpListener *listener,
                                    sfTcpSocket **connected)
{
    (void)listener;
    *connected = NULL;
    return sfSocketNotReady;
}
