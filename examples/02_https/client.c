#include "client_common.h"

static void received(const sw_result* result, void* ctx) {
    (void)ctx;
    sw_json* data = response_data(result);
    if (!data) return;
    sw_set_text(sw_get("#secure"), text(data, "secure"));
    sw_set_text(sw_get("#alpn"), text(data, "alpn"));
    sw_set_text(sw_get("#remote"), text(data, "remote"));
    sw_set_text(sw_get("#certificate"), text(data, "certificate"));
    sw_json_free(data);
}

int main(void) {
    return !sw_fetch(&(sw_fetch_desc){.url = "/connection", .done = received});
}
