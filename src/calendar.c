#include "client.h"

#include <stdlib.h>
#include <string.h>

#define DAY_LIMIT 3660
#define TIME_LIMIT 8640000000000000LL
#define MINUTE 60000LL

typedef struct {
    sw_calendar_item item;
    sw_node source;
    i32 lane;
    b8 edited;
    sw_calendar_event pending;
} entry;

typedef struct {
    sw_node root;
    sw_calendar_desc desc;
    sw_range visible;
    f64* days;
    i32 count, first;
    entry* entries;
    sz length;
    sw_resource* resources;
    sz resource_count;
    sw_work_hours* hours;
    sz hour_count;
    b8 busy, destroyed;
} calendar;

extern u32 sw_client_check(i32 result);
extern i32 sw_calendar_mount(sw_node root, calendar* state, const c8* zone, const c8* locale,
                             const c8* source, const c8* selector, b8 movable, u32 snap);
extern i32 sw_calendar_state(sw_node root);
extern i32 sw_calendar_drop(sw_node root);
extern i32 sw_calendar_commit(sw_node root, sw_node grid);
extern i32 sw_calendar_modified(sw_node root);
extern i32 sw_calendar_dates(sw_node root, f64 anchor, i32 months, i32 days, i32 week,
                             b8 month, f64* dates, i32 count, i32* weekday);
extern i32 sw_calendar_collect(sw_node root, sw_node content);
extern i32 sw_calendar_node(sw_node root, sz index, f64* start, f64* end);
extern i32 sw_calendar_url(const c8* url);
extern i32 sw_calendar_day(sw_node root, sw_node section, f64 start, f64 end, i32 step,
                           i32 from, i32 until, i32 resource, const c8* label, b8 custom);
extern i32 sw_calendar_place(sw_node root, sw_node section, sz index, u32 low, u32 high, sw_node source,
                             f64 start, f64 end,
                             const c8* title, const c8* href, const c8* classes, b8 all_day,
                             b8 read_only, b8 continuation, sw_handle change, b8 resize, b8 edited, b8 custom);
extern i32 sw_calendar_request(sw_node root, f64 start, f64 end, sw_result_fn done, void* ctx);
extern i32 sw_calendar_change(sw_node root, sw_node item);
extern i32 sw_calendar_pending(sw_handle change);
extern i32 sw_calendar_clock(sw_node root, f64 time);
extern f64 sw_calendar_now(void);

static calendar* lookup(sw_node root) {
    return (calendar*)(uptr)sw_client_check(sw_calendar_state(root));
}

static calendar* edit(sw_node root) {
    calendar* state = lookup(root);
    if (state && state->busy) {
        sw_client_check(-SW_BUSY);
        return NULL;
    }
    return state;
}

static b8 valid(sw_range range) {
    return range.start_ms >= -TIME_LIMIT && range.end_ms <= TIME_LIMIT && range.start_ms < range.end_ms;
}

static entry* find(calendar* state, sw_id id) {
    for (sz i = 0; i < state->length; ++i)
        if (state->entries[i].item.id == id) return &state->entries[i];
    return NULL;
}

static b8 pending(const calendar* state) {
    for (sz i = 0; i < state->length; ++i)
        if (state->entries[i].pending.change) return true;
    return false;
}

static c8* copy(const c8* text) {
    if (!text) return NULL;
    c8* result = malloc(strlen(text) + 1);
    if (result) strcpy(result, text);
    return result;
}

static void clear_entry(entry* value) {
    free((void*)value->item.title);
    free((void*)value->item.href);
    free((void*)value->item.class_name);
    if (value->source) sw_remove(value->source);
}

static void clear_entries(entry* values, sz count) {
    for (sz i = 0; i < count; ++i) clear_entry(&values[i]);
    free(values);
}

static void clear_resources(sw_resource* values, sz count) {
    for (sz i = 0; i < count; ++i) free((void*)values[i].label);
    free(values);
}

static i32 copy_entry(entry* out, const sw_calendar_item* item) {
    if (!item || !item->id || !valid(item->range)) return -SW_INVALID;
    if (item->href) {
        const i32 rc = sw_calendar_url(item->href);
        if (rc < 0) return rc;
    }
    out->item = *item;
    out->item.title = copy(item->title);
    out->item.href = copy(item->href);
    out->item.class_name = copy(item->class_name);
    if ((item->title && !out->item.title) || (item->href && !out->item.href) ||
        (item->class_name && !out->item.class_name)) {
        clear_entry(out);
        *out = (entry){0};
        return -SW_LIMIT;
    }
    return 1;
}

