#include "base/string.h"
#include "base/memory.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

b8 sw_string_reserve(sw_string_buffer* buffer, sz length) {
    if (!buffer || length == SIZE_MAX) return false;
    c8* data = sw_reserve(buffer->data, &buffer->capacity, length + 1, sizeof(*data));
    if (!data) return false;
    buffer->data = data;
    data[buffer->length] = '\0';
    return true;
}

b8 sw_string_append(sw_string_buffer* buffer, const void* data, sz size) {
    if (!buffer || (size && !data) || size > SIZE_MAX - buffer->length) return false;
    if (!size) return true;

    const sz offset = (uptr)data - (uptr)buffer->data;
    const b8 internal = offset < buffer->capacity;
    if (internal && size > buffer->capacity - offset) return false;
    if (!sw_string_reserve(buffer, buffer->length + size)) return false;
    if (internal) data = buffer->data + offset;
    memmove(buffer->data + buffer->length, data, size);
    buffer->length += size;
    buffer->data[buffer->length] = '\0';
    return true;
}

b8 sw_string_append_byte(sw_string_buffer* buffer, c8 byte) {
    return sw_string_append(buffer, &byte, 1);
}

b8 sw_string_append_cstr(sw_string_buffer* buffer, const c8* text) {
    return sw_string_append(buffer, text, text ? strlen(text) : 0);
}

b8 sw_string_append_html_text(sw_string_buffer* buffer, const c8* text) {
    if (!buffer || !text) return false;
    const sz length = strlen(text);
    const sz offset = (uptr)text - (uptr)buffer->data;
    const b8 internal = offset <= buffer->length;
    if (length > (SIZE_MAX - buffer->length) / 6) return false;
    if (!sw_string_reserve(buffer, buffer->length + length * 6)) return false;
    if (internal) text = buffer->data + offset;
    for (sz i = 0; i < length; ++i) {
        const c8* escape;
        switch (text[i]) {
            case '&': escape = "&amp;"; break;
            case '<': escape = "&lt;"; break;
            case '>': escape = "&gt;"; break;
            case '"': escape = "&quot;"; break;
            case '\'': escape = "&#39;"; break;
            default: buffer->data[buffer->length++] = text[i]; continue;
        }
        sz size = strlen(escape);
        memcpy(buffer->data + buffer->length, escape, size);
        buffer->length += size;
    }
    buffer->data[buffer->length] = '\0';
    return true;
}

b8 sw_string_append_format(sw_string_buffer* buffer, const c8* format, ...) {
    va_list args;
    va_start(args, format);
    b8 ok = sw_string_append_vformat(buffer, format, args);
    va_end(args);
    return ok;
}

b8 sw_string_append_vformat(sw_string_buffer* buffer, const c8* format, va_list args) {
    if (!buffer || !format) return false;
    va_list copy;
    va_copy(copy, args);
    int length = vsnprintf(NULL, 0, format, copy);
    va_end(copy);
    if (length < 0 || (sz)length > SIZE_MAX - buffer->length) return false;

    c8* temp = malloc((sz)length + 1);
    if (!temp) return false;
    va_copy(copy, args);
    int written = vsnprintf(temp, (sz)length + 1, format, copy);
    va_end(copy);
    b8 ok = written == length && sw_string_append(buffer, temp, (sz)length);
    free(temp);
    return ok;
}

const c8* sw_string_data(const sw_string_buffer* buffer) {
    return buffer && buffer->data ? buffer->data : "";
}

void sw_string_consume(sw_string_buffer* buffer, sz count) {
    if (!buffer || !count) return;
    if (count >= buffer->length) {
        sw_string_reset(buffer);
        return;
    }
    buffer->length -= count;
    memmove(buffer->data, buffer->data + count, buffer->length + 1);
}

void sw_string_reset(sw_string_buffer* buffer) {
    if (!buffer) return;
    buffer->length = 0;
    if (buffer->data) buffer->data[0] = '\0';
}

void sw_string_destroy(sw_string_buffer* buffer) {
    if (!buffer) return;
    free(buffer->data);
    *buffer = (sw_string_buffer){0};
}
