#ifndef SW_CLIENT_H
#define SW_CLIENT_H

#include "base/types.h"
#include "translator.h"

#ifdef __cplusplus
extern "C" {
#endif

////////////////
//~ Handles and Lifetime

typedef u32 sw_node;
typedef u32 sw_handle;
typedef u64 sw_id;

#define SW_DOCUMENT ((sw_node)1)

b8 sw_valid(sw_node node);
b8 sw_bind(sw_node owner, sw_handle handle);
void sw_cancel(sw_handle handle);
b8 sw_refresh(sw_node widget);
void sw_unmount(sw_node root);

////////////////
//~ Components

typedef struct {
    b8 (*mount)(sw_node root, void* ctx);
    b8 (*update)(sw_node root, void* ctx);
    void (*destroy)(sw_node root, void* ctx);
    void* ctx;
} sw_component_desc;

sw_handle sw_component(sw_node root, const sw_component_desc* desc);
b8 sw_invalidate(sw_node root);

////////////////
//~ Errors and Results

typedef enum {
    SW_OK,
    SW_INVALID,
    SW_MISSING,
    SW_STALE,
    SW_BUSY,
    SW_UNSUPPORTED,
    SW_DENIED,
    SW_LIMIT,
    SW_NETWORK,
    SW_TIMEOUT,
    SW_HTTP,
    SW_CONTENT
} sw_error;

typedef struct {
    const c8* type;
    sw_handle handle;
    sw_error error;
    i32 status;
    const c8* message;
    const c8* name;
    const c8* mime;
    const void* data;
    sz size;
} sw_result;

typedef void (*sw_result_fn)(const sw_result* result, void* ctx);

sw_error sw_last_error(void);

////////////////
//~ DOM Lookup

sw_node sw_get(const c8* selector);
sw_node sw_find(sw_node root, const c8* selector);
sw_node sw_closest(sw_node node, const c8* selector);

typedef b8 (*sw_visit_fn)(sw_node node, sz index, void* ctx);

sz sw_each(sw_node root, const c8* selector, sw_visit_fn visit, void* ctx);
b8 sw_matches(sw_node node, const c8* selector);
b8 sw_contains(sw_node root, sw_node node);
sw_node sw_parent(sw_node node);
sw_node sw_child(sw_node node, sz index);

////////////////
//~ DOM Construction

sw_node sw_create(const c8* tag);
sw_node sw_fragment(void);
b8 sw_append(sw_node parent, sw_node child);
sw_node sw_append_template(sw_node parent, const c8* template_id);
b8 sw_replace_children(sw_node parent, sw_node content);
b8 sw_remove(sw_node node);
sw_node sw_clone(sw_node node, b8 deep);
sw_node sw_create_ns(const c8* uri, const c8* tag);
b8 sw_insert_before(sw_node parent, sw_node child, sw_node before);
b8 sw_replace(sw_node node, sw_node replacement);

////////////////
//~ Text, Values and Attributes

const c8* sw_value(sw_node node);
const c8* sw_text(sw_node node);
b8 sw_set_value(sw_node node, const c8* value);
b8 sw_set_text(sw_node node, const c8* text);

const c8* sw_get_attr(sw_node node, const c8* name);
b8 sw_set_attr(sw_node node, const c8* name, const c8* value);
b8 sw_remove_attr(sw_node node, const c8* name);

////////////////
//~ Styles and Layout

typedef struct {
    f64 x, y, width, height;
} sw_rect;

b8 sw_set_class(sw_node node, const c8* name, b8 enabled);
b8 sw_toggle_class(sw_node node, const c8* name);
b8 sw_set_style(sw_node node, const c8* property, const c8* value);
sw_rect sw_bounds(sw_node node);
b8 sw_set_hidden(sw_node node, b8 hidden);
b8 sw_scroll_into_view(sw_node node, b8 smooth);
sw_node sw_active_element(void);

////////////////
//~ Events and Input

typedef struct {
    const c8* type;
    sw_node target;
    sw_node current;
    const c8* key;
    const c8* id;
    f64 x, y, dx, dy;
    i32 pointer_id, button;
    b8 shift, ctrl, alt, meta;
    sw_node related, submitter;
    const c8* code;
    b8 repeat, composing;
} sw_event;

typedef b8 (*sw_event_fn)(const sw_event* event, void* ctx);

typedef struct {
    const c8* type;
    const c8* selector;
    b8 capture, passive, once;
    sw_event_fn fn;
    void* ctx;
} sw_listener_desc;

sw_handle sw_on(const c8* event, const c8* selector, sw_event_fn fn, void* ctx);
sw_handle sw_listen(sw_node root, const sw_listener_desc* desc);
b8 sw_emit(sw_node node, const c8* type, b8 bubbles);
b8 sw_capture_pointer(sw_node node, i32 pointer_id, b8 capture);
b8 sw_focus(sw_node node);

////////////////
//~ Page Behaviors

typedef struct {
    const c8* forms;
    const c8* tabs;
    const c8* menus;
    const c8* comboboxes;
    const c8* trees;
    const c8* tables;
    u32 search_delay_ms;
    sw_result_fn done;
    void* ctx;
    const sw_translator* translator;
    const c8* lang;
} sw_ui_desc;

sw_handle sw_ui(sw_node root, const sw_ui_desc* desc);

////////////////
//~ Translation

b8 sw_set_language(sw_node root, const c8* lang);
const c8* sw_get_language(sw_node root);

////////////////
//~ Forms and Validation

sw_node sw_field(sw_node form, const c8* name);
b8 sw_submit(sw_node form, sw_node submitter);
b8 sw_reset(sw_node form);
b8 sw_validate(sw_node form);
b8 sw_field_error(sw_node field, const c8* message);
b8 sw_checked(sw_node field);
b8 sw_set_checked(sw_node field, b8 checked);
b8 sw_set_disabled(sw_node field, b8 disabled);
b8 sw_dirty(sw_node form);
b8 sw_mark_clean(sw_node form);
b8 sw_picker(sw_node field);

////////////////
//~ Dialogs and Notifications

b8 sw_show_modal(sw_node dialog);
b8 sw_close_modal(sw_node dialog);
void sw_notify(const c8* message, u32 duration_ms);
b8 sw_set_open(sw_node node, b8 open);
b8 sw_is_open(sw_node node);
sw_handle sw_confirm(sw_node dialog, void (*done)(b8 accepted, void* ctx), void* ctx);

////////////////
//~ Tabs

b8 sw_tabs(sw_node tablist);
b8 sw_select_tab(sw_node tabs, const c8* panel_id);

////////////////
//~ Lists and Tables

typedef struct {
    sw_node root, container;
    sw_id id;
    sz index;
    const c8* column;
} sw_cell;

typedef struct {
    b8 (*render)(const sw_cell* cell, void* ctx);
    i32 (*compare)(sw_id a, sw_id b, const c8* column, void* ctx);
    b8 (*matches)(sw_id id, const c8* query, void* ctx);
    f64 row_height;
    sz overscan;
    void* ctx;
} sw_rows_desc;

b8 sw_rows(sw_node root, const sw_rows_desc* desc);
b8 sw_set_rows(sw_node root, const sw_id* ids, sz count);
b8 sw_update_row(sw_node root, sw_id id);
b8 sw_filter(sw_node root, const c8* query);
b8 sw_sort(sw_node root, const c8* column, b8 descending);
b8 sw_paginate(sw_node root, sz offset, sz limit);

////////////////
//~ Calendar

typedef struct {
    i64 start_ms;
    i64 end_ms;
} sw_range;

typedef enum {
    SW_DAY,
    SW_WEEK,
    SW_MONTH,
    SW_AGENDA
} sw_calendar_view;

typedef enum {
    SW_DEFAULT,
    SW_ACCEPT,
    SW_REJECT,
    SW_PENDING
} sw_decision;

typedef struct {
    sw_id id, resource;
    sw_range range;
    const c8* title;
    const c8* href;
    const c8* class_name;
    b8 all_day, read_only;
} sw_calendar_item;

typedef struct {
    sw_id id;
    const c8* label;
} sw_resource;

typedef struct {
    sw_id resource;
    u8 weekdays;
    u16 start_minute, end_minute;
} sw_work_hours;

////////////////
//~ Calendar Events

typedef enum {
    SW_CALENDAR_SELECT,
    SW_CALENDAR_OPEN,
    SW_CALENDAR_MOVE,
    SW_CALENDAR_RESIZE,
    SW_CALENDAR_RANGE
} sw_calendar_action;

typedef struct {
    sw_calendar_action action;
    sw_node calendar;
    sw_node item;
    sw_range previous;
    sw_range range;
    sw_handle change;
    sw_id id, previous_resource, resource;
} sw_calendar_event;

typedef sw_decision (*sw_calendar_fn)(const sw_calendar_event* event, void* ctx);

////////////////
//~ Calendar Rendering

typedef struct {
    sw_node root, container;
    const c8* part;
    sw_range segment;
    const sw_calendar_item* item;
    const sw_resource* resource;
} sw_calendar_part;

////////////////
//~ Calendar Configuration

typedef struct {
    sw_calendar_view view;
    u32 slot_minutes;
    const c8* time_zone;
    const c8* locale;
    const c8* source_url;
    b8 movable, resizable;
    sw_calendar_fn on_event;
    sw_result_fn on_load;
    void* ctx;
    u8 first_weekday;
    u16 start_minute, end_minute;
    u32 agenda_days, snap_minutes;
    const c8* item_selector;
    b8 (*read)(sw_node node, sw_calendar_item* out, void* ctx);
    b8 (*render)(const sw_calendar_part* part, void* ctx);
    b8 (*allow)(const sw_calendar_event* event, void* ctx);
} sw_calendar_desc;

b8 sw_calendar(sw_node root, const sw_calendar_desc* desc);

////////////////
//~ Calendar Navigation

b8 sw_calendar_show(sw_node calendar, sw_calendar_view view, i64 anchor_ms);
b8 sw_calendar_move(sw_node calendar, i32 periods);
b8 sw_calendar_range(sw_node calendar, sw_range* out);

////////////////
//~ Calendar Items

b8 sw_calendar_resolve(sw_handle change, b8 accepted);
b8 sw_calendar_set_items(sw_node root, const sw_calendar_item* items, sz count);
b8 sw_calendar_put(sw_node root, const sw_calendar_item* item);
b8 sw_calendar_get(sw_node root, sw_id id, sw_calendar_item* out);
b8 sw_calendar_remove(sw_node root, sw_id id);
b8 sw_calendar_set_range(sw_node root, sw_id id, sw_range range);

////////////////
//~ Calendar Resources

b8 sw_calendar_set_resources(sw_node root, const sw_resource* resources, sz count);
b8 sw_calendar_set_hours(sw_node root, const sw_work_hours* hours, sz count);

////////////////
//~ HTTP and HTML Loading

typedef struct {
    const c8* name;
    const c8* value;
} sw_header;

typedef enum {
    SW_REPLACE_CHILDREN, SW_APPEND, SW_PREPEND, SW_REPLACE_NODE
} sw_swap;

typedef struct {
    const c8* url;
    const c8* method;
    const c8* mime;
    const void* data;
    sz size;
    sw_node form;
    sw_node submitter;
    u32 timeout_ms;
    sz max_bytes;
    sw_result_fn done;
    void* ctx;
    sw_node owner, target;
    sw_swap swap;
    const sw_header* headers;
    sz header_count;
    b8 (*prepare)(sw_node fragment, void* ctx);
    b8 (*chunk)(const void* data, sz size, void* ctx);
    void (*progress)(u64 received, u64 total, void* ctx);
} sw_fetch_desc;

sw_handle sw_fetch(const sw_fetch_desc* desc);
sw_handle sw_load_html(sw_node target, const c8* url, sw_result_fn done, void* ctx);
const c8* sw_response_header(const sw_result* result, const c8* name);

////////////////
//~ Timers and Animation Frames

typedef void (*sw_tick_fn)(f64 now_ms, void* ctx);

sw_handle sw_timeout(u32 ms, sw_tick_fn fn, void* ctx);
sw_handle sw_interval(u32 ms, sw_tick_fn fn, void* ctx);
sw_handle sw_frame(sw_tick_fn fn, void* ctx);
sw_handle sw_debounce(sw_node owner, const c8* key, u32 ms, sw_tick_fn fn, void* ctx);

////////////////
//~ Navigation and URLs

b8 sw_navigate(const c8* url, b8 replace);
const c8* sw_query(const c8* name);
b8 sw_set_query(sw_node link, const c8* name, const c8* value);
const c8* sw_url_query(const c8* url, const c8* name, const c8* value);
b8 sw_history_push(const c8* url);
b8 sw_history_replace(const c8* url);

////////////////
//~ Storage

typedef enum {
    SW_LOCAL,
    SW_SESSION
} sw_storage;

const c8* sw_storage_get(sw_storage store, const c8* key);
b8 sw_storage_set(sw_storage store, const c8* key, const c8* value);

////////////////
//~ Clipboard

sw_handle sw_clipboard_read(sw_result_fn done, void* ctx);
sw_handle sw_clipboard_write(const c8* text, sw_result_fn done, void* ctx);

////////////////
//~ Files

sw_handle sw_read_file(sw_node input, sz index, sw_result_fn done, void* ctx);
b8 sw_download(const c8* name, const c8* mime, const void* data, sz size);

////////////////
//~ WebSockets and Server-Sent Events

sw_handle sw_socket_open(const c8* url, sw_result_fn receive, void* ctx);
b8 sw_socket_send(sw_handle socket, const void* data, sz size, b8 binary);
sw_handle sw_event_source(const c8* url, sw_result_fn receive, void* ctx);

#ifdef __cplusplus
}
#endif

#endif
