#include "example_common.h"

enum { TASK_LIMIT = 16 };

static void checklist(sw_connection* connection, const sw_http_message* request, sw_sessions* sessions) {
    sw_session* session = sw_sessions_find(sessions, request);
    if (!session) {
        session = sw_sessions_start(sessions, connection, request);
        if (!session) {
            sw_http_replyf(connection, 500, "text/plain", "Session unavailable");
            return;
        }
        sw_session_set(session, "0", "Check certificate paths");
        sw_session_set(session, "1", "Review static assets");
        sw_session_set(session, "2", "Open API summary");
    }
    if (sw_http_is(request, "POST", "/tasks")) {
        c8 key[12];
        c8 task[512];
        if (sw_http_get_form(request, "remove", key, sizeof(key)) > 0) {
            sw_session_remove(session, key);
        } else if (sw_http_get_form(request, "task", task, sizeof(task)) > 0) {
            u32 i;
            for (i = 0; i < TASK_LIMIT; ++i) {
                snprintf(key, sizeof(key), "%u", i);
                if (!sw_session_get(session, key)) break;
            }
            if (i == TASK_LIMIT || sw_session_set(session, key, task) != 0) {
                sw_http_replyf(connection, 409, "text/plain", "Checklist full");
                return;
            }
        }
        sw_http_redirect(connection, "/tasks");
        return;
    }
    json_record rows[TASK_LIMIT] = {0};
    sw_json* tasks[TASK_LIMIT];
    c8 ids[TASK_LIMIT][12];
    sz count = 0;
    for (u32 i = 0; i < COUNT_OF(rows); ++i) {
        snprintf(ids[i], sizeof(ids[i]), "%u", i);
        const c8* task = sw_session_get(session, ids[i]);
        if (!task) continue;
        rows[i].values[0] = json_text("id", ids[i]);
        rows[i].values[1] = json_text("task", task);
        tasks[count++] = json_object(&rows[i]);
    }
    reply_data(connection, (json_record){.values = {json_list("tasks", tasks, count)}});
}

static void handle_request(sw_connection* connection, const sw_http_message* request, void* user_data) {
    if (sw_http_is(request, "GET", "/tasks")) {
        sw_http_serve_path(connection, EXAMPLE_ROOT, "/tasks.html");
        return;
    }
    if (sw_http_is(request, "GET", "/api/tasks") || sw_http_is(request, "POST", "/tasks")) {
        checklist(connection, request, user_data);
        return;
    }
    if (sw_http_is(request, "GET", "/api/summary")) {
        const c8* alpn = sw_connection_alpn(connection);
        (void)sw_http_replyf(connection, 200, "application/json; charset=utf-8",
            "{\"secure\":%s,\"alpn\":\"%s\",\"transport\":\"https\",\"app\":\"folder\"}\n",
            sw_connection_is_secure(connection) ? "true" : "false",
            (alpn != NULL && alpn[0] != '\0') ? alpn : "none");
        return;
    }

    serve_public(connection, request);
}

int main(void) {
    sw_server_config config = server_config();

    sw_sessions* sessions = sw_sessions_create(NULL);
    if (!sessions) return 1;
    i32 rc = listen_https(
        EXAMPLE_HTTPS_URL,
        &config,
        handle_request,
        sessions,
        "Syphax-Web folder web app example"
    );
    sw_sessions_destroy(sessions);
    return rc;
}
