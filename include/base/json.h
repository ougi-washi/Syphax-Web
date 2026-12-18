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
