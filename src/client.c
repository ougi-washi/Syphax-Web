#include "client.h"

#include <stdlib.h>

typedef b8 (*component_fn)(sw_node, void*);
typedef void (*destroy_fn)(sw_node, void*);
typedef void (*confirm_fn)(b8, void*);
typedef b8 (*chunk_fn)(const void*, sz, void*);
typedef void (*progress_fn)(u64, u64, void*);

extern i32 sw_find_node(sw_node root, const c8* selector, b8 closest);
extern i32 sw_create_node(const c8* tag);
extern i32 sw_append_node(sw_node parent, sw_node child, b8 replace);
extern i32 sw_read_text(sw_node node);
extern i32 sw_read_value(sw_node node);
extern i32 sw_read_attr(sw_node node, const c8* name);
extern i32 sw_write_attr(sw_node node, const c8* name, const c8* value);
extern i32 sw_update_class(sw_node node, const c8* name, i32 enabled);
extern i32 sw_measure_bounds(sw_node node, f64* x, f64* y, f64* width, f64* height);
extern i32 sw_component_mount(sw_node, component_fn, component_fn, destroy_fn, void*);
extern i32 sw_visit_nodes(sw_node, const c8*, sw_visit_fn, void*);
extern i32 sw_listen_event(sw_node, const c8*, const c8*, i32, b8, b8, sw_event_fn, void*);
extern i32 sw_ui_mount(sw_node, const c8*, const c8*, const c8*, const c8*, const c8*, const c8*, u32,
                       sw_result_fn, void*, const sw_translator*, const c8*);
extern i32 sw_read_language(sw_node root);
extern i32 sw_field_checked(sw_node, i32);
extern i32 sw_form_dirty(sw_node, b8);
extern i32 sw_toggle_open(sw_node, i32, b8);
extern i32 sw_dialog_confirm(sw_node, confirm_fn, void*);
extern i32 sw_tabs_mount(sw_node list, const c8* panel);
extern i32 sw_fetch_start(const c8* url, const c8* method, const c8* mime, const void* data, sz size,
                          sw_node form, sw_node submitter, u32 timeout, sz limit, sw_result_fn done, void* ctx,
                          sw_node owner, sw_node target, sw_swap swap, const sw_header* headers, sz count,
                          component_fn prepare, chunk_fn chunk, progress_fn progress);
extern i32 sw_read_header(sw_handle, const c8*);
extern i32 sw_timer_debounce(sw_node, const c8*, u32, sw_tick_fn, void*);
extern i32 sw_build_url(const c8*, const c8*, const c8*);
extern i32 sw_update_history(const c8*, b8);
extern i32 sw_timer_start(i32 kind, u32 ms, sw_tick_fn fn, void* ctx);
extern i32 sw_read_query(const c8* name);
extern i32 sw_storage_access(sw_storage store, const c8* key, const c8* value, b8 write);
extern i32 sw_clipboard_access(const c8* value, sw_result_fn done, void* ctx);
extern i32 sw_file_read(sw_node input, sz index, sw_result_fn done, void* ctx);
extern i32 sw_file_download(const c8* name, const c8* mime, const void* data, sz size);
extern i32 sw_stream_open(const c8* url, sw_result_fn receive, void* ctx, b8 socket);
extern i32 sw_stream_send(sw_handle socket, const void* data, sz size, b8 binary);

static sw_error last_error;

u32 sw_client_check(i32 result) {
    last_error = result < 0 ? (sw_error)-result : SW_OK;
    return result < 0 ? 0 : (u32)result;
}

sw_error sw_last_error(void) {
    return last_error;
}

static const c8* borrow(i32 result) {
    static c8* strings[16];
    static sz next;
    c8* value = (c8*)(uptr)sw_client_check(result);
    if (value) {
        free(strings[next]);
        strings[next] = value;
        next = (next + 1) % (sizeof(strings) / sizeof(*strings));
    }
    return value;
}

