/* Adapted from Syphax s_json.h, MIT License
 * Copyright (c) 2025-2026 Jed - Ougi Washi https://github.com/ougi-washi/Syphax
 */
#include "base/json.h"
#include "base/memory.h"
#include "base/string.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SW_JSON_MAX_DEPTH 256

static sw_json* sw_json_new(sw_json_type type) {
    sw_json* node = calloc(1, sizeof(*node));
    if (node != NULL) node->type = type;
    return node;
}

static c8* sw_json_dup(const c8* text) {
    if (text == NULL) return NULL;
    const sz len = strlen(text);
    c8* out = malloc(len + 1);
    if (out == NULL) return NULL;
    memcpy(out, text, len + 1);
    return out;
}

static b8 sw_json_append(sw_json* parent, sw_json* child) {
    if (parent == NULL || child == NULL) return false;
    if (parent->type != SW_JSON_ARRAY && parent->type != SW_JSON_OBJECT) return false;
    sw_json_children* children = &parent->as.children;
    if (children->count == SIZE_MAX) return false;
    sw_json** items = sw_reserve(children->items, &children->capacity, children->count + 1, sizeof(*items));
    if (items == NULL) return false;
    children->items = items;
    items[children->count++] = child;
    return true;
}

sw_json* sw_json_null(void) {
    return sw_json_new(SW_JSON_NULL);
}

sw_json* sw_json_bool(b8 value) {
    sw_json* node = sw_json_new(SW_JSON_BOOL);
    if (node != NULL) node->as.boolean = value;
    return node;
}

sw_json* sw_json_number(f64 value) {
    sw_json* node = sw_json_new(SW_JSON_NUMBER);
    if (node != NULL) node->as.number = value;
    return node;
}

sw_json* sw_json_string(const c8* value) {
    sw_json* node = sw_json_new(SW_JSON_STRING);
    if (node == NULL) return NULL;
    node->as.string = sw_json_dup(value != NULL ? value : "");
    if (node->as.string == NULL) {
        free(node);
        return NULL;
    }
    return node;
}

sw_json* sw_json_array(void) {
    return sw_json_new(SW_JSON_ARRAY);
}

sw_json* sw_json_object(void) {
    return sw_json_new(SW_JSON_OBJECT);
}

b8 sw_json_add(sw_json* parent, const c8* key, sw_json* child) {
    if (parent == NULL || child == NULL || parent == child) return false;
    if (parent->type != SW_JSON_ARRAY && parent->type != SW_JSON_OBJECT) return false;
    if (parent->type == SW_JSON_OBJECT) {
        c8* key_copy;
        if (key == NULL) return false;
        key_copy = sw_json_dup(key);
        if (key_copy == NULL) return false;
        if (!sw_json_append(parent, child)) {
            free(key_copy);
            return false;
        }
        free(child->name);
        child->name = key_copy;
        return true;
    }
    return sw_json_append(parent, child);
}

sw_json* sw_json_get(const sw_json* object, const c8* key) {
    if (object == NULL || object->type != SW_JSON_OBJECT || key == NULL) return NULL;
    for (sz i = 0; i < object->as.children.count; i++) {
        sw_json* child = object->as.children.items[i];
        if (child != NULL && child->name != NULL && strcmp(child->name, key) == 0) return child;
    }
    return NULL;
}

sw_json* sw_json_at(const sw_json* array, sz index) {
    if (array == NULL || array->type != SW_JSON_ARRAY) return NULL;
    if (index >= array->as.children.count) return NULL;
    return array->as.children.items[index];
}

sz sw_json_count(const sw_json* node) {
    if (node == NULL || (node->type != SW_JSON_ARRAY && node->type != SW_JSON_OBJECT)) return 0;
    return node->as.children.count;
}

b8 sw_json_is_null(const sw_json* node) {
    return node != NULL && node->type == SW_JSON_NULL;
}

b8 sw_json_is_bool(const sw_json* node) {
    return node != NULL && node->type == SW_JSON_BOOL;
}

b8 sw_json_is_number(const sw_json* node) {
    return node != NULL && node->type == SW_JSON_NUMBER;
}

b8 sw_json_is_string(const sw_json* node) {
    return node != NULL && node->type == SW_JSON_STRING;
}

b8 sw_json_is_array(const sw_json* node) {
    return node != NULL && node->type == SW_JSON_ARRAY;
}

b8 sw_json_is_object(const sw_json* node) {
    return node != NULL && node->type == SW_JSON_OBJECT;
}

