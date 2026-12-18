#ifndef SW_EXAMPLE_COMMON_H
#define SW_EXAMPLE_COMMON_H

#include "translator.h"
#include "server.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef SYPHAX_WEB_SOURCE_DIR
#    define SYPHAX_WEB_SOURCE_DIR "."
#endif

#define COUNT_OF(_items) (sizeof(_items) / sizeof((_items)[0]))
#define EXAMPLE_HTTP_URL "http://127.0.0.1:8000"
#define EXAMPLE_HTTPS_URL "https://127.0.0.1:8000"

static inline void repo_path(c8* buffer, sz buffer_len, const c8* relative_path) {
    if (buffer == NULL || buffer_len == 0) {
        return;
    }
    (void)snprintf(buffer, buffer_len, "%s/%s", SYPHAX_WEB_SOURCE_DIR, relative_path);
}

static inline const sw_language* request_language(const sw_translator* tr, const sw_http_message* request) {
    c8 code[64] = {0};
    if (sw_http_get_query(request, "lang", code, sizeof(code)) <= 0)
        sw_http_get_form(request, "lang", code, sizeof(code));
    const c8* lang = strcmp(code, "jp") == 0 ? "ja" : code;
    sz count;
    const sw_language* languages = sw_languages(tr, &count);
    for (sz i = 0; i < count; ++i)
        if (!strcmp(languages[i].code, lang)) return &languages[i];
    return &languages[0];
}

typedef struct {
    sw_json object;
    sw_json values[4];
    sw_json* fields[4];
} json_record;

static inline sw_json json_text(c8* key, const c8* text) {
    return (sw_json){.name = key, .type = SW_JSON_STRING, .as.string = (c8*)text};
}

static inline sw_json json_list(c8* key, sw_json** items, sz count) {
    return (sw_json){.name = key, .type = SW_JSON_ARRAY, .as.children = {.items = items, .count = count}};
}

static inline sw_json* json_object(json_record* record) {
    sz count = 0;
    while (count < COUNT_OF(record->values) && record->values[count].name) {
        record->fields[count] = &record->values[count];
        ++count;
    }
    record->object = (sw_json){.type = SW_JSON_OBJECT, .as.children = {.items = record->fields, .count = count}};
    return &record->object;
}

static inline void reply_data(sw_connection* connection, json_record data) {
    sw_http_set_header(connection, "Cache-Control", "no-store");
    sw_http_reply_json(connection, 200, json_object(&data));
}

static inline b8 file_exists(const c8* path) {
    FILE* file;

    if (path == NULL || path[0] == '\0') {
        return 0;
    }

    file = fopen(path, "rb");
    if (file == NULL) {
        return 0;
    }

    fclose(file);
    return 1;
}

static inline sw_server_config server_config(void) {
    sw_server_config config = sw_server_config_default();

    config.max_body_bytes = 256 * 1024;
    config.idle_timeout_ms = 20000;
    return config;
}

static inline sw_tls_config tls_config(void) {
    static c8 local_certificate_path[1024];
    static c8 local_private_key_path[1024];
    const c8* certificate_env = getenv("SYPHAX_WEB_TLS_CERT");
    const c8* private_key_env = getenv("SYPHAX_WEB_TLS_KEY");
    sw_tls_config tls = sw_tls_config_default();

    if (certificate_env != NULL && certificate_env[0] != '\0'
        && private_key_env != NULL && private_key_env[0] != '\0') {
        tls.certificate_file = certificate_env;
        tls.private_key_file = private_key_env;
        return tls;
    }

    repo_path(local_certificate_path, sizeof(local_certificate_path), "examples/shared/localhost.local.crt");
    repo_path(local_private_key_path, sizeof(local_private_key_path), "examples/shared/localhost.local.key");
    if (file_exists(local_certificate_path) && file_exists(local_private_key_path)) {
        tls.certificate_file = local_certificate_path;
        tls.private_key_file = local_private_key_path;
        return tls;
    }

    return tls;
}

static inline b8 using_local_cert(void) {
    c8 local_certificate_path[1024];
    c8 local_private_key_path[1024];
    const c8* certificate_env = getenv("SYPHAX_WEB_TLS_CERT");
    const c8* private_key_env = getenv("SYPHAX_WEB_TLS_KEY");

    if (certificate_env != NULL && certificate_env[0] != '\0'
        && private_key_env != NULL && private_key_env[0] != '\0') {
        return 0;
    }

    repo_path(local_certificate_path, sizeof(local_certificate_path), "examples/shared/localhost.local.crt");
    repo_path(local_private_key_path, sizeof(local_private_key_path), "examples/shared/localhost.local.key");
    return file_exists(local_certificate_path) && file_exists(local_private_key_path);
}

static inline b8 has_tls_files(const sw_tls_config* tls) {
    return tls != NULL
        && file_exists(tls->certificate_file)
        && file_exists(tls->private_key_file);
}

static inline void serve_public(sw_connection* connection, const sw_http_message* request) {
    if (strcmp(request->method, "GET") != 0) {
        sw_http_replyf(connection, 405, "text/plain", "Method Not Allowed");
        return;
    }
    sw_http_serve_path(connection, EXAMPLE_ROOT, sw_http_path_is(request, "/") ? "/index.html" : request->uri);
}

static inline void copy_text(c8* out, sz out_len, const c8* text) {
    if (out == NULL || out_len == 0) {
        return;
    }
    (void)snprintf(out, out_len, "%s", (text != NULL) ? text : "");
}

static inline i32 listen_https(
    const c8* url,
    const sw_server_config* http,
    sw_http_handler handler,
    void* user_data,
    const c8* label
) {
#if defined(SYPHAX_WEB_HAS_TLS)
    sw_tls_config tls = tls_config();

    printf("%s\n", (label != NULL) ? label : "Syphax-Web HTTPS example");
    if (!has_tls_files(&tls)) {
        fprintf(stderr, "Missing TLS certificate/key.\n");
        fprintf(stderr, "Generate local files with:\n");
        fprintf(stderr, "  mkcert -cert-file examples/shared/localhost.local.crt -key-file examples/shared/localhost.local.key localhost 127.0.0.1 ::1\n");
        fprintf(stderr, "Or set SYPHAX_WEB_TLS_CERT and SYPHAX_WEB_TLS_KEY.\n");
        return 1;
    }

    printf("Using certificate: %s\n", tls.certificate_file);
    if (using_local_cert()) {
        printf("If the browser still warns, install the mkcert CA into its trust store and restart the browser.\n");
    }
    printf("Open %s in your browser\n", url);
    return sw_server_listen_tls(url, http, &tls, handler, user_data);
#else
    (void)url;
    (void)http;
    (void)handler;
    (void)user_data;
    (void)label;
    fprintf(stderr, "This example requires a TLS build. Run ./build.sh -tls.\n");
    return 1;
#endif
}

#endif
