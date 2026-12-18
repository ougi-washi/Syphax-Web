#ifndef SW_EXAMPLE_CLIENT_COMMON_H
#define SW_EXAMPLE_CLIENT_COMMON_H

#include "client.h"
#include "base/json.h"

#include <string.h>

static inline sw_json* response_data(const sw_result* result) {
    sw_json* data = result->error || !result->size ? NULL : sw_json_parse(result->data, NULL);
    if (data && data->type == SW_JSON_OBJECT) return data;
    sw_json_free(data);
    sw_notify("Could not load data.", 3000);
    return NULL;
}

static inline const sw_json* field(const sw_json* object, const c8* key) {
    if (!object || object->type != SW_JSON_OBJECT) return NULL;
    for (sz i = 0; i < object->as.children.count; ++i) {
        const sw_json* item = object->as.children.items[i];
        if (!strcmp(item->name, key)) return item;
    }
    return NULL;
}

static inline const c8* text(const sw_json* object, const c8* key) {
    const sw_json* item = field(object, key);
    return item && item->type == SW_JSON_STRING ? item->as.string : "";
}

static inline sw_json* response_list(const sw_result* result, const c8* key, sw_json_children* list) {
    sw_json* data = response_data(result);
    if (!data) return NULL;
    const sw_json* array = field(data, key);
    if (!array || array->type != SW_JSON_ARRAY) {
        sw_json_free(data);
        sw_notify("Invalid list data.", 3000);
        return NULL;
    }
    *list = array->as.children;
    return data;
}

#endif