const c8* sw_json_as_str(const sw_json* node) {
    if (!sw_json_is_string(node)) return NULL;
    return node->as.string != NULL ? node->as.string : "";
}

b8 sw_json_as_bool(const sw_json* node, b8* out) {
    if (!sw_json_is_bool(node) || out == NULL) return false;
    *out = node->as.boolean;
    return true;
}

b8 sw_json_as_num(const sw_json* node, f64* out) {
    if (!sw_json_is_number(node) || out == NULL) return false;
    *out = node->as.number;
    return true;
}

b8 sw_json_as_i64(const sw_json* node, i64* out) {
    f64 number;
    if (!sw_json_as_num(node, &number) || out == NULL) return false;
    if (!isfinite(number) || number < (f64)INT64_MIN || number >= 9223372036854775808.0) return false;
    if (trunc(number) != number) return false;
    *out = (i64)number;
    return true;
}

void sw_json_free(sw_json* node) {
    if (node == NULL) return;
    if (node->type == SW_JSON_STRING && node->as.string != NULL) {
        free(node->as.string);
    }
    if (node->type == SW_JSON_ARRAY || node->type == SW_JSON_OBJECT) {
        for (sz i = 0; i < node->as.children.count; i++) {
            sw_json_free(node->as.children.items[i]);
        }
        free(node->as.children.items);
    }
    free(node->name);
    free(node);
}

static b8 sw_json_cstring_utf8_len(const unsigned char* p, sz* out_len) {
    u32 cp = 0;
    sz extra = 0;
    unsigned char first;
    if (p == NULL || out_len == NULL) return false;
    first = p[0];
    if (first <= 0x7F) {
        *out_len = 1;
        return true;
    } else if (first >= 0xC2 && first <= 0xDF) {
        cp = first & 0x1Fu;
        extra = 1;
    } else if (first >= 0xE0 && first <= 0xEF) {
        cp = first & 0x0Fu;
        extra = 2;
    } else if (first >= 0xF0 && first <= 0xF4) {
        cp = first & 0x07u;
        extra = 3;
    } else {
        return false;
    }
    for (sz i = 0; i < extra; ++i) {
        unsigned char c = p[i + 1];
        if (c == '\0' || (c & 0xC0u) != 0x80u) return false;
        cp = (cp << 6) | (u32)(c & 0x3Fu);
    }
    if ((extra == 2 && cp < 0x800u) ||
        (extra == 3 && cp < 0x10000u) ||
        cp > 0x10FFFFu ||
        (cp >= 0xD800u && cp <= 0xDFFFu)) {
        return false;
    }
    *out_len = extra + 1;
    return true;
}

static b8 sw_json_writer_append_escaped(sw_string_buffer* wr, const char* str) {
    if (wr == NULL || str == NULL) return false;
    if (!sw_string_append_byte(wr, '"')) return false;
    for (const unsigned char* p = (const unsigned char*)str; *p; ) {
        const unsigned char c = *p;
        switch (c) {
            case '"': if (!sw_string_append(wr, "\\\"", 2)) return false; p++; break;
            case '\\': if (!sw_string_append(wr, "\\\\", 2)) return false; p++; break;
            case '\b': if (!sw_string_append(wr, "\\b", 2)) return false; p++; break;
            case '\f': if (!sw_string_append(wr, "\\f", 2)) return false; p++; break;
            case '\n': if (!sw_string_append(wr, "\\n", 2)) return false; p++; break;
            case '\r': if (!sw_string_append(wr, "\\r", 2)) return false; p++; break;
            case '\t': if (!sw_string_append(wr, "\\t", 2)) return false; p++; break;
            default:
                if (c < 0x20) {
                    char buf[7];
                    snprintf(buf, sizeof(buf), "\\u%04x", c);
                    if (!sw_string_append(wr, buf, 6)) return false;
                    p++;
                } else if (c < 0x80) {
                    if (!sw_string_append_byte(wr, (char)c)) return false;
                    p++;
                } else {
                    sz utf8_len = 0;
                    if (!sw_json_cstring_utf8_len(p, &utf8_len)) return false;
                    if (!sw_string_append(wr, (const char*)p, utf8_len)) return false;
                    p += utf8_len;
                }
                break;
        }
    }
    return sw_string_append_byte(wr, '"');
}

static b8 sw_json_writer_append_number(sw_string_buffer* writer, f64 number) {
    char text[64];
    if (!isfinite(number)) return false;
    int length = snprintf(text, sizeof(text), "%.17g", number);
    return length > 0 && (sz)length < sizeof(text) && sw_string_append(writer, text, (sz)length);
}

