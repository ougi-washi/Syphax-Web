#include "example_common.h"

static void handle_request(sw_connection* connection, const sw_http_message* request, void* user_data) {
    (void)user_data;

    if (sw_http_is(request, "GET", "/health")) {
        (void)sw_http_replyf(connection, 200, "text/plain; charset=utf-8", "ok\n");
        return;
    }

    serve_public(connection, request);
}

int main(void) {
    sw_server_config config = server_config();

#if defined(SYPHAX_WEB_HAS_TLS)
    return listen_https(
        EXAMPLE_HTTPS_URL,
        &config,
        handle_request,
        NULL,
        "Syphax-Web basic HTTPS example"
    );
#else
    printf("Syphax-Web HTTP example\n");
    printf("Open %s in your browser\n", EXAMPLE_HTTP_URL);
    return sw_server_listen(EXAMPLE_HTTP_URL, &config, handle_request, NULL);
#endif
}
