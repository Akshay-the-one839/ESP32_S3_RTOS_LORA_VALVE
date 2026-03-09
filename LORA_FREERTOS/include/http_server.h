/*
 * =============================================================================
 *  http_server.h  —  Config portal HTTP server start / stop
 * =============================================================================
 */

#ifndef HTTP_SERVER_H
#define HTTP_SERVER_H

#ifdef __cplusplus
extern "C" {
#endif

/** Start HTTP server and register all URI handlers. Safe to call multiple times. */
void config_server_start(void);

/** Stop HTTP server. Safe to call if not running. */
void config_server_stop(void);

#ifdef __cplusplus
}
#endif
#endif /* HTTP_SERVER_H */
