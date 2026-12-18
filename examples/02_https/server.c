#include "example_common.h"

static void handle_request(sw_connection* connection, const sw_http_message* request, void* user_data) {
    (void)user_data;
    if (!sw_http_is(request, "GET", "/connection")) {
        serve_public(connection, request);
        return;
    }

    const c8* alpn = sw_connection_alpn(connection);
    const c8* remote = sw_connection_remote_ip(connection);
    reply_data(connection, (json_record){.values = {
        json_text("secure", sw_connection_is_secure(connection) ? "yes" : "no"),
        json_text("alpn", alpn && *alpn ? alpn : "none"),
        json_text("remote", remote ? remote : "unknown"),
        json_text("certificate", using_local_cert() ? "Local mkcert certificate" : "Configured TLS certificate")
    }});
}

int main(void) {
    sw_server_config config = server_config();

    return listen_https(
        EXAMPLE_HTTPS_URL,
        &config,
        handle_request,
        NULL,
        "Syphax-Web HTTPS example"
    );
}