static b8 sw_json_write_value(sw_string_buffer* wr, const sw_json* node);

static b8 sw_json_write_array(sw_string_buffer* wr, const sw_json* node) {
    if (wr == NULL || node == NULL || node->type != SW_JSON_ARRAY) return false;
    if (!sw_string_append_byte(wr, '[')) return false;
    for (sz i = 0; i < node->as.children.count; i++) {
        if (i > 0 && !sw_string_append_byte(wr, ',')) return false;
        if (!sw_json_write_value(wr, node->as.children.items[i])) return false;
    }
    return sw_string_append_byte(wr, ']');
}

static b8 sw_json_write_object(sw_string_buffer* wr, const sw_json* node) {
    if (wr == NULL || node == NULL || node->type != SW_JSON_OBJECT) return false;
    if (!sw_string_append_byte(wr, '{')) return false;
    for (sz i = 0; i < node->as.children.count; i++) {
        sw_json* child = node->as.children.items[i];
        if (i > 0 && !sw_string_append_byte(wr, ',')) return false;
        if (child == NULL || child->name == NULL) return false;
        if (!sw_json_writer_append_escaped(wr, child->name)) return false;
        if (!sw_string_append_byte(wr, ':')) return false;
        if (!sw_json_write_value(wr, child)) return false;
    }
    return sw_string_append_byte(wr, '}');
}

static b8 sw_json_write_value(sw_string_buffer* wr, const sw_json* node) {
    if (node == NULL) return false;
    switch (node->type) {
        case SW_JSON_NULL: return sw_string_append(wr, "null", 4);
        case SW_JSON_BOOL: return sw_string_append(wr, node->as.boolean ? "true" : "false", node->as.boolean ? 4 : 5);
        case SW_JSON_NUMBER: return sw_json_writer_append_number(wr, node->as.number);
        case SW_JSON_STRING: return sw_json_writer_append_escaped(wr, node->as.string ? node->as.string : "");
        case SW_JSON_ARRAY: return sw_json_write_array(wr, node);
        case SW_JSON_OBJECT: return sw_json_write_object(wr, node);
        default: return false;
    }
}

c8* sw_json_stringify(const sw_json* value) {
    sw_string_buffer writer = {0};
    if (!sw_json_write_value(&writer, value)) {
        sw_string_destroy(&writer);
        return NULL;
    }
    return writer.data;
}

typedef struct {
    const char* text;
    sz len;
    sz pos;
    sz line;
    sz column;
    sz depth;
    sw_json_error error;
} sw_json_parser;

static void sw_json_set_error(sw_json_parser* p, sw_json_error_code code) {
    if (p->error.code != SW_JSON_OK) return;
    p->error.code = code;
    p->error.offset = p->pos;
    p->error.line = p->line;
    p->error.column = p->column;
}

static char sw_json_peek(sw_json_parser* p) {
    if (p->pos >= p->len) return '\0';
    return p->text[p->pos];
}

static char sw_json_next(sw_json_parser* p) {
    const char c = sw_json_peek(p);
    if (p->pos < p->len) {
        p->pos++;
        if (c == '\n') {
            p->line++;
            p->column = 1;
        } else {
            p->column++;
        }
    }
    return c;
}

static void sw_json_skip_ws(sw_json_parser* p) {
    while (p->pos < p->len) {
        char c = sw_json_peek(p);
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') sw_json_next(p);
        else break;
    }
}

static b8 sw_json_hex_val(char c, u8* out) {
    if (c >= '0' && c <= '9') { *out = (u8)(c - '0'); return true; }
    if (c >= 'a' && c <= 'f') { *out = (u8)(10 + (c - 'a')); return true; }
    if (c >= 'A' && c <= 'F') { *out = (u8)(10 + (c - 'A')); return true; }
    return false;
}

static b8 sw_json_parse_hex4(sw_json_parser* p, u32* out) {
    u8 h1, h2, h3, h4;
    if (p == NULL || out == NULL) return false;
    if (!sw_json_hex_val(sw_json_next(p), &h1) ||
        !sw_json_hex_val(sw_json_next(p), &h2) ||
        !sw_json_hex_val(sw_json_next(p), &h3) ||
        !sw_json_hex_val(sw_json_next(p), &h4)) {
        return false;
    }
    *out = (u32)((h1 << 12) | (h2 << 8) | (h3 << 4) | h4);
    return true;
}

