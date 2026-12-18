#include "example_common.h"

typedef struct {
    c8 label[80];
    c8 value[80];
} user_item;

typedef struct {
    const c8* id;
    const c8* name;
    const c8* password;
    user_item items[12];
    sz item_count;
} demo_user;

typedef struct {
    sw_sessions* sessions;
    demo_user users[2];
} app_state;

static void seed_users(app_state* state) {
    if (state == NULL) {
        return;
    }

    state->users[0].id = "alice";
    state->users[0].name = "Alice";
    state->users[0].password = "alice";
    state->users[0].item_count = 2;
    copy_text(state->users[0].items[0].label, sizeof(state->users[0].items[0].label), "Plan");
    copy_text(state->users[0].items[0].value, sizeof(state->users[0].items[0].value), "Release dashboard");
    copy_text(state->users[0].items[1].label, sizeof(state->users[0].items[1].label), "Region");
    copy_text(state->users[0].items[1].value, sizeof(state->users[0].items[1].value), "Tokyo");

    state->users[1].id = "bob";
    state->users[1].name = "Bob";
    state->users[1].password = "bob";
    state->users[1].item_count = 2;
    copy_text(state->users[1].items[0].label, sizeof(state->users[1].items[0].label), "Plan");
    copy_text(state->users[1].items[0].value, sizeof(state->users[1].items[0].value), "Audit forms");
    copy_text(state->users[1].items[1].label, sizeof(state->users[1].items[1].label), "Region");
    copy_text(state->users[1].items[1].value, sizeof(state->users[1].items[1].value), "Casablanca");
}

static demo_user* find_user(app_state* state, const c8* id) {
    sz i;

    if (state == NULL || id == NULL || id[0] == '\0') {
        return NULL;
    }
    for (i = 0; i < COUNT_OF(state->users); ++i) {
        if (state->users[i].id != NULL && strcmp(state->users[i].id, id) == 0) {
            return &state->users[i];
        }
    }
    return NULL;
}

static demo_user* current_user(app_state* state, const sw_http_message* request) {
    sw_session* session;
    const c8* user_id;

    if (state == NULL || state->sessions == NULL) {
        return NULL;
    }
    session = sw_sessions_find(state->sessions, request);
    user_id = sw_session_get(session, "user_id");
    return find_user(state, user_id);
}

static void send_data(sw_connection* connection, const demo_user* user) {
    if (!user) {
        sw_http_replyf(connection, 401, "text/plain", "Login required");
        return;
    }

    json_record rows[COUNT_OF(user->items)] = {0};
    sw_json* items[COUNT_OF(user->items)];
    for (sz i = 0; i < user->item_count; ++i) {
        rows[i].values[0] = json_text("label", user->items[i].label);
        rows[i].values[1] = json_text("value", user->items[i].value);
        items[i] = json_object(&rows[i]);
    }
    reply_data(connection, (json_record){.values = {
        json_text("name", user->name),
        json_list("items", items, user->item_count)
    }});
}

static void login_user(app_state* state, sw_connection* connection, const sw_http_message* request) {
    c8 user_id[48];
    c8 password[48];
    demo_user* user;
    sw_session* session;

    (void)sw_http_get_form(request, "user", user_id, sizeof(user_id));
    (void)sw_http_get_form(request, "password", password, sizeof(password));

    user = find_user(state, user_id);
    if (user == NULL || strcmp(user->password, password) != 0) {
        sw_http_redirect(connection, "/?status=invalid");
        return;
    }

    session = sw_sessions_start(state->sessions, connection, request);
    if (session == NULL || sw_session_set(session, "user_id", user->id) != 0) {
        (void)sw_http_replyf(connection, 500, "text/plain; charset=utf-8", "Session failed");
        return;
    }

    sw_http_redirect(connection, "/?status=login");
}

static void add_user_data(app_state* state, sw_connection* connection, const sw_http_message* request) {
    demo_user* user = current_user(state, request);
    c8 label[80];
    c8 value[80];
    user_item* item;

    if (user == NULL) {
        sw_http_redirect(connection, "/?status=expired");
        return;
    }

    (void)sw_http_get_form(request, "label", label, sizeof(label));
    (void)sw_http_get_form(request, "value", value, sizeof(value));
    if (label[0] == '\0' || value[0] == '\0') {
        sw_http_redirect(connection, "/?status=required");
        return;
    }
    if (user->item_count >= COUNT_OF(user->items)) {
        sw_http_redirect(connection, "/?status=full");
        return;
    }

    item = &user->items[user->item_count++];
    copy_text(item->label, sizeof(item->label), label);
    copy_text(item->value, sizeof(item->value), value);
    sw_http_redirect(connection, "/?status=saved");
}

static void handle_request(sw_connection* connection, const sw_http_message* request, void* user_data) {
    app_state* state = (app_state*)user_data;
    if (sw_http_is(request, "GET", "/") || sw_http_is(request, "GET", "/dashboard.html")) {
        sw_http_set_header(connection, "Cache-Control", "no-store");
        const demo_user* user = current_user(state, request);
        sw_http_serve_path(connection, EXAMPLE_ROOT, user ? "/dashboard.html" : "/login.html");
        return;
    }
    if (sw_http_is(request, "GET", "/data")) {
        send_data(connection, current_user(state, request));
        return;
    }
    if (sw_http_is(request, "POST", "/login")) {
        login_user(state, connection, request);
        return;
    }
    if (sw_http_is(request, "POST", "/logout")) {
        if (state != NULL && state->sessions != NULL) {
            (void)sw_sessions_end(state->sessions, connection, request);
        }
        sw_http_redirect(connection, "/?status=logout");
        return;
    }
    if (sw_http_is(request, "POST", "/data")) {
        add_user_data(state, connection, request);
        return;
    }

    if (sw_http_is(request, "GET", "/style.css") || sw_http_is(request, "GET", "/client.js")
        || sw_http_is(request, "GET", "/client.wasm")) {
        serve_public(connection, request);
        return;
    }
    sw_http_replyf(connection, 404, "text/plain", "Not Found");
}

int main(void) {
    sw_server_config http = server_config();
    sw_session_config sessions = sw_session_config_default();
    app_state state;
    i32 rc;

    memset(&state, 0, sizeof(state));
    sessions.cookie_name = "sw_login";
    sessions.ttl_seconds = 3600;
    state.sessions = sw_sessions_create(&sessions);
    if (state.sessions == NULL) {
        fprintf(stderr, "Failed to create sessions.\n");
        return 1;
    }
    seed_users(&state);

    rc = listen_https(
        EXAMPLE_HTTPS_URL,
        &http,
        handle_request,
        &state,
        "Syphax-Web session login example"
    );
    sw_sessions_destroy(state.sessions);
    return rc;
}
