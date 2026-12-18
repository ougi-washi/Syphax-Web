#include "base/array.h"

#include <stdlib.h>
#include <string.h>

struct sw_array_slot {
    u32 dense_to_slot;
    u32 slot_to_dense;
    u32 generation;
};

b8 sw_array_reserve(sw_array* array, sz count) {
    if (!array || !array->stride) return false;
    if (count <= array->capacity) return true;

    const sz width = array->stride > sizeof(sw_array_slot) ? array->stride : sizeof(sw_array_slot);
    const sz limit = SIZE_MAX / width < UINT32_MAX ? SIZE_MAX / width : UINT32_MAX;
    if (count > limit) return false;
    sz capacity = array->capacity ? array->capacity : 8;
    if (array->capacity && capacity <= limit / 2) capacity *= 2;
    if (capacity < count || capacity > limit) capacity = count;

    sw_array_slot* slots = realloc(array->slots, capacity * sizeof(*slots));
    if (!slots) return false;
    array->slots = slots;
    void* data = realloc(array->data, capacity * array->stride);
    if (!data) return false;
    array->data = data;

    for (sz i = capacity; i > array->capacity; --i) {
        slots[i - 1].slot_to_dense = array->free_head;
        slots[i - 1].generation = 1;
        array->free_head = (u32)i;
    }
    array->capacity = capacity;
    return true;
}

sw_array_id sw_array_add(sw_array* array, const void* item) {
    if (!array || !item || array->count == UINT32_MAX) return 0;
    const sz offset = (uptr)item - (uptr)array->data;
    const b8 internal = offset < array->count * array->stride;
    if (internal && offset % array->stride != 0) return 0;
    if (!sw_array_reserve(array, array->count + 1)) return 0;
    if (internal) item = (u8*)array->data + offset;

    const u32 slot = array->free_head - 1;
    const u32 dense = (u32)array->count;
    array->free_head = array->slots[slot].slot_to_dense;
    array->slots[slot].slot_to_dense = dense;
    array->slots[dense].dense_to_slot = slot;
    memcpy((u8*)array->data + array->count * array->stride, item, array->stride);
    ++array->count;
    return sw_array_handle(array, dense);
}

void* sw_array_at(const sw_array* array, sz index) {
    if (!array || index >= array->count) return NULL;
    return (u8*)array->data + index * array->stride;
}

void sw_array_destroy(sw_array* array) {
    if (!array) return;
    free(array->data);
    free(array->slots);
    *array = (sw_array){.stride = array->stride};
}

sw_array_id sw_array_handle(const sw_array* array, sz index) {
    if (!array || index >= array->count) return 0;
    const u32 slot = array->slots[index].dense_to_slot;
    return ((u64)array->slots[slot].generation << 32) | slot;
}

void* sw_array_get(const sw_array* array, sw_array_id id) {
    const u32 slot = (u32)id;
    if (!array || slot >= array->capacity || !id) return NULL;
    const u32 dense = array->slots[slot].slot_to_dense;
    if (dense >= array->count || sw_array_handle(array, dense) != id) return NULL;
    return sw_array_at(array, dense);
}

static b8 sw_array_erase(sw_array* array, sw_array_id id, b8 ordered) {
    void* destination = sw_array_get(array, id);
    if (!destination) return false;

    const u32 slot = (u32)id;
    const sz dense = array->slots[slot].slot_to_dense;
    const sz last = array->count - 1;
    if (dense != last) {
        const sz start = ordered ? dense + 1 : last;
        const sz count = last - start + 1;
        memmove(destination, sw_array_at(array, start), count * array->stride);
        for (sz i = 0; i < count; ++i) {
            const u32 moved = array->slots[start + i].dense_to_slot;
            array->slots[dense + i].dense_to_slot = moved;
            array->slots[moved].slot_to_dense = (u32)(dense + i);
        }
    }
    --array->count;
    if (++array->slots[slot].generation == 0) array->slots[slot].generation = 1;
    array->slots[slot].slot_to_dense = array->free_head;
    array->free_head = slot + 1;
    return true;
}

b8 sw_array_remove(sw_array* array, sw_array_id id) {
    return sw_array_erase(array, id, false);
}

b8 sw_array_remove_ordered(sw_array* array, sw_array_id id) {
    return sw_array_erase(array, id, true);
}
