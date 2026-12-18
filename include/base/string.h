#ifndef SW_BASE_STRING_H
#define SW_BASE_STRING_H

#include "base/types.h"
#include "export.h"

#include <stdarg.h>

#ifdef __cplusplus
extern "C" {
#endif

////////////////
//~ String Buffers

typedef struct {
    c8* data;
    sz length;
    sz capacity;
} sw_string_buffer;

SW_API b8 sw_string_reserve(sw_string_buffer* buffer, sz length);
SW_API b8 sw_string_append(sw_string_buffer* buffer, const void* data, sz size);
SW_API b8 sw_string_append_byte(sw_string_buffer* buffer, c8 byte);
SW_API b8 sw_string_append_cstr(sw_string_buffer* buffer, const c8* text);
SW_API b8 sw_string_append_html_text(sw_string_buffer* buffer, const c8* text);
SW_API b8 sw_string_append_format(sw_string_buffer* buffer, const c8* format, ...);
SW_API b8 sw_string_append_vformat(sw_string_buffer* buffer, const c8* format, va_list args);
SW_API const c8* sw_string_data(const sw_string_buffer* buffer);
SW_API void sw_string_consume(sw_string_buffer* buffer, sz count);
SW_API void sw_string_reset(sw_string_buffer* buffer);
SW_API void sw_string_destroy(sw_string_buffer* buffer);

#ifdef __cplusplus
}
#endif

#endif
