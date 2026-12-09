/*
 * tls.h - Server side of TLS, so that HTTPS pages can join (wss://).
 *
 * A page served over HTTPS may only open encrypted WebSockets. Hosts and
 * the score server therefore answer TLS on their usual port when they are
 * given a certificate. The session works on memory buffers: the caller
 * moves the encrypted bytes between it and the socket, which keeps every
 * socket non-blocking.
 */
#ifndef SS_TLS_H
#define SS_TLS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct tls_context tls_context_t; /* A certificate and its key. */
typedef struct tls_session tls_session_t; /* One encrypted connection. */

/* Loads a PEM certificate chain and private key; NULL on failure. */
tls_context_t *tls_context_create(const char *certificate_path,
                                  const char *key_path);
void tls_context_destroy(tls_context_t *context);

/* True if the first bytes of a connection start a TLS handshake. */
bool tls_is_hello(const uint8_t *bytes, size_t size);

/* Starts answering one peer; NULL on failure. */
tls_session_t *tls_session_create(tls_context_t *context);
void tls_session_destroy(tls_session_t *session);

/* True after a fatal error or once the peer has closed the session. */
bool tls_has_failed(const tls_session_t *session);

/* Encrypted bytes received and not processed yet. */
size_t tls_backlog(const tls_session_t *session);

/* Hands over encrypted bytes received from the peer. */
void tls_feed(tls_session_t *session, const uint8_t *bytes, size_t size);

/* Decrypts into `bytes`; returns how many bytes were produced. */
size_t tls_read(tls_session_t *session, uint8_t *bytes, size_t capacity);

/* Encrypts `bytes`; returns how many were taken (0 while greeting). */
size_t tls_write(tls_session_t *session, const uint8_t *bytes, size_t size);

/* Collects encrypted bytes to send to the peer; returns how many. */
size_t tls_drain(tls_session_t *session, uint8_t *bytes, size_t capacity);

#endif /* SS_TLS_H */