static b8 sw_json_append_utf8(sw_string_buffer* buf, u32 cp) {
    unsigned char tmp[4];
    sz len = 0;
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return false;
    if (cp <= 0x7F) {
        tmp[0] = (unsigned char)cp;
        len = 1;
    } else if (cp <= 0x7FF) {
        tmp[0] = 0xC0 | (cp >> 6);
        tmp[1] = 0x80 | (cp & 0x3F);
        len = 2;
    } else if (cp <= 0xFFFF) {
        tmp[0] = 0xE0 | (cp >> 12);
        tmp[1] = 0x80 | ((cp >> 6) & 0x3F);
        tmp[2] = 0x80 | (cp & 0x3F);
        len = 3;
    } else {
        tmp[0] = 0xF0 | (cp >> 18);
        tmp[1] = 0x80 | ((cp >> 12) & 0x3F);
        tmp[2] = 0x80 | ((cp >> 6) & 0x3F);
        tmp[3] = 0x80 | (cp & 0x3F);
        len = 4;
    }
    return sw_string_append(buf, tmp, len);
}

static char* sw_json_parse_string(sw_json_parser* p) {
    if (sw_json_next(p) != '"') return NULL;
    sw_string_buffer buf = {0};
    while (p->pos < p->len) {
        char c = sw_json_next(p);
        if (c == '"') {
            if (!sw_string_reserve(&buf, buf.length)) goto oom;
            return buf.data;
        }
        if ((unsigned char)c < 0x20) { sw_json_set_error(p, SW_JSON_ERR_INVALID_STRING); sw_string_destroy(&buf); return NULL; }
        if (c == '\\') {
            char esc = sw_json_next(p);
            switch (esc) {
                case '"': if (!sw_json_append_utf8(&buf, '"')) goto oom; break;
                case '\\': if (!sw_json_append_utf8(&buf, '\\')) goto oom; break;
                case '/': if (!sw_json_append_utf8(&buf, '/')) goto oom; break;
                case 'b': if (!sw_json_append_utf8(&buf, '\b')) goto oom; break;
                case 'f': if (!sw_json_append_utf8(&buf, '\f')) goto oom; break;
                case 'n': if (!sw_json_append_utf8(&buf, '\n')) goto oom; break;
                case 'r': if (!sw_json_append_utf8(&buf, '\r')) goto oom; break;
                case 't': if (!sw_json_append_utf8(&buf, '\t')) goto oom; break;
                case 'u': {
                    u32 code = 0;
                    if (!sw_json_parse_hex4(p, &code) || code == 0) goto invalid;
                    if (code >= 0xD800 && code <= 0xDBFF) {
                        if (sw_json_next(p) != '\\' || sw_json_next(p) != 'u') goto invalid;
                        u32 low = 0;
                        if (!sw_json_parse_hex4(p, &low)) goto invalid;
                        if (low < 0xDC00 || low > 0xDFFF) goto invalid;
                        code = 0x10000 + (((code - 0xD800) << 10) | (low - 0xDC00));
                    } else if (code >= 0xDC00 && code <= 0xDFFF) {
                        goto invalid;
                    }
                    if (!sw_json_append_utf8(&buf, code)) goto oom;
                    break;
                }
                default:
                    goto invalid;
            }
        } else {
            const char* raw = p->text + p->pos - 1;
            sz byte_count = 0;
            if (!sw_json_cstring_utf8_len((const unsigned char*)raw, &byte_count)) goto invalid;
            for (sz i = 1; i < byte_count; ++i) sw_json_next(p);
            if (!sw_string_append(&buf, raw, byte_count)) goto oom;
        }
    }
    sw_json_set_error(p, SW_JSON_ERR_EOF);
    sw_string_destroy(&buf);
    return NULL;
invalid:
    sw_json_set_error(p, SW_JSON_ERR_INVALID_STRING);
    sw_string_destroy(&buf);
    return NULL;
oom:
    sw_json_set_error(p, SW_JSON_ERR_OOM);
    sw_string_destroy(&buf);
    return NULL;
}

static sw_json* sw_json_parse_value(sw_json_parser* p);

