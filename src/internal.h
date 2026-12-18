#ifndef SW_INTERNAL_H
#define SW_INTERNAL_H

#ifndef _WIN32
#    ifndef _XOPEN_SOURCE
#        define _XOPEN_SOURCE 700
#    endif
#    ifndef _POSIX_C_SOURCE
#        define _POSIX_C_SOURCE 200809L
#    endif
#endif

#include "base/array.h"
#include "base/string.h"
#include "base/thread.h"
#include "server.h"

#include <stdarg.h>
#include <stdio.h>

#ifdef _WIN32
#    ifndef WIN32_LEAN_AND_MEAN
#        define WIN32_LEAN_AND_MEAN
#    endif
#    include <winsock2.h>
#    include <ws2tcpip.h>
#    include <windows.h>
typedef SOCKET sw_socket;
#    define SW_INVALID_SOCKET INVALID_SOCKET
#else
#    include <arpa/inet.h>
#    include <fcntl.h>
#    include <netdb.h>
#    include <sys/socket.h>
#    include <sys/types.h>
#    include <unistd.h>
typedef int sw_socket;
#    define SW_INVALID_SOCKET (-1)
#endif

#if defined(SYPHAX_WEB_HAS_TLS)
typedef struct ssl_ctx_st SSL_CTX;
typedef struct ssl_st SSL;
#endif

typedef struct sw_backend sw_backend;
typedef struct sw_listener sw_listener;
typedef struct sw_connection sw_connection;

typedef struct sw_worker sw_worker;

typedef struct {
    f64 due_ms;
    sw_array_id connection_handle;
    u64 generation;
} sw_timer_entry;

typedef struct {
    sw_socket fd;
    sw_listener* listener;
    c8 remote_ip[64];
    u16 remote_port;
    b8 counted;
} sw_pending_connection;

typedef enum {
    SW_SOURCE_LISTENER = 1,
    SW_SOURCE_CONNECTION = 2
} sw_source_kind;

struct sw_listener {
    sw_source_kind source_kind;
    sw_socket fd;
    sw_http_handler handler;
    void* handler_user_data;
    sw_array_id array_handle;
    struct sw_mgr* mgr;
    u16 bound_port;
    b8 tls_enabled;
#if defined(SYPHAX_WEB_HAS_TLS)
    SSL_CTX* tls_ctx;
    i32 tls_handshake_timeout_ms;
#endif
};

struct sw_connection {
    sw_source_kind source_kind;
    sw_socket fd;
    struct sw_mgr* mgr;
    sw_listener* listener;
    void* user_data;
    sw_http_handler handler;
    void* handler_user_data;
    sw_array_id array_handle;
    sw_string_buffer read_buffer;
    sw_string_buffer write_buffer;
    sw_array header_storage;
    sw_array response_headers;
    sw_http_message request;
    b8 request_ready;
    b8 request_dispatched;
    b8 request_started;
    b8 headers_complete;
    b8 response_started;
    b8 close_after_write;
    b8 must_close;
    b8 write_shutdown;
    b8 counted;
    FILE* file_stream;
    sz file_remaining;
    sz parsed_request_bytes;
    sz handled_requests;
    u64 timer_generation;
    f64 opened_at_ms;
    f64 phase_started_at_ms;
    f64 last_activity_at_ms;
    c8 remote_ip[64];
    u16 remote_port;
    b8 secure;
    c8 alpn[16];
#if defined(SYPHAX_WEB_HAS_TLS)
    SSL* tls;
    b8 tls_handshake_complete;
    b8 tls_want_read;
    b8 tls_want_write;
    b8 tls_read_wants_write;
    b8 tls_write_wants_read;
    f64 tls_handshake_started_at_ms;
    i32 tls_handshake_timeout_ms;
#endif
};

struct sw_mgr {
    sw_array listeners;
    sw_array connections;
    sw_array timers;
    volatile b8 stop_requested;
    sw_server_config config;
    sw_backend* backend;
    struct sw_mgr* root;
    sw_worker* worker_owner;
    sw_worker* workers;
    sz worker_count;
    sz next_worker;
    sz active_connection_count;
    sw_thread accept_thread;
    b8 accept_thread_started;
    b8 server_started;
    b8 running_foreground;
    b8 is_server_owner;
};

struct sw_worker {
    sw_mgr* owner;
    sw_mgr* mgr;
    sw_thread thread;
    b8 thread_started;
    sw_mutex pending_lock;
    sw_array pending;
    sz accepted_count;
};

char* sw_strdup_cstr(const c8* str);
char* sw_strdup_range(const c8* str, sz len);
int sw_stricmp_ascii(const c8* lhs, const c8* rhs);
const c8* sw_strcasestr_ascii(const c8* haystack, const c8* needle);
f64 sw_now_ms(void);

int sw_socket_runtime_acquire(void);
void sw_socket_runtime_release(void);
int sw_socket_set_nonblocking(sw_socket fd);
int sw_socket_close(sw_socket fd);
int sw_socket_last_error(void);
b8 sw_socket_error_is_would_block(int err);

const c8* sw_http_status_text(i32 status_code);

int sw_mgr_accept_ready(sw_mgr* mgr, sw_listener* listener);
int sw_mgr_connection_readable(sw_mgr* mgr, sw_connection* connection);
int sw_mgr_connection_writable(sw_mgr* mgr, sw_connection* connection);
int sw_mgr_sync_connection(sw_mgr* mgr, sw_connection* connection);
void sw_mgr_close_connection(sw_mgr* mgr, sw_connection* connection);
void sw_connection_reset_request(sw_connection* connection);
b8 sw_connection_has_pending_output(const sw_connection* connection);
b8 sw_connection_wants_read(const sw_connection* connection);
b8 sw_connection_wants_write(const sw_connection* connection);

#endif