void sw_client_calendar_destroy(calendar* state) {
    state->destroyed = true;
    if (state->busy) return;
    clear_entries(state->entries, state->length);
    clear_resources(state->resources, state->resource_count);
    free(state->hours);
    free(state->days);
    free(state);
}

static i32 finish(calendar* state, i32 rc) {
    state->busy = false;
    if (!state->destroyed) return rc;
    sw_client_calendar_destroy(state);
    return -SW_STALE;
}

static i32 by_id(const void* a, const void* b) {
    const entry *left = a, *right = b;
    return (left->item.id > right->item.id) - (left->item.id < right->item.id);
}

static i32 by_time(const void* a, const void* b) {
    const sw_range left = ((const entry*)a)->item.range, right = ((const entry*)b)->item.range;
    if (left.start_ms != right.start_ms) return left.start_ms < right.start_ms ? -1 : 1;
    if (left.end_ms != right.end_ms) return left.end_ms < right.end_ms ? -1 : 1;
    return by_id(a, b);
}

static i32 replace_items(calendar* state, const sw_calendar_item* items, sz count, sw_node content) {
    if (pending(state)) return -SW_BUSY;
    if (content) {
        const i32 result = sw_calendar_collect(state->root, content);
        if (result < 0) return result;
        count = (sz)result;
    }
    if (count > SIZE_MAX / sizeof(entry)) return -SW_LIMIT;
    entry* values = count ? calloc(count, sizeof(*values)) : NULL;
    if (count && !values) return -SW_LIMIT;
    i32 rc = 1;
    for (sz i = 0; i < count; ++i) {
        if (content) {
            f64 start = 0, end = 0;
            const i32 node = sw_calendar_node(state->root, i, state->desc.read ? NULL : &start, &end);
            if (node < 0) { rc = node; break; }
            sw_calendar_item item = {0};
            if (state->desc.read) {
                if (!state->desc.read((sw_node)node, &item, state->desc.ctx) || state->destroyed) {
                    rc = -SW_CONTENT;
                    break;
                }
            } else {
                item.id = (sw_node)node;
                item.range = (sw_range){(i64)start, (i64)end};
                item.href = sw_get_attr((sw_node)node, "href");
                item.title = sw_get_attr((sw_node)node, "title");
                if (!item.title) item.title = sw_text((sw_node)node);
                item.class_name = sw_get_attr((sw_node)node, "class");
                values[i].source = sw_clone((sw_node)node, true);
                if (!values[i].source) { rc = -SW_LIMIT; break; }
            }
            rc = copy_entry(&values[i], &item);
            if (rc == -SW_INVALID) rc = -SW_CONTENT;
        } else rc = copy_entry(&values[i], &items[i]);
        if (rc < 0) break;
    }
    if (rc > 0 && count > 1) {
        qsort(values, count, sizeof(*values), by_id);
        for (sz i = 1; i < count; ++i) {
            if (values[i - 1].item.id == values[i].item.id) { rc = content ? -SW_CONTENT : -SW_INVALID; break; }
        }
    }
    if (rc < 0) {
        clear_entries(values, count);
        return rc;
    }
    clear_entries(state->entries, state->length);
    state->entries = values;
    state->length = count;
    return 1;
}

static i32 lane(const calendar* state, sw_id id) {
    if (id) for (sz i = 0; i < state->resource_count; ++i)
        if (state->resources[i].id == id) return (i32)i;
    return -1;
}

static b8 working(const calendar* state, sw_id resource, i32 weekday, i32 start, i32 end) {
    if (!state->hour_count) return true;
    for (sz i = 0; i < state->hour_count; ++i) {
        const sw_work_hours* hours = &state->hours[i];
        if (hours->resource && hours->resource != resource) continue;
        if ((hours->weekdays & (1u << (weekday - 1))) && start >= hours->start_minute &&
            end <= hours->end_minute) return true;
    }
    return false;
}

b8 sw_client_calendar_working(calendar* state, i32 resource, i32 weekday, i32 start, i32 end) {
    return working(state, resource < 0 ? 0 : state->resources[resource].id, weekday, start, end);
}

