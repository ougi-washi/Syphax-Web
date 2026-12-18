#include "client.h"

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    sw_node root;
    sw_rows_desc desc;
    sw_id *ids, *view, *scratch;
    sz count, visible, offset, limit;
    c8 *query, *column;
    b8 descending, busy, destroyed;
} rows;

extern u32 sw_client_check(i32 result);
extern i32 sw_rows_mount(sw_node root, rows* state, f64 height, sz overscan);
extern i32 sw_rows_state(sw_node root);
extern i32 sw_rows_render(sw_node root, sz count, const c8* column, b8 descending, i32 update);

static rows* lookup(sw_node root) {
    rows* state = (rows*)(uptr)sw_client_check(sw_rows_state(root));
    if (state && state->busy) {
        sw_client_check(-SW_BUSY);
        return NULL;
    }
    return state;
}

void sw_client_rows_destroy(rows* state) {
    state->destroyed = true;
    if (state->busy) return;
    free(state->ids);
    free(state->query);
    free(state->column);
    free(state);
}

static i32 numeric(const void* left, const void* right) {
    const sw_id a = *(const sw_id*)left, b = *(const sw_id*)right;
    return (a > b) - (a < b);
}

static void sort(rows* state, sz start, sz end) {
    if (end - start < 2 || state->destroyed) return;
    const sz mid = start + (end - start) / 2;
    sort(state, start, mid);
    sort(state, mid, end);
    sz left = start, right = mid;
    for (sz i = start; i < end && !state->destroyed; ++i) {
        b8 first = right == end;
        if (!first && left < mid) {
            const sw_id a = state->view[left], b = state->view[right];
            const i32 cmp = state->desc.compare ? state->desc.compare(a, b, state->column, state->desc.ctx)
                                                   : numeric(&a, &b);
            first = state->descending ? cmp >= 0 : cmp <= 0;
        }
        state->scratch[i] = state->view[first ? left++ : right++];
    }
    if (!state->destroyed) memcpy(state->view + start, state->scratch + start, (end - start) * sizeof(sw_id));
}

static b8 matches(rows* state, sw_id id) {
    if (!state->query) return true;
    if (state->desc.matches) return state->desc.matches(id, state->query, state->desc.ctx);
    c8 text[24];
    snprintf(text, sizeof(text), "%" PRIu64, id);
    return strstr(text, state->query) != NULL;
}

i32 sw_client_rows_cell(rows* state, sw_node container, sz index, const c8* column) {
    if (state->destroyed || !state->busy || index >= state->visible - state->offset) return -SW_STALE;
    const sz position = state->offset + index;
    const sw_cell cell = {state->root, container, state->view[position], position, column};
    const b8 handled = state->desc.render && state->desc.render(&cell, state->desc.ctx);
    if (state->destroyed || !sw_valid(container)) return -SW_STALE;
    if (!handled) {
        c8 text[24];
        snprintf(text, sizeof(text), "%" PRIu64, cell.id);
        if (!sw_set_text(container, text)) return -(i32)sw_last_error();
    }
    return 1;
}

static i32 render(rows* state, b8 rebuild, i32 update) {
    if (state->busy) return -SW_BUSY;
    state->busy = true;
    if (rebuild) {
        state->visible = 0;
        for (sz i = 0; i < state->count && !state->destroyed; ++i) {
            if (matches(state, state->ids[i])) state->view[state->visible++] = state->ids[i];
        }
        if (state->column) sort(state, 0, state->visible);
    }
    sz count = state->visible > state->offset ? state->visible - state->offset : 0;
    if (state->limit && count > state->limit) count = state->limit;
    const i32 rc = state->destroyed ? -SW_STALE :
        sw_rows_render(state->root, count, state->column, state->descending, update);
    state->busy = false;
    if (state->destroyed) {
        sw_client_rows_destroy(state);
        return -SW_STALE;
    }
    return rc;
}

i32 sw_client_rows_refresh(rows* state, b8 rebuild) {
    return render(state, rebuild, -1);
}

b8 sw_rows(sw_node root, const sw_rows_desc* desc) {
    const sw_rows_desc defaults = {0};
    if (!desc) desc = &defaults;
    if (!isfinite(desc->row_height) || desc->row_height < 0 || desc->overscan > INT32_MAX)
        return sw_client_check(-SW_INVALID);
    rows* state = calloc(1, sizeof(*state));
    if (!state) return sw_client_check(-SW_LIMIT);
    state->root = root;
    state->desc = *desc;
    const i32 rc = sw_rows_mount(root, state, desc->row_height, desc->overscan);
    if (rc < 0) free(state);
    return sw_client_check(rc);
}

b8 sw_set_rows(sw_node root, const sw_id* ids, sz count) {
    rows* state = lookup(root);
    if (!state) return false;
    if (count && !ids) return sw_client_check(-SW_INVALID);
    if (count > SIZE_MAX / sizeof(sw_id) / 3) return sw_client_check(-SW_LIMIT);
    sw_id* copy = count ? malloc(3 * count * sizeof(sw_id)) : NULL;
    if (count) {
        if (!copy) return sw_client_check(-SW_LIMIT);
        memcpy(copy, ids, count * sizeof(sw_id));
        memcpy(copy + count, ids, count * sizeof(sw_id));
        qsort(copy + count, count, sizeof(sw_id), numeric);
        for (sz i = count; i < count * 2; ++i) {
            if (!copy[i] || (i > count && copy[i] == copy[i - 1])) {
                free(copy);
                return sw_client_check(-SW_INVALID);
            }
        }
    }
    free(state->ids);
    state->ids = copy;
    state->count = count;
    state->view = count ? copy + count : NULL;
    state->scratch = count ? copy + count * 2 : NULL;
    return sw_client_check(render(state, true, -1));
}

b8 sw_update_row(sw_node root, sw_id id) {
    rows* state = lookup(root);
    if (!state) return false;
    for (sz i = 0; i < state->count; ++i) {
        if (state->ids[i] != id) continue;
        if (state->column || state->query) return sw_client_check(render(state, true, -1));
        if (i < state->offset || (state->limit && i - state->offset >= state->limit)) return true;
        return sw_client_check(render(state, false, (i32)(i - state->offset)));
    }
    return sw_client_check(-SW_MISSING);
}

static b8 set_text(c8** target, const c8* value) {
    c8* copy = NULL;
    if (value && *value) {
        copy = malloc(strlen(value) + 1);
        if (!copy) return sw_client_check(-SW_LIMIT);
        strcpy(copy, value);
    }
    free(*target);
    *target = copy;
    return true;
}

b8 sw_filter(sw_node root, const c8* query) {
    rows* state = lookup(root);
    if (!state || !set_text(&state->query, query)) return false;
    state->offset = 0;
    return sw_client_check(render(state, true, -1));
}

b8 sw_sort(sw_node root, const c8* column, b8 descending) {
    rows* state = lookup(root);
    if (!state || !set_text(&state->column, column)) return false;
    state->descending = descending;
    return sw_client_check(render(state, true, -1));
}

b8 sw_paginate(sw_node root, sz offset, sz limit) {
    rows* state = lookup(root);
    if (!state) return false;
    state->offset = offset;
    state->limit = limit;
    return sw_client_check(render(state, false, -1));
}
