#include "client_common.h"
#include "languages.h"

static sw_node items;

static b8 add_row(const c8* name, const c8* owner, const c8* severity) {
    sw_node row = sw_append_template(items, "item");
    return row && sw_set_text(sw_find(row, ".name"), name)
        && sw_set_text(sw_find(row, ".owner"), owner)
        && sw_set_text(sw_find(row, ".severity"), severity);
}

static void received(const sw_result* result, void* ctx) {
    (void)ctx;
    sw_set_disabled(sw_get("#add button"), false);
    sw_json_children rows;
    sw_json* data = response_list(result, "items", &rows);
    if (!data) return;

    const c8* message = text(data, "message");
    if (!*message) sw_set_text(sw_get("#visit"), text(data, "visit"));
    if (!strcmp(message, "Added")) sw_reset(sw_get("#add"));
    sw_set_text(sw_get("#message"), message);
    sw_set_hidden(sw_get("#empty"), rows.count != 0);
    sw_set_text(items, "");
    for (sz i = 0; i < rows.count; ++i) {
        const sw_json* item = rows.items[i];
        if (!add_row(text(item, "name"), text(item, "owner"), text(item, "severity"))) {
            sw_notify("Could not display queue.", 3000);
            break;
        }
    }
    sw_json_free(data);
}

static void request_items(sw_node form) {
    const c8* url = sw_url_query("/items", "lang", sw_get_language(SW_DOCUMENT));
    url = sw_url_query(url, "q", sw_query("q"));
    sw_set_disabled(sw_get("#add button"), true);
    if (!sw_fetch(&(sw_fetch_desc){.url = url, .form = form, .done = received})) {
        sw_set_disabled(sw_get("#add button"), false);
        sw_notify("Could not request queue.", 3000);
    }
}

static b8 submit(const sw_event* event, void* ctx) {
    (void)ctx;
    request_items(event->current);
    return true;
}

static void ready(const sw_result* result, void* ctx) {
    (void)ctx;
    mount_languages(result);
    sw_set_value(sw_get("[name=lang]"), sw_get_language(SW_DOCUMENT));
    request_items(0);
}

int main(void) {
    items = sw_get("#items");
    const c8* query = sw_query("q");
    if (query) sw_set_value(sw_get("[name=q]"), query);
    return !(sw_on("submit", "#add", submit, NULL)
        && sw_fetch(&(sw_fetch_desc){.url = "/translations.json", .done = ready}));
}