i32 sw_client_calendar_part(calendar* state, sw_node container, i32 kind, f64 start, f64 end,
                            i32 index, i32 resource) {
    static const c8* names[] = {"day", "resource", "slot", "item", "resize"};
    const sw_calendar_part part = {
        .root = state->root, .container = container, .part = names[kind], .segment = {(i64)start, (i64)end},
        .item = index < 0 ? NULL : &state->entries[index].item,
        .resource = resource < 0 ? NULL : &state->resources[resource]
    };
    const b8 handled = state->desc.render(&part, state->desc.ctx);
    if (state->destroyed || !sw_valid(container)) return -SW_STALE;
    return handled;
}

static sw_node element(sw_node parent, const c8* tag, const c8* name) {
    const sw_node node = sw_create(tag);
    if (!node) return 0;
    if (!sw_set_class(node, name, true) || (parent && !sw_append(parent, node))) {
        sw_remove(node);
        return 0;
    }
    return node;
}

static i32 render(calendar* state) {
    static const c8* views[] = {"sw-day", "sw-week", "sw-month", "sw-agenda"};
    const sw_calendar_desc* desc = &state->desc;
    const sw_node grid = element(0, "div", "sw-calendar");
    if (!grid) return -SW_LIMIT;
    sw_set_class(grid, views[desc->view], true);
    sw_set_attr(grid, "role", "group");
    sw_set_style(grid, "display", "grid");
    if (desc->view == SW_MONTH)
        sw_set_style(grid, "grid-template-columns", "repeat(7, minmax(0, 1fr))");
    else if (desc->view == SW_WEEK)
        sw_set_style(grid, "grid-template-columns", "var(--sw-gutter, 3.75rem) repeat(7, minmax(0, 1fr))");
    else if (desc->view == SW_DAY)
        sw_set_style(grid, "grid-template-columns", "var(--sw-gutter, 3.75rem) minmax(0, 1fr)");
    else
        sw_set_style(grid, "grid-template-columns", "minmax(0, 1fr)");
    if (state->length > 1) qsort(state->entries, state->length, sizeof(entry), by_time);
    const i32 step = desc->view == SW_WEEK || desc->view == SW_DAY ? (i32)desc->slot_minutes : 0;
    const b8 custom = desc->render != NULL;
    b8 unassigned = !state->resource_count;
    for (sz i = 0; i < state->length; ++i) {
        entry* value = &state->entries[i];
        const sw_id resource = value->pending.change ? value->pending.resource : value->item.resource;
        const sw_range range = value->pending.change ? value->pending.range : value->item.range;
        value->lane = lane(state, resource);
        if (value->lane < 0 && range.start_ms < state->visible.end_ms && range.end_ms > state->visible.start_ms)
            unassigned = true;
    }
    i32 rc = 1;
    for (i32 day = 0; day < state->count && rc > 0; ++day) {
        const i64 start = (i64)state->days[day], end = (i64)state->days[day + 1];
        const sw_node date = element(grid, "section", "sw-date");
        if (!date) { rc = -SW_LIMIT; break; }
        if (!day && desc->view == SW_MONTH) {
            const c8 column[] = {(c8)('0' + state->first), 0};
            sw_set_style(date, "grid-column-start", column);
        }
        for (i32 r = unassigned ? -1 : 0; r < (i32)state->resource_count && rc > 0; ++r) {
            const sw_node section = state->resource_count ? element(date, "div", "sw-resource") : date;
            if (!section) { rc = -SW_LIMIT; break; }
            rc = sw_calendar_day(state->root, section, (f64)start, (f64)end, step, desc->start_minute,
                desc->end_minute, r, r < 0 ? NULL : state->resources[r].label, custom);
            for (sz i = 0; i < state->length && rc > 0; ++i) {
                const entry* value = &state->entries[i];
                const sw_calendar_item* item = &value->item;
                const sw_range range = value->pending.change ? value->pending.range : item->range;
                if (range.start_ms >= end || range.end_ms <= start || value->lane != r) continue;
                const b8 continuation = range.start_ms < start;
                rc = sw_calendar_place(state->root, section, i, (u32)item->id, (u32)(item->id >> 32), value->source,
                    (f64)range.start_ms, (f64)range.end_ms, item->title, item->href, item->class_name, item->all_day,
                    item->read_only, continuation, value->pending.change,
                    desc->resizable && !item->read_only, value->edited, custom);
            }
        }
    }
    if (rc > 0) rc = sw_calendar_commit(state->root, grid);
    if (rc < 0) sw_remove(grid);
    return rc;
}

