#include "client_common.h"

static void received(const sw_result* result, void* ctx) {
    (void)ctx;
    sw_json_children rows;
    sw_json* data = response_list(result, "tasks", &rows);
    if (!data) return;
    sw_node list = sw_get(".task-list");
    for (sz i = 0; i < rows.count; ++i) {
        const sw_json* task = rows.items[i];
        sw_node row = sw_append_template(list, "task");
        sw_set_text(sw_find(row, "span"), text(task, "task"));
        sw_set_value(sw_find(row, "button"), text(task, "id"));
    }
    sw_json_free(data);
}

int main(void) {
    return !sw_fetch(&(sw_fetch_desc){.url = "/api/tasks", .done = received});
}
