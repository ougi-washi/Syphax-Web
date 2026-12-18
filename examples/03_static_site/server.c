#include "example_common.h"

static void handle_request(sw_connection* connection, const sw_http_message* request, void* user_data) {
    sw_translator* translator = (sw_translator*)user_data;

    if (sw_http_is(request, "GET", "/report")) {
        sw_http_serve_path(connection, EXAMPLE_ROOT, "/report.html");
        return;
    }
    if (sw_http_is(request, "GET", "/status.json")) {
        (void)sw_http_replyf(connection, 200, "application/json; charset=utf-8",
            "{\"secure\":true,\"mode\":\"static\",\"routes\":5}\n");
        return;
    }
    if (sw_http_is(request, "GET", "/about.txt")) {
        (void)sw_http_replyf(connection, 200, "text/plain; charset=utf-8",
            "%s\n",
            sw_t(translator, request_language(translator, request)->code, "Static HTTPS example served by syphax-web."));
        return;
    }

    serve_public(connection, request);
}

int main(void) {
    sw_server_config config = server_config();
    sw_translator* translator;
    i32 rc;

    translator = sw_translator_create(EXAMPLE_ROOT "/translations.json");
    if (translator == NULL) {
        fprintf(stderr, "Failed to load translations.\n");
        return 1;
    }

    rc = listen_https(
        EXAMPLE_HTTPS_URL,
        &config,
        handle_request,
        translator,
        "Syphax-Web static site example"
    );
    sw_translator_destroy(translator);
    return rc;
}
