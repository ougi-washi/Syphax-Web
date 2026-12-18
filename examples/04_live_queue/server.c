#include "example_common.h"
#include "utility.h"

typedef struct {
    c8 name[80];
    c8 owner[48];
    c8 severity[24];
    b8 user_supplied;
} work_item;

typedef struct {
    sw_translator* translator;
    work_item items[16];
    sz item_count;
} app_state;

static void seed_items(app_state* state) {
    if (state == NULL) {
        return;
    }

    state->item_count = 3;
    copy_text(state->items[0].name, sizeof(state->items[0].name), "Ship TLS rollout guide");
    copy_text(state->items[0].owner, sizeof(state->items[0].owner), "Core");
    copy_text(state->items[0].severity, sizeof(state->items[0].severity), "High");
    copy_text(state->items[1].name, sizeof(state->items[1].name), "Review static file paths");
    copy_text(state->items[1].owner, sizeof(state->items[1].owner), "Web");
    copy_text(state->items[1].severity, sizeof(state->items[1].severity), "Medium");
    copy_text(state->items[2].name, sizeof(state->items[2].name), "Refresh dashboard copy");
    copy_text(state->items[2].owner, sizeof(state->items[2].owner), "Docs");
    copy_text(state->items[2].severity, sizeof(state->items[2].severity), "Low");
}

static void add_item(app_state* state, const sw_http_message* request, c8* message, sz message_len) {
    c8 name[80];
    c8 owner[48];
    c8 severity[24];
    work_item* item;

    if (state == NULL || message == NULL || message_len == 0) {
        return;
    }

    (void)sw_http_get_form(request, "name", name, sizeof(name));
    (void)sw_http_get_form(request, "owner", owner, sizeof(owner));
    (void)sw_http_get_form(request, "severity", severity, sizeof(severity));

    if (name[0] == '\0' || owner[0] == '\0') {
        copy_text(message, message_len, "Name and owner required");
        return;
    }
    if (state->item_count >= COUNT_OF(state->items)) {
        copy_text(message, message_len, "Queue full");
        return;
    }

    if (strcmp(severity, "High") && strcmp(severity, "Medium") && strcmp(severity, "Low"))
        copy_text(severity, sizeof(severity), "Medium");
    item = &state->items[state->item_count++];
    item->user_supplied = true;
    copy_text(item->name, sizeof(item->name), name);
    copy_text(item->owner, sizeof(item->owner), owner);
    copy_text(item->severity, sizeof(item->severity), severity);
    copy_text(message, message_len, "Added");
}

static b8 matches_field(const c8* raw, const c8* label, const c8* query) {
    return sw_matches_query(raw, query, false) || (label != raw && sw_matches_query(label, query, false));
}

static void handle_request(sw_connection* connection, const sw_http_message* request, void* user_data) {
    app_state* state = user_data;
    b8 post = sw_http_is(request, "POST", "/items");
    if (!post && !sw_http_is(request, "GET", "/items")) {
        serve_public(connection, request);
        return;
    }

    c8 query[128] = {0}, message[64] = {0}, seen[8] = {0};
    sw_http_get_query(request, "q", query, sizeof(query));
    sw_http_get_cookie(request, "sw_queue_seen", seen, sizeof(seen));
    if (post) add_item(state, request, message, sizeof(message));
    else sw_http_set_cookie(connection, "sw_queue_seen", "1", NULL);

    const sw_translator* tr = state->translator;
    const c8* lang = request_language(tr, request)->code;
    json_record rows[COUNT_OF(state->items)] = {0};
    sw_json* items[COUNT_OF(state->items)];
    sz count = 0;
    for (sz i = 0; i < state->item_count; ++i) {
        const work_item* item = &state->items[i];
        const c8* name = item->user_supplied ? item->name : sw_t(tr, lang, item->name);
        const c8* owner = item->user_supplied ? item->owner : sw_t(tr, lang, item->owner);
        const c8* severity = sw_t(tr, lang, item->severity);
        if (*query && !matches_field(item->name, name, query) && !matches_field(item->owner, owner, query)
            && !matches_field(item->severity, severity, query)) continue;
        json_record* row = &rows[count];
        row->values[0] = json_text("name", name);
        row->values[1] = json_text("owner", owner);
        row->values[2] = json_text("severity", severity);
        items[count++] = json_object(row);
    }

    reply_data(connection, (json_record){.values = {
        json_text("visit", seen[0] ? "Welcome back" : "First visit"),
        json_text("message", message),
        json_list("items", items, count)
    }});
}

int main(void) {
    sw_server_config config = server_config();
    app_state state;
    i32 rc;

    memset(&state, 0, sizeof(state));
    state.translator = sw_translator_create(EXAMPLE_ROOT "/translations.json");
    if (state.translator == NULL) {
        fprintf(stderr, "Failed to load translations.\n");
        return 1;
    }
    seed_items(&state);
    rc = listen_https(
        EXAMPLE_HTTPS_URL,
        &config,
        handle_request,
        &state,
        "Syphax-Web live queue example"
    );
    sw_translator_destroy(state.translator);
    return rc;
}