static i32 redraw(calendar* state) {
    state->busy = true;
    return finish(state, render(state));
}

static i32 changed(calendar* state) {
    sw_calendar_modified(state->root);
    return redraw(state);
}

i32 sw_client_calendar_load(calendar* state, sw_node content) {
    if (state->busy) return -SW_BUSY;
    state->busy = true;
    const i32 rc = replace_items(state, NULL, 0, content);
    return finish(state, rc < 0 ? rc : render(state));
}

i32 sw_client_calendar_refresh(calendar* state) {
    if (state->busy) return -SW_BUSY;
    return redraw(state);
}

static i32 show(calendar* state, sw_calendar_view view, i64 anchor, i32 periods) {
    if ((u32)view > SW_AGENDA || anchor < -TIME_LIMIT || anchor > TIME_LIMIT) return -SW_INVALID;
    sw_calendar_desc* desc = &state->desc;
    const b8 month = view == SW_MONTH;
    const i32 span = view == SW_DAY ? 1 : month ? 31 : view == SW_WEEK ? 7 : (i32)desc->agenda_days;
    if (!month && (periods > INT32_MAX / span || periods < INT32_MIN / span)) return -SW_LIMIT;
    f64* dates = malloc(((sz)span + 1) * sizeof(*dates));
    if (!dates) return -SW_LIMIT;
    i32 weekday;
    const i32 count = sw_calendar_dates(state->root, (f64)anchor, month ? periods : 0, month ? 0 : periods * span,
        view == SW_WEEK ? desc->first_weekday : 0, month, dates, span, &weekday);
    if (count < 0) { free(dates); return count; }
    const sw_range previous = state->visible;
    free(state->days);
    state->days = dates;
    desc->view = view;
    state->count = count;
    state->first = (weekday - desc->first_weekday + 7) % 7 + 1;
    state->visible = (sw_range){(i64)dates[0], (i64)dates[count]};
    const i32 rc = redraw(state);
    if (rc < 0) return rc;
    const i32 load = sw_calendar_request(state->root, dates[0], dates[count], desc->on_load, desc->ctx);
    if (load < 0) return load;
    if (desc->on_event && (previous.start_ms != state->visible.start_ms || previous.end_ms != state->visible.end_ms)) {
        const sw_calendar_event event = {
            .action = SW_CALENDAR_RANGE, .calendar = state->root, .previous = previous, .range = state->visible
        };
        desc->on_event(&event, desc->ctx);
    }
    return 1;
}

b8 sw_calendar(sw_node root, const sw_calendar_desc* desc) {
    sw_calendar_desc config = desc ? *desc : (sw_calendar_desc){.view = SW_MONTH};
    if (!config.slot_minutes) config.slot_minutes = 30;
    if (!config.snap_minutes) config.snap_minutes = config.slot_minutes;
    if (!config.agenda_days) config.agenda_days = 7;
    if (!config.first_weekday) config.first_weekday = 1;
    if (!config.end_minute) config.end_minute = 1440;
    if ((u32)config.view > SW_AGENDA || config.slot_minutes > 1440 || config.snap_minutes > 1440 ||
        config.first_weekday > 7 || config.start_minute >= config.end_minute || config.end_minute > 1440)
        return sw_client_check(-SW_INVALID);
    if (config.agenda_days > DAY_LIMIT) return sw_client_check(-SW_LIMIT);
    calendar* state = calloc(1, sizeof(*state));
    if (!state) return sw_client_check(-SW_LIMIT);
    state->root = root;
    state->desc = config;
    i32 rc = sw_calendar_mount(root, state, config.time_zone, config.locale, config.source_url,
        config.item_selector, config.movable, config.snap_minutes);
    if (rc < 0) {
        free(state);
        return sw_client_check(rc);
    }
    state->busy = true;
    rc = finish(state, replace_items(state, NULL, 0, root));
    if (rc > 0) rc = show(state, config.view, (i64)sw_calendar_now(), 0);
    if (rc < 0 && sw_calendar_state(root) > 0) sw_calendar_drop(root);
    return sw_client_check(rc);
}

b8 sw_calendar_show(sw_node root, sw_calendar_view view, i64 anchor_ms) {
    calendar* state = edit(root);
    return state && sw_client_check(show(state, view, anchor_ms, 0));
}