b8 sw_client_component(component_fn fn, sw_node root, void* ctx) {
    last_error = SW_OK;
    return fn(root, ctx);
}

void sw_client_destroy(destroy_fn fn, sw_node root, void* ctx) {
    last_error = SW_OK;
    fn(root, ctx);
}

sw_handle sw_component(sw_node root, const sw_component_desc* desc) {
    if (!desc || !(desc->mount || desc->update || desc->destroy)) return sw_client_check(-SW_INVALID);
    return sw_client_check(sw_component_mount(root, desc->mount, desc->update, desc->destroy, desc->ctx));
}

sw_node sw_get(const c8* selector) {
    return sw_find(SW_DOCUMENT, selector);
}

sw_node sw_find(sw_node root, const c8* selector) {
    return sw_client_check(sw_find_node(root, selector, false));
}

sw_node sw_closest(sw_node node, const c8* selector) {
    return sw_client_check(sw_find_node(node, selector, true));
}

b8 sw_client_visit(sw_visit_fn visit, sw_node node, sz index, void* ctx) {
    last_error = SW_OK;
    return visit(node, index, ctx);
}

sz sw_each(sw_node root, const c8* selector, sw_visit_fn visit, void* ctx) {
    return sw_client_check(visit ? sw_visit_nodes(root, selector, visit, ctx) : -SW_INVALID);
}

sw_node sw_create(const c8* tag) {
    return sw_client_check(tag && *tag ? sw_create_node(tag) : -SW_INVALID);
}

sw_node sw_fragment(void) {
    return sw_client_check(sw_create_node(NULL));
}

b8 sw_append(sw_node parent, sw_node child) {
    return sw_client_check(sw_append_node(parent, child, false));
}

b8 sw_replace_children(sw_node parent, sw_node content) {
    return sw_client_check(sw_append_node(parent, content, true));
}

const c8* sw_text(sw_node node) {
    return borrow(sw_read_text(node));
}

const c8* sw_value(sw_node node) {
    return borrow(sw_read_value(node));
}

const c8* sw_get_attr(sw_node node, const c8* name) {
    return borrow(sw_read_attr(node, name));
}

b8 sw_set_attr(sw_node node, const c8* name, const c8* value) {
    return sw_client_check(value ? sw_write_attr(node, name, value) : -SW_INVALID);
}

b8 sw_remove_attr(sw_node node, const c8* name) {
    return sw_client_check(sw_write_attr(node, name, NULL));
}

b8 sw_set_class(sw_node node, const c8* name, b8 enabled) {
    return sw_client_check(sw_update_class(node, name, enabled));
}

b8 sw_toggle_class(sw_node node, const c8* name) {
    return sw_client_check(sw_update_class(node, name, -1));
}

sw_rect sw_bounds(sw_node node) {
    sw_rect rect = {0};
    sw_client_check(sw_measure_bounds(node, &rect.x, &rect.y, &rect.width, &rect.height));
    return rect;
}

b8 sw_client_event(sw_event_fn fn, void* ctx, const c8* type, sw_node target, sw_node current,
                   const c8* key, const c8* id, f64 x, f64 y, f64 dx, f64 dy,
                   i32 pointer_id, i32 button, b8 shift, b8 ctrl, b8 alt, b8 meta,
                   sw_node related, sw_node submitter, const c8* code, b8 repeat, b8 composing) {
    const sw_event event = {
        .type = type, .target = target, .current = current, .key = key, .id = id,
        .x = x, .y = y, .dx = dx, .dy = dy, .pointer_id = pointer_id, .button = button,
        .shift = shift, .ctrl = ctrl, .alt = alt, .meta = meta,
        .related = related, .submitter = submitter, .code = code, .repeat = repeat, .composing = composing
    };
    last_error = SW_OK;
    return fn(&event, ctx);
}

sw_handle sw_on(const c8* event, const c8* selector, sw_event_fn fn, void* ctx) {
    return sw_client_check(fn ? sw_listen_event(SW_DOCUMENT, event, selector, -1, false, false, fn, ctx) : -SW_INVALID);
}

