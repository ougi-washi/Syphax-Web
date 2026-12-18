#include "example_common.h"
#include "db.h"

static i64 visit_count(sw_db* db) {
    sw_db_stmt* stmt;
    i64 count = 0;

    if (sw_db_exec(db, "INSERT INTO sw_visits(note) VALUES('page')") != 0) {
        return -1;
    }

    stmt = sw_db_prepare(db, "SELECT COUNT(*) FROM sw_visits");
    if (stmt == NULL) {
        return -1;
    }
    if (sw_db_step(stmt) == SW_DB_ROW) {
        count = sw_db_column_int(stmt, 0);
    }
    sw_db_finalize(stmt);
    return count;
}

static void handler(sw_connection* connection, const sw_http_message* request, void* user_data) {
    sw_db* db = (sw_db*)user_data;
    i64 count;

    if (!sw_http_is(request, "GET", "/visits")) {
        serve_public(connection, request);
        return;
    }

    count = visit_count(db);
    if (count < 0) {
        sw_http_replyf(connection, 500, "text/plain; charset=utf-8", "Database error");
        return;
    }
    c8 visits[32];
    snprintf(visits, sizeof(visits), "%lld", (long long)count);
    reply_data(connection, (json_record){.values = {
        json_text("driver", sw_db_driver_name(sw_db_get_driver(db))),
        json_text("visits", visits)
    }});
}

int main(void) {
    const c8* url = getenv("SYPHAX_WEB_DB_URL");
    sw_db_config db_config = sw_db_config_default();
    sw_db* db;
    int rc;

    if (url != NULL && url[0] != '\0') {
        db_config.url = url;
    }

    db = sw_db_open(&db_config);
    if (db == NULL) {
        fprintf(stderr, "database open failed: %s\n", sw_db_error(NULL));
        fprintf(stderr, "Build with ./build.sh -sqlite or set SYPHAX_WEB_DB_URL for another enabled driver.\n");
        return 1;
    }

    if (sw_db_exec(db, "CREATE TABLE IF NOT EXISTS sw_visits (note TEXT NOT NULL)") != 0) {
        fprintf(stderr, "database setup failed: %s\n", sw_db_error(db));
        sw_db_close(db);
        return 1;
    }

    printf("Syphax-Web database example\n");
    printf("Open %s in your browser\n", EXAMPLE_HTTP_URL);
    rc = sw_server_listen(EXAMPLE_HTTP_URL, NULL, handler, db);
    sw_db_close(db);
    return rc;
}