b8 sw_calendar_move(sw_node root, i32 periods) {
    calendar* state = edit(root);
    return state && sw_client_check(show(state, state->desc.view, state->visible.start_ms, periods));
}

b8 sw_calendar_range(sw_node root, sw_range* out) {
    if (!out) return sw_client_check(-SW_INVALID);
    const calendar* state = lookup(root);
    if (!state) return false;
    *out = state->visible;
    return true;
}

b8 sw_calendar_set_items(sw_node root, const sw_calendar_item* items, sz count) {
    if (count && !items) return sw_client_check(-SW_INVALID);
    calendar* state = edit(root);
    if (!state) return false;
    const i32 rc = replace_items(state, items, count, 0);
    return sw_client_check(rc < 0 ? rc : changed(state));
}

b8 sw_calendar_put(sw_node root, const sw_calendar_item* item) {
    if (!item) return sw_client_check(-SW_INVALID);
    calendar* state = edit(root);
    if (!state) return false;
    entry* old = find(state, item->id);
    if (old && old->pending.change) return sw_client_check(-SW_BUSY);
    entry value = {0};
    const i32 rc = copy_entry(&value, item);
    if (rc < 0) return sw_client_check(rc);
    if (old) {
        clear_entry(old);
        *old = value;
    } else {
        entry* next = state->length >= SIZE_MAX / sizeof(entry) ? NULL :
            realloc(state->entries, (state->length + 1) * sizeof(entry));
        if (!next) { clear_entry(&value); return sw_client_check(-SW_LIMIT); }
        state->entries = next;
        next[state->length++] = value;
    }
    return sw_client_check(changed(state));
}

b8 sw_calendar_get(sw_node root, sw_id id, sw_calendar_item* out) {
    if (!out || !id) return sw_client_check(-SW_INVALID);
    calendar* state = lookup(root);
    if (!state) return false;
    const entry* value = find(state, id);
    if (!value) return sw_client_check(-SW_MISSING);
    *out = value->item;
    return true;
}

b8 sw_calendar_remove(sw_node root, sw_id id) {
    if (!id) return sw_client_check(-SW_INVALID);
    calendar* state = edit(root);
    if (!state) return false;
    entry* value = find(state, id);
    if (!value) return sw_client_check(-SW_MISSING);
    if (value->pending.change) return sw_client_check(-SW_BUSY);
    clear_entry(value);
    *value = state->entries[--state->length];
    return sw_client_check(changed(state));
}

b8 sw_calendar_set_range(sw_node root, sw_id id, sw_range range) {
    if (!id || !valid(range)) return sw_client_check(-SW_INVALID);
    calendar* state = edit(root);
    if (!state) return false;
    entry* value = find(state, id);
    if (!value) return sw_client_check(-SW_MISSING);
    if (value->pending.change) return sw_client_check(-SW_BUSY);
    value->item.range = range;
    value->edited = true;
    return sw_client_check(changed(state));
}

b8 sw_calendar_set_resources(sw_node root, const sw_resource* resources, sz count) {
    calendar* state = edit(root);
    if (!state) return false;
    if (count && !resources) return sw_client_check(-SW_INVALID);
    if (count > SIZE_MAX / sizeof(sw_resource)) return sw_client_check(-SW_LIMIT);
    sw_resource* values = count ? calloc(count, sizeof(*values)) : NULL;
    if (count && !values) return sw_client_check(-SW_LIMIT);
    for (sz i = 0; i < count; ++i) {
        b8 ok = resources[i].id && resources[i].label;
        for (sz j = 0; j < i && ok; ++j) ok = values[j].id != resources[i].id;
        if (!ok) { clear_resources(values, i); return sw_client_check(-SW_INVALID); }
        values[i] = (sw_resource){resources[i].id, copy(resources[i].label)};
        if (!values[i].label) { clear_resources(values, i); return sw_client_check(-SW_LIMIT); }
    }
    clear_resources(state->resources, state->resource_count);
    state->resources = values;
    state->resource_count = count;
    return sw_client_check(redraw(state));
}