sw_handle sw_listen(sw_node root, const sw_listener_desc* desc) {
    if (!desc || !desc->fn) return sw_client_check(-SW_INVALID);
    return sw_client_check(sw_listen_event(root, desc->type, desc->selector, desc->capture,
        desc->passive, desc->once, desc->fn, desc->ctx));
}

sw_handle sw_ui(sw_node root, const sw_ui_desc* desc) {
    const sw_ui_desc defaults = {0};
    if (!desc) desc = &defaults;
    if (desc->search_delay_ms > INT32_MAX) return sw_client_check(-SW_LIMIT);
    return sw_client_check(sw_ui_mount(root, desc->forms, desc->tabs, desc->menus, desc->comboboxes,
        desc->trees, desc->tables, desc->search_delay_ms, desc->done, desc->ctx,
        desc->translator, desc->lang));
}

const c8* sw_get_language(sw_node root) {
    return borrow(sw_read_language(root));
}

b8 sw_checked(sw_node field) {
    return sw_client_check(sw_field_checked(field, -1));
}

b8 sw_set_checked(sw_node field, b8 checked) {
    return sw_client_check(sw_field_checked(field, checked));
}

b8 sw_dirty(sw_node form) {
    return sw_client_check(sw_form_dirty(form, false));
}

b8 sw_mark_clean(sw_node form) {
    return sw_client_check(sw_form_dirty(form, true));
}

b8 sw_set_open(sw_node node, b8 open) {
    return sw_client_check(sw_toggle_open(node, open, false));
}

b8 sw_is_open(sw_node node) {
    return sw_client_check(sw_toggle_open(node, -1, false));
}

void sw_client_confirm(confirm_fn fn, b8 accepted, void* ctx) {
    last_error = SW_OK;
    fn(accepted, ctx);
}

sw_handle sw_confirm(sw_node dialog, confirm_fn done, void* ctx) {
    return sw_client_check(done ? sw_dialog_confirm(dialog, done, ctx) : -SW_INVALID);
}

b8 sw_show_modal(sw_node dialog) {
    return sw_client_check(sw_toggle_open(dialog, true, true));
}

b8 sw_close_modal(sw_node dialog) {
    return sw_client_check(sw_toggle_open(dialog, false, true));
}

b8 sw_tabs(sw_node tablist) {
    return sw_client_check(sw_tabs_mount(tablist, NULL));
}

b8 sw_select_tab(sw_node tabs, const c8* panel_id) {
    return sw_client_check(panel_id && *panel_id ? sw_tabs_mount(tabs, panel_id) : -SW_INVALID);
}

void sw_client_result(sw_result_fn fn, void* ctx, const c8* type, sw_handle handle, sw_error error,
                      i32 status, const c8* message, const c8* name, const c8* mime, const void* data, sz size) {
    const sw_result result = {
        .type = type, .handle = handle, .error = error, .status = status, .message = message,
        .name = name, .mime = mime, .data = data, .size = size
    };
    last_error = error;
    fn(&result, ctx);
}

b8 sw_client_chunk(chunk_fn fn, const void* data, sz size, void* ctx) {
    last_error = SW_OK;
    return fn(data, size, ctx);
}

void sw_client_progress(progress_fn fn, f64 received, f64 total, void* ctx) {
    last_error = SW_OK;
    fn((u64)received, (u64)total, ctx);
}

sw_handle sw_fetch(const sw_fetch_desc* desc) {
    if (!desc || (!desc->data && desc->size) || (desc->form && desc->data) || (!desc->form && desc->submitter)
        || (!desc->headers && desc->header_count) || (u32)desc->swap > SW_REPLACE_NODE
        || (!desc->target && (desc->prepare || desc->swap))) return sw_client_check(-SW_INVALID);
    return sw_client_check(sw_fetch_start(desc->url, desc->method, desc->mime, desc->data, desc->size, desc->form,
        desc->submitter, desc->timeout_ms, desc->max_bytes, desc->done, desc->ctx, desc->owner, desc->target, desc->swap,
        desc->headers, desc->header_count, desc->prepare, desc->chunk, desc->progress));
}