static sw_json* sw_json_parse_array(sw_json_parser* p) {
    if (p->depth >= SW_JSON_MAX_DEPTH) {
        sw_json_set_error(p, SW_JSON_ERR_DEPTH);
        return NULL;
    }
    p->depth++;
    if (sw_json_next(p) != '[') return NULL;
    sw_json* arr = sw_json_new(SW_JSON_ARRAY);
    if (arr == NULL) { p->depth--; sw_json_set_error(p, SW_JSON_ERR_OOM); return NULL; }
    sw_json_skip_ws(p);
    if (sw_json_peek(p) == ']') { sw_json_next(p); p->depth--; return arr; }
    while (p->pos < p->len) {
        sw_json* val = sw_json_parse_value(p);
        if (val == NULL) { sw_json_free(arr); p->depth--; return NULL; }
        if (!sw_json_append(arr, val)) { sw_json_set_error(p, SW_JSON_ERR_OOM); sw_json_free(val); sw_json_free(arr); p->depth--; return NULL; }
        sw_json_skip_ws(p);
        if (p->pos >= p->len) break;
        char c = sw_json_next(p);
        if (c == ']') { p->depth--; return arr; }
        if (c != ',') { sw_json_set_error(p, SW_JSON_ERR_UNEXPECTED_CHAR); break; }
        sw_json_skip_ws(p);
    }
    sw_json_set_error(p, SW_JSON_ERR_EOF);
    sw_json_free(arr);
    p->depth--;
    return NULL;
}

static sw_json* sw_json_parse_object(sw_json_parser* p) {
    if (p->depth >= SW_JSON_MAX_DEPTH) {
        sw_json_set_error(p, SW_JSON_ERR_DEPTH);
        return NULL;
    }
    p->depth++;
    if (sw_json_next(p) != '{') return NULL;
    sw_json* obj = sw_json_new(SW_JSON_OBJECT);
    if (obj == NULL) { p->depth--; sw_json_set_error(p, SW_JSON_ERR_OOM); return NULL; }
    sw_json_skip_ws(p);
    if (sw_json_peek(p) == '}') { sw_json_next(p); p->depth--; return obj; }
    while (p->pos < p->len) {
        if (sw_json_peek(p) != '"') { sw_json_set_error(p, SW_JSON_ERR_UNEXPECTED_CHAR); break; }
        char* key = sw_json_parse_string(p);
        if (key == NULL) { sw_json_free(obj); p->depth--; return NULL; }
        sw_json_skip_ws(p);
        if (p->pos >= p->len) { free(key); sw_json_set_error(p, SW_JSON_ERR_EOF); break; }
        if (sw_json_next(p) != ':') { free(key); sw_json_set_error(p, SW_JSON_ERR_UNEXPECTED_CHAR); break; }
        sw_json_skip_ws(p);
        sw_json* val = sw_json_parse_value(p);
        if (val == NULL) { free(key); sw_json_free(obj); p->depth--; return NULL; }
        val->name = key;
        if (!sw_json_append(obj, val)) { sw_json_set_error(p, SW_JSON_ERR_OOM); sw_json_free(val); sw_json_free(obj); p->depth--; return NULL; }
        sw_json_skip_ws(p);
        if (p->pos >= p->len) break;
        char c = sw_json_next(p);
        if (c == '}') { p->depth--; return obj; }
        if (c != ',') { sw_json_set_error(p, SW_JSON_ERR_UNEXPECTED_CHAR); break; }
        sw_json_skip_ws(p);
    }
    sw_json_set_error(p, SW_JSON_ERR_EOF);
    sw_json_free(obj);
    p->depth--;
    return NULL;
}

