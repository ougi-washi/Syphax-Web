#ifndef SW_BASE_ARRAY_H
#define SW_BASE_ARRAY_H

#include "base/types.h"
#include "export.h"

#ifdef __cplusplus
extern "C" {
#endif

////////////////
//~ Packed Arrays

typedef u64 sw_array_id;
typedef struct sw_array_slot sw_array_slot;

typedef struct {
    void* data;
    sz count;
    sz capacity;
    sz stride;
    sw_array_slot* slots;
    u32 free_head;
} sw_array;

SW_API b8 sw_array_reserve(sw_array* array, sz count);
SW_API sw_array_id sw_array_add(sw_array* array, const void* item);
SW_API void* sw_array_at(const sw_array* array, sz index);
SW_API void sw_array_destroy(sw_array* array);

////////////////
//~ Stable Handles

SW_API sw_array_id sw_array_handle(const sw_array* array, sz index);
SW_API void* sw_array_get(const sw_array* array, sw_array_id id);
SW_API b8 sw_array_remove(sw_array* array, sw_array_id id);
SW_API b8 sw_array_remove_ordered(sw_array* array, sw_array_id id);

#ifdef __cplusplus
}
#endif

#endif
