/*
 * tls.c - Server side of TLS, so that HTTPS pages can join (wss://).
 */
#include "tls.h"

#include <limits.h>
#include <openssl/err.h>
#include <openssl/ssl.h>
#include <stdlib.h>

#define RECORD_HANDSHAKE 0x16
#define VERSION_MAJOR    0x03

struct tls_context {
    SSL_CTX *library;
};

struct tls_session {
    SSL *ssl;
    BIO *incoming; /* Encrypted bytes from the peer; owned by `ssl`. */
    BIO *outgoing; /* Encrypted bytes for the peer; owned by `ssl`. */
    bool failed;
};

tls_context_t *tls_context_create(const char *certificate_path,
                                  const char *key_path)
{
    tls_context_t *context = calloc(1, sizeof(*context));

    if (context == NULL) {
        return NULL;
    }
    context->library = SSL_CTX_new(TLS_server_method());
    if (context->library == NULL ||
        SSL_CTX_set_min_proto_version(context->library, TLS1_2_VERSION) != 1 ||
        SSL_CTX_use_certificate_chain_file(context->library,
                                           certificate_path) != 1 ||
        SSL_CTX_use_PrivateKey_file(context->library, key_path,
                                    SSL_FILETYPE_PEM) != 1 ||
        SSL_CTX_check_private_key(context->library) != 1) {
        tls_context_destroy(context);
        return NULL;
    }
    return context;
}

void tls_context_destroy(tls_context_t *context)
{
    if (context != NULL) {
        SSL_CTX_free(context->library); /* NULL is accepted. */
        free(context);
    }
}

bool tls_is_hello(const uint8_t *bytes, size_t size)
{
    return size >= 2 && bytes[0] == RECORD_HANDSHAKE &&
           bytes[1] == VERSION_MAJOR;
}

tls_session_t *tls_session_create(tls_context_t *context)
{
    tls_session_t *session = calloc(1, sizeof(*session));

    if (session == NULL) {
        return NULL;
    }
    session->ssl = SSL_new(context->library);
    session->incoming = BIO_new(BIO_s_mem());
    session->outgoing = BIO_new(BIO_s_mem());
    if (session->ssl == NULL || session->incoming == NULL ||
        session->outgoing == NULL) {
        BIO_free(session->incoming); /* NULL is accepted. */
        BIO_free(session->outgoing);
        SSL_free(session->ssl);
        free(session);
        return NULL;
    }
    SSL_set_bio(session->ssl, session->incoming, session->outgoing);
    SSL_set_accept_state(session->ssl);
    return session;
}

void tls_session_destroy(tls_session_t *session)
{
    if (session != NULL) {
        SSL_free(session->ssl); /* Frees both buffers as well. */
        free(session);
    }
}

bool tls_has_failed(const tls_session_t *session)
{
    return session->failed;
}

size_t tls_backlog(const tls_session_t *session)
{
    return BIO_ctrl_pending(session->incoming);
}

/* Keeps going after "need more bytes"; anything else ends the session. */
static void check(tls_session_t *session, int result)
{
    int error = SSL_get_error(session->ssl, result);

    if (error != SSL_ERROR_WANT_READ && error != SSL_ERROR_WANT_WRITE) {
        session->failed = true;
    }
    ERR_clear_error();
}

static int clamp_size(size_t size)
{
    return (size > INT_MAX) ? INT_MAX : (int)size;
}

void tls_feed(tls_session_t *session, const uint8_t *bytes, size_t size)
{
    if (size > 0 && !session->failed &&
        BIO_write(session->incoming, bytes, clamp_size(size)) !=
            clamp_size(size)) {
        session->failed = true;
    }
}

size_t tls_read(tls_session_t *session, uint8_t *bytes, size_t capacity)
{
    int count = 0;

    if (session->failed || capacity == 0) {
        return 0;
    }
    count = SSL_read(session->ssl, bytes, clamp_size(capacity));
    if (count <= 0) {
        check(session, count); /* Also moves the handshake forward. */
        return 0;
    }
    return (size_t)count;
}

size_t tls_write(tls_session_t *session, const uint8_t *bytes, size_t size)
{
    int count = 0;

    if (session->failed || size == 0 || !SSL_is_init_finished(session->ssl)) {
        return 0;
    }
    count = SSL_write(session->ssl, bytes, clamp_size(size));
    if (count <= 0) {
        check(session, count);
        return 0;
    }
    return (size_t)count;
}

size_t tls_drain(tls_session_t *session, uint8_t *bytes, size_t capacity)
{
    int count = 0;

    if (capacity == 0 || BIO_ctrl_pending(session->outgoing) == 0) {
        return 0;
    }
    count = BIO_read(session->outgoing, bytes, clamp_size(capacity));
    return (count > 0) ? (size_t)count : 0;
}
