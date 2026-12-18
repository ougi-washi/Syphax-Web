#include "client_common.h"

static void received(const sw_result* result, void* ctx) {
    (void)ctx;
    if (result->status == 401) {
        sw_navigate("/?status=expired", true);
        return;
    }
    sw_json_children rows;
    sw_json* data = response_list(result, "items", &rows);
    if (!data) return;
    sw_set_text(sw_get("#user"), text(data, "name"));
    sw_node list = sw_get("#items");
    for (sz i = 0; i < rows.count; ++i) {
        const sw_json* item = rows.items[i];
        sw_node row = sw_append_template(list, "item");
        sw_set_text(sw_find(row, "dt"), text(item, "label"));
        sw_set_text(sw_find(row, "dd"), text(item, "value"));
    }
    sw_json_free(data);
}

int main(void) {
    const c8* status = sw_query("status");
    if (status) {
        static const c8* const messages[][2] = {
            {"invalid", "Invalid login"}, {"login", "Logged in"}, {"logout", "Logged out"},
            {"expired", "Login required"}, {"required", "Name and value required"},
            {"full", "List full"}, {"saved", "Saved"}
        };
        for (sz i = 0; i < sizeof(messages) / sizeof(messages[0]); ++i) {
            if (!strcmp(status, messages[i][0])) sw_set_text(sw_get("#message"), messages[i][1]);
        }
    }
    if (!sw_get("#items")) return 0;
    return !sw_fetch(&(sw_fetch_desc){.url = "/data", .done = received});
}
