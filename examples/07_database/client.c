#include "client_common.h"

static void received(const sw_result* result, void* ctx) {
    (void)ctx;
    sw_json* data = response_data(result);
    if (!data) return;
    sw_set_text(sw_get("#driver"), text(data, "driver"));
    sw_set_text(sw_get("#visits"), text(data, "visits"));
    sw_json_free(data);
}

int main(void) {
    return !sw_fetch(&(sw_fetch_desc){.url = "/visits", .done = received});
}
