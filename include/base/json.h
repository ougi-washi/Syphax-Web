#ifndef SW_BASE_JSON_H
#define SW_BASE_JSON_H

#include "base/types.h"
#include "export.h"

#ifdef __cplusplus
extern "C" {
#endif

////////////////
//~ JSON Values

typedef enum {
    SW_JSON_NULL = 0,
    SW_JSON_BOOL,
    SW_JSON_NUMBER,
    SW_JSON_STRING,
    SW_JSON_ARRAY,
    SW_JSON_OBJECT
} sw_json_type;

typedef struct sw_json sw_json;

typedef struct {
    sw_json** items;
    sz count;
    sz capacity;
} sw_json_children;

struct sw_json {
    sw_json_type type;
    c8* name;
    union {
        b8 boolean;
        f64 number;
        c8* string;
        sw_json_children children;
    } as;
};

////////////////
//~ JSON Builders and Accessors

SW_API sw_json* sw_json_null(void);
SW_API sw_json* sw_json_bool(b8 value);
SW_API sw_json* sw_json_number(f64 value);
SW_API sw_json* sw_json_string(const c8* value);
SW_API sw_json* sw_json_array(void);
SW_API sw_json* sw_json_object(void);
SW_API b8 sw_json_add(sw_json* parent, const c8* key, sw_json* child);
SW_API sw_json* sw_json_get(const sw_json* object, const c8* key);
SW_API sw_json* sw_json_at(const sw_json* array, sz index);
SW_API sz sw_json_count(const sw_json* node);
SW_API b8 sw_json_is_null(const sw_json* node);
SW_API b8 sw_json_is_bool(const sw_json* node);
SW_API b8 sw_json_is_number(const sw_json* node);
SW_API b8 sw_json_is_string(const sw_json* node);
SW_API b8 sw_json_is_array(const sw_json* node);
SW_API b8 sw_json_is_object(const sw_json* node);
SW_API const c8* sw_json_as_str(const sw_json* node);
SW_API b8 sw_json_as_bool(const sw_json* node, b8* out);
SW_API b8 sw_json_as_num(const sw_json* node, f64* out);
SW_API b8 sw_json_as_i64(const sw_json* node, i64* out);

////////////////
//~ JSON Input and Output

typedef enum {
    SW_JSON_OK = 0,
    SW_JSON_ERR_OOM,
    SW_JSON_ERR_EOF,
    SW_JSON_ERR_UNEXPECTED_CHAR,
    SW_JSON_ERR_INVALID_STRING,
    SW_JSON_ERR_INVALID_NUMBER,
    SW_JSON_ERR_TRAILING_CHAR,
    SW_JSON_ERR_DEPTH
} sw_json_error_code;

typedef struct {
    sw_json_error_code code;
    sz offset;
    sz line;
    sz column;
} sw_json_error;

SW_API sw_json* sw_json_parse(const c8* text, sw_json_error* error);
SW_API c8* sw_json_stringify(const sw_json* value);
SW_API void sw_json_free(sw_json* value);

#ifdef __cplusplus
}
#endif

#endif