b8 sw_calendar_set_hours(sw_node root, const sw_work_hours* hours, sz count) {
    calendar* state = edit(root);
    if (!state) return false;
    if (count && !hours) return sw_client_check(-SW_INVALID);
    if (count > SIZE_MAX / sizeof(*hours)) return sw_client_check(-SW_LIMIT);
    for (sz i = 0; i < count; ++i) {
        if (!hours[i].weekdays || hours[i].weekdays > 127 || hours[i].start_minute >= hours[i].end_minute ||
            hours[i].end_minute > 1440) return sw_client_check(-SW_INVALID);
    }
    sw_work_hours* values = count ? malloc(count * sizeof(*values)) : NULL;
    if (count && !values) return sw_client_check(-SW_LIMIT);
    if (count) memcpy(values, hours, count * sizeof(*values));
    free(state->hours);
    state->hours = values;
    state->hour_count = count;
    return sw_client_check(redraw(state));
}

static entry* change_entry(calendar* state, sw_handle change) {
    for (sz i = 0; i < state->length; ++i)
        if (state->entries[i].pending.change == change) return &state->entries[i];
    return NULL;
}

void sw_client_calendar_cancel(calendar* state, sw_handle change) {
    entry* value = change_entry(state, change);
    if (value) value->pending = (sw_calendar_event){0};
}

b8 sw_calendar_resolve(sw_handle change, b8 accepted) {
    calendar* state = (calendar*)(uptr)sw_client_check(sw_calendar_pending(change));
    if (!state) return false;
    if (state->busy) return sw_client_check(-SW_BUSY);
    entry* value = change_entry(state, change);
    if (!value) return sw_client_check(-SW_STALE);
    const sw_calendar_event event = value->pending;
    sw_cancel(change);
    if (accepted) {
        value->item.range = event.range;
        value->item.resource = event.resource;
        value->edited = true;
    }
    return sw_client_check(changed(state));
}

static b8 permitted(calendar* state, const sw_calendar_event* event, b8 all_day) {
    if (state->hour_count && !all_day && event->action != SW_CALENDAR_OPEN) {
        const i32 start = sw_calendar_clock(state->root, (f64)event->range.start_ms);
        const i32 end = sw_calendar_clock(state->root, (f64)(event->range.end_ms - 1));
        if (start < 0 || end < 0 || start / 1440 != end / 1440 ||
            event->range.end_ms - event->range.start_ms > 26 * 3600000LL ||
            !working(state, event->resource, start / 1440, start % 1440, end % 1440 + 1)) return false;
    }
    if (!state->desc.allow) return true;
    state->busy = true;
    const b8 allowed = state->desc.allow(event, state->desc.ctx);
    return finish(state, allowed) > 0;
}

b8 sw_client_calendar_input(calendar* state, sw_node node, u32 low, u32 high, i32 resource,
                            b8 resize, f64 start, f64 end, b8 activate, b8 day) {
    if (state->busy || state->destroyed || resource >= (i32)state->resource_count)
        return true;
    const sw_calendar_desc* desc = &state->desc;
    sw_calendar_event event = {
        .calendar = state->root, .item = node, .action = SW_CALENDAR_SELECT,
        .resource = resource < 0 ? 0 : state->resources[resource].id,
        .range = {(i64)start, (i64)end}
    };
    entry* value = node ? find(state, ((sw_id)high << 32) | low) : NULL;
    if (node && !value) return true;
    if (value) {
        const sw_calendar_item* item = &value->item;
        event.id = item->id;
        event.previous_resource = item->resource;
        event.previous = item->range;
        if (activate) {
            event.action = SW_CALENDAR_OPEN;
            event.range = item->range;
            event.resource = item->resource;
        } else {
            if (item->read_only || (resize ? !desc->resizable : !desc->movable)) return false;
            if (value->pending.change) return true;
            event.action = resize ? SW_CALENDAR_RESIZE : SW_CALENDAR_MOVE;
            if (resize || !state->resource_count) event.resource = item->resource;
            if (event.range.start_ms == item->range.start_ms && event.range.end_ms == item->range.end_ms &&
                event.resource == item->resource) return true;
        }
    }
    if (!valid(event.range) || !permitted(state, &event, value ? value->item.all_day : day)) return true;
    if (value && !activate) {
        event.change = sw_client_check(sw_calendar_change(state->root, node));
        if (!event.change) return true;
        value->pending = event;
    }
    const sw_decision decision = desc->on_event ? desc->on_event(&event, desc->ctx) : SW_DEFAULT;
    if (!event.change) return decision != SW_DEFAULT;
    if (decision != SW_PENDING && sw_calendar_pending(event.change) > 0)
        sw_calendar_resolve(event.change, decision == SW_ACCEPT || decision == SW_DEFAULT);
    return true;
}