static sw_json* sw_json_parse_number(sw_json_parser* p) {
    const sz start_pos = p->pos;
    char* end = NULL;
    f64 num = 0.0;

    if (sw_json_peek(p) == '-') sw_json_next(p);

    if (sw_json_peek(p) == '0') {
        sw_json_next(p);
        if (sw_json_peek(p) >= '0' && sw_json_peek(p) <= '9') {
            sw_json_set_error(p, SW_JSON_ERR_INVALID_NUMBER);
            return NULL;
        }
    } else if (sw_json_peek(p) >= '1' && sw_json_peek(p) <= '9') {
        while (sw_json_peek(p) >= '0' && sw_json_peek(p) <= '9') sw_json_next(p);
    } else {
        sw_json_set_error(p, SW_JSON_ERR_INVALID_NUMBER);
        return NULL;
    }

    if (sw_json_peek(p) == '.') {
        sw_json_next(p);
        if (!(sw_json_peek(p) >= '0' && sw_json_peek(p) <= '9')) {
            sw_json_set_error(p, SW_JSON_ERR_INVALID_NUMBER);
            return NULL;
        }
        while (sw_json_peek(p) >= '0' && sw_json_peek(p) <= '9') sw_json_next(p);
    }

    if (sw_json_peek(p) == 'e' || sw_json_peek(p) == 'E') {
        sw_json_next(p);
        if (sw_json_peek(p) == '+' || sw_json_peek(p) == '-') sw_json_next(p);
        if (!(sw_json_peek(p) >= '0' && sw_json_peek(p) <= '9')) {
            sw_json_set_error(p, SW_JSON_ERR_INVALID_NUMBER);
            return NULL;
        }
        while (sw_json_peek(p) >= '0' && sw_json_peek(p) <= '9') sw_json_next(p);
    }

    num = strtod(p->text + start_pos, &end);
    if (end != p->text + p->pos || !isfinite(num)) {
        sw_json_set_error(p, SW_JSON_ERR_INVALID_NUMBER);
        return NULL;
    }
    sw_json* node = sw_json_new(SW_JSON_NUMBER);
    if (node != NULL) node->as.number = num;
    if (node == NULL) {
        sw_json_set_error(p, SW_JSON_ERR_OOM);
        return NULL;
    }
    return node;
}

static b8 sw_json_consume_literal(sw_json_parser* p, const char* literal, sz len) {
    if (p == NULL || literal == NULL || len > p->len - p->pos) return false;
    if (strncmp(p->text + p->pos, literal, len) != 0) return false;
    for (sz i = 0; i < len; ++i) sw_json_next(p);
    return true;
}

static sw_json* sw_json_node_or_oom(sw_json_parser* p, sw_json* node) {
    if (node == NULL) sw_json_set_error(p, SW_JSON_ERR_OOM);
    return node;
}

static sw_json* sw_json_parse_value(sw_json_parser* p) {
    sw_json_skip_ws(p);
    char c = sw_json_peek(p);
    if (c == '\0') { sw_json_set_error(p, SW_JSON_ERR_EOF); return NULL; }
    if (c == '{') return sw_json_parse_object(p);
    if (c == '[') return sw_json_parse_array(p);
    if (c == '"') {
        char* str = sw_json_parse_string(p);
        if (str == NULL) return NULL;
        sw_json* node = sw_json_new(SW_JSON_STRING);
        if (node != NULL) node->as.string = str;
        else free(str);
        if (node == NULL) sw_json_set_error(p, SW_JSON_ERR_OOM);
        return node;
    }
    if (c == 't') {
        if (sw_json_consume_literal(p, "true", 4)) {
            sw_json* node = sw_json_new(SW_JSON_BOOL);
            if (node != NULL) node->as.boolean = true;
            return sw_json_node_or_oom(p, node);
        }
        sw_json_set_error(p, SW_JSON_ERR_UNEXPECTED_CHAR); return NULL;
    }
    if (c == 'f') {
        if (sw_json_consume_literal(p, "false", 5)) {
            sw_json* node = sw_json_new(SW_JSON_BOOL);
            if (node == NULL) sw_json_set_error(p, SW_JSON_ERR_OOM);
            return node;
        }
        sw_json_set_error(p, SW_JSON_ERR_UNEXPECTED_CHAR); return NULL;
    }
    if (c == 'n') {
        if (sw_json_consume_literal(p, "null", 4)) return sw_json_node_or_oom(p, sw_json_new(SW_JSON_NULL));
        sw_json_set_error(p, SW_JSON_ERR_UNEXPECTED_CHAR); return NULL;
    }
    if (c == '-' || (c >= '0' && c <= '9')) return sw_json_parse_number(p);
    sw_json_set_error(p, SW_JSON_ERR_UNEXPECTED_CHAR);
    return NULL;
}

sw_json* sw_json_parse(const char* text, sw_json_error* out_err) {
    sw_json_parser p = {0};
    p.text = text ? text : "";
    p.len = strlen(p.text);
    p.pos = 0;
    p.line = 1;
    p.column = 1;
    p.error.code = SW_JSON_OK;
    sw_json* root = sw_json_parse_value(&p);
    if (root == NULL) {
        if (out_err != NULL) *out_err = p.error;
        return NULL;
    }
    sw_json_skip_ws(&p);
    if (p.pos != p.len) {
        sw_json_set_error(&p, SW_JSON_ERR_TRAILING_CHAR);
        sw_json_free(root);
        if (out_err != NULL) *out_err = p.error;
        return NULL;
    }
    if (out_err != NULL) *out_err = p.error;
    return root;
}
