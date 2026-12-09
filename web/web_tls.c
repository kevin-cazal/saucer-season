/*
 * web_tls.c - Browser stand-in for src/tls.c.
 *
 * TLS is only needed by the listening side, and a browser cannot listen:
 * the browser encrypts its own connections (see web_network.c). Loading a
 * certificate therefore always fails and no session is ever created.
 */
#include "../src/tls.h"

tls_context_t *tls_context_create(const char *certificate_path,
                                  const char *key_path)
{
    (void)certificate_path;
    (void)key_path;
    return NULL;
}

void tls_context_destroy(tls_context_t *context)
{
    (void)context;
}

bool tls_is_hello(const uint8_t *bytes, size_t size)
{
    (void)bytes;
    (void)size;
    return false;
}

tls_session_t *tls_session_create(tls_context_t *context)
{
    (void)context;
    return NULL;
}

void tls_session_destroy(tls_session_t *session)
{
    (void)session;
}

bool tls_has_failed(const tls_session_t *session)
{
    (void)session;
    return true;
}

size_t tls_backlog(const tls_session_t *session)
{
    (void)session;
    return 0;
}

void tls_feed(tls_session_t *session, const uint8_t *bytes, size_t size)
{
    (void)session;
    (void)bytes;
    (void)size;
}

size_t tls_read(tls_session_t *session, uint8_t *bytes, size_t capacity)
{
    (void)session;
    (void)bytes;
    (void)capacity;
    return 0;
}

size_t tls_write(tls_session_t *session, const uint8_t *bytes, size_t size)
{
    (void)session;
    (void)bytes;
    (void)size;
    return 0;
}

size_t tls_drain(tls_session_t *session, uint8_t *bytes, size_t capacity)
{
    (void)session;
    (void)bytes;
    (void)capacity;
    return 0;
}
