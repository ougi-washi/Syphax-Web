#include "translator.h"
#include "base/json.h"
#include "base/memory.h"
#include "base/string.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const c8* text;
    const sw_json* value;
} translation;

struct sw_translator {
    sw_json* dictionary;
    translation* entries;
    sz capacity;
    sw_language* languages;
    sz count, language_capacity;
    sz references;
};

static c8 fold(c8 ch) {
    if (ch == '_') return '-';
    return ch >= 'A' && ch <= 'Z' ? (c8)(ch + ('a' - 'A')) : ch;
}

static b8 same_code(const c8* code, const c8* lang, sz length) {
    for (sz i = 0; i < length; ++i) {
        if (!code[i] || fold(code[i]) != fold(lang[i])) return false;
    }
    return !code[length];
}

static b8 valid_code(const c8* code) {
    if (!code || fold(*code) < 'a' || fold(*code) > 'z') return false;
    for (sz i = 1; code[i]; ++i) {
        const c8 ch = fold(code[i]);
        if (ch == '-' && code[i + 1] && fold(code[i - 1]) != '-') continue;
        if ((ch < 'a' || ch > 'z') && (ch < '0' || ch > '9')) return false;
    }
    return true;
}

static sw_language_direction direction(const c8* code) {
    static const c8* const rtl[] = {
        "ar", "arc", "ckb", "dv", "fa", "he", "iw", "ks", "nqo", "ps", "sd", "syr", "ug", "ur", "yi"
    };
    static const c8* const scripts[] = {
        "Adlm", "Arab", "Hebr", "Mand", "Nkoo", "Rohg", "Samr", "Syrc", "Thaa"
    };
    const sz length = strcspn(code, "-_");
    if (code[length]) {
        const c8* script = code + length + 1;
        if (strcspn(script, "-_") == 4) {
            for (sz i = 0; i < sizeof(scripts) / sizeof(*scripts); ++i)
                if (same_code(scripts[i], script, 4)) return SW_LANGUAGE_DIRECTION_RTL;
            return SW_LANGUAGE_DIRECTION_LTR;
        }
    }
    for (sz i = 0; i < sizeof(rtl) / sizeof(*rtl); ++i)
        if (same_code(rtl[i], code, length)) return SW_LANGUAGE_DIRECTION_RTL;
    return SW_LANGUAGE_DIRECTION_LTR;
}

static b8 register_language(sw_translator* tr, const c8* code) {
    const sz length = strlen(code);
    for (sz i = 0; i < tr->count; ++i)
        if (same_code(tr->languages[i].code, code, length)) return true;

    sw_language* languages = sw_reserve(tr->languages, &tr->language_capacity, tr->count + 1, sizeof(*languages));
    if (!languages) return false;
    tr->languages = languages;
    c8* label = malloc(length + 1);
    if (!label) return false;
    for (sz i = 0; i < length; ++i)
        label[i] = code[i] >= 'a' && code[i] <= 'z' ? (c8)(code[i] - ('a' - 'A')) : code[i];
    label[length] = '\0';
    tr->languages[tr->count++] = (sw_language){code, label, direction(code)};
    return true;
}

static translation* lookup(const sw_translator* tr, const c8* text, const c8* lang, sz length) {
    u32 hash = 2166136261u;
    for (const c8* p = text; *p; ++p) hash = (hash ^ (u8)*p) * 16777619u;
    for (sz i = 0; i < length; ++i) hash = (hash ^ (u8)fold(lang[i])) * 16777619u;
    sz index = hash & (tr->capacity - 1);
    while (tr->entries[index].text) {
        translation* slot = &tr->entries[index];
        if (!strcmp(slot->text, text) && (slot->value ? same_code(slot->value->name, lang, length) : !length))
            return slot;
        index = (index + 1) & (tr->capacity - 1);
    }
    return &tr->entries[index];
}

static b8 build_index(sw_translator* tr) {
    const sw_json* root = tr->dictionary;
    if (!root || root->type != SW_JSON_OBJECT || !register_language(tr, "en")) return false;

    const sw_json_children sources = root->as.children;
    sz count = sources.count;
    for (sz i = 0; i < sources.count; ++i) {
        const sw_json* group = sources.items[i];
        if (group->type != SW_JSON_OBJECT || group->as.children.count > SIZE_MAX - count) return false;
        count += group->as.children.count;
    }
    tr->capacity = 8;
    while (tr->capacity / 2 < count) {
        if (tr->capacity > SIZE_MAX / sizeof(translation) / 2) return false;
        tr->capacity *= 2;
    }
    tr->entries = calloc(tr->capacity, sizeof(translation));
    if (!tr->entries) return false;

    for (sz i = 0; i < sources.count; ++i) {
        const sw_json* group = sources.items[i];
        translation* source = lookup(tr, group->name, NULL, 0);
        if (source->text) return false;
        source->text = group->name;
        for (sz j = 0; j < group->as.children.count; ++j) {
            const sw_json* value = group->as.children.items[j];
            if (value->type != SW_JSON_STRING || !valid_code(value->name)) return false;
            translation* slot = lookup(tr, group->name, value->name, strlen(value->name));
            if (slot->text || !register_language(tr, value->name)) return false;
            *slot = (translation){group->name, value};
        }
    }
    return true;
}

sw_translator* sw_translator_from_json(const c8* json) {
    sw_translator* tr = calloc(1, sizeof(*tr));
    if (!tr) return NULL;
    tr->references = 1;
    tr->dictionary = sw_json_parse(json, NULL);
    if (!build_index(tr)) {
        sw_translator_destroy(tr);
        return NULL;
    }
    return tr;
}

sw_translator* sw_translator_create(const c8* path) {
    if (!path || !*path) return NULL;
    FILE* file = fopen(path, "rb");
    if (!file) return NULL;
    sw_string_buffer json = {0};
    c8 chunk[4096];
    sw_translator* tr = NULL;
    for (;;) {
        const sz size = fread(chunk, 1, sizeof(chunk), file);
        if (memchr(chunk, 0, size) || !sw_string_append(&json, chunk, size)) break;
        if (size < sizeof(chunk)) {
            if (!ferror(file)) tr = sw_translator_from_json(json.data);
            break;
        }
    }
    sw_string_destroy(&json);
    fclose(file);
    return tr;
}

#ifdef __EMSCRIPTEN__
void sw_client_translator_retain(sw_translator* tr) {
    ++tr->references;
}

b8 sw_client_language_rtl(const c8* code) {
    return direction(code) == SW_LANGUAGE_DIRECTION_RTL;
}
#endif

void sw_translator_destroy(sw_translator* tr) {
    if (!tr || --tr->references) return;
    for (sz i = 0; i < tr->count; ++i) free((void*)tr->languages[i].label);
    free(tr->languages);
    free(tr->entries);
    sw_json_free(tr->dictionary);
    free(tr);
}

const sw_language* sw_languages(const sw_translator* tr, sz* count) {
    if (count) *count = tr ? tr->count : 0;
    return tr ? tr->languages : NULL;
}

const c8* sw_t(const sw_translator* tr, const c8* lang, const c8* text) {
    if (!tr || !lang || !text) return text;
    sz length = strlen(lang);
    while (length) {
        const translation* slot = lookup(tr, text, lang, length);
        if (slot->value) return slot->value->as.string;
        while (length && fold(lang[length - 1]) != '-') --length;
        if (length) --length;
    }
    return text;
}
