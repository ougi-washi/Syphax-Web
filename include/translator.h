#ifndef SW_TRANSLATOR_H
#define SW_TRANSLATOR_H

#include "export.h"
#include "base/types.h"

#ifdef __cplusplus
extern "C" {
#endif

////////////////
//~ Languages

typedef enum sw_language_direction {
    SW_LANGUAGE_DIRECTION_LTR,
    SW_LANGUAGE_DIRECTION_RTL,
    SW_LANGUAGE_DIRECTION_TTB
} sw_language_direction;

typedef struct sw_language {
    const c8* code;
    const c8* label;
    sw_language_direction direction;
} sw_language;

////////////////
//~ Translation

typedef struct sw_translator sw_translator;

SW_API sw_translator* sw_translator_create(const c8* path);
SW_API sw_translator* sw_translator_from_json(const c8* json);
SW_API void sw_translator_destroy(sw_translator* translator);
SW_API const sw_language* sw_languages(const sw_translator* translator, sz* count);
SW_API const c8* sw_t(const sw_translator* translator, const c8* lang, const c8* text);

#ifdef __cplusplus
}
#endif

#endif