sw_handle sw_load_html(sw_node target, const c8* url, sw_result_fn done, void* ctx) {
    if (!target) return sw_client_check(-SW_INVALID);
    return sw_fetch(&(sw_fetch_desc){.url = url, .target = target, .done = done, .ctx = ctx});
}

const c8* sw_response_header(const sw_result* result, const c8* name) {
    return borrow(result ? sw_read_header(result->handle, name) : -SW_INVALID);
}

void sw_client_tick(sw_tick_fn fn, f64 now_ms, void* ctx) {
    last_error = SW_OK;
    fn(now_ms, ctx);
}

static sw_handle timer(i32 kind, u32 ms, sw_tick_fn fn, void* ctx) {
    if (!fn) return sw_client_check(-SW_INVALID);
    if (ms > INT32_MAX) return sw_client_check(-SW_LIMIT);
    return sw_client_check(sw_timer_start(kind, ms, fn, ctx));
}

sw_handle sw_timeout(u32 ms, sw_tick_fn fn, void* ctx) {
    return timer(0, ms, fn, ctx);
}

sw_handle sw_interval(u32 ms, sw_tick_fn fn, void* ctx) {
    return timer(1, ms, fn, ctx);
}

sw_handle sw_frame(sw_tick_fn fn, void* ctx) {
    return timer(2, 0, fn, ctx);
}

sw_handle sw_debounce(sw_node owner, const c8* key, u32 ms, sw_tick_fn fn, void* ctx) {
    if (ms > INT32_MAX) return sw_client_check(-SW_LIMIT);
    return sw_client_check(fn ? sw_timer_debounce(owner, key, ms, fn, ctx) : -SW_INVALID);
}

const c8* sw_url_query(const c8* url, const c8* name, const c8* value) {
    return borrow(sw_build_url(url, name, value));
}

b8 sw_history_push(const c8* url) {
    return sw_client_check(sw_update_history(url, false));
}

b8 sw_history_replace(const c8* url) {
    return sw_client_check(sw_update_history(url, true));
}

const c8* sw_query(const c8* name) {
    return borrow(sw_read_query(name));
}

const c8* sw_storage_get(sw_storage store, const c8* key) {
    return borrow(sw_storage_access(store, key, NULL, false));
}

b8 sw_storage_set(sw_storage store, const c8* key, const c8* value) {
    return sw_client_check(sw_storage_access(store, key, value, true));
}

sw_handle sw_clipboard_read(sw_result_fn done, void* ctx) {
    return sw_client_check(done ? sw_clipboard_access(NULL, done, ctx) : -SW_INVALID);
}

sw_handle sw_clipboard_write(const c8* text, sw_result_fn done, void* ctx) {
    return sw_client_check(text ? sw_clipboard_access(text, done, ctx) : -SW_INVALID);
}

sw_handle sw_read_file(sw_node input, sz index, sw_result_fn done, void* ctx) {
    return sw_client_check(done ? sw_file_read(input, index, done, ctx) : -SW_INVALID);
}

b8 sw_download(const c8* name, const c8* mime, const void* data, sz size) {
    return sw_client_check(!data && size ? -SW_INVALID : sw_file_download(name, mime, data, size));
}

sw_handle sw_socket_open(const c8* url, sw_result_fn receive, void* ctx) {
    return sw_client_check(sw_stream_open(url, receive, ctx, true));
}

b8 sw_socket_send(sw_handle socket, const void* data, sz size, b8 binary) {
    return sw_client_check(!data && size ? -SW_INVALID : sw_stream_send(socket, data, size, binary));
}

sw_handle sw_event_source(const c8* url, sw_result_fn receive, void* ctx) {
    return sw_client_check(receive ? sw_stream_open(url, receive, ctx, false) : -SW_INVALID);
}
