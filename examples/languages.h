#ifndef SW_EXAMPLE_LANGUAGES_H
#define SW_EXAMPLE_LANGUAGES_H

#include "client.h"

#include <string.h>

static inline void mount_languages(const sw_result* result) {
    sw_translator* tr = result->error ? NULL : sw_translator_from_json(result->data);
    if (!tr) {
        sw_notify("Could not load translations.", 3000);
        return;
    }

    sz count;
    const sw_language* languages = sw_languages(tr, &count);
    const c8* requested = sw_query("lang");
    if (!requested) requested = "en";
    if (!strcmp(requested, "jp")) requested = "ja";
    const c8* lang = "en";
    sw_node nav = sw_get("nav");
    for (sz i = 0; i < count; ++i) {
        const sw_language* language = &languages[i];
        sw_node link = sw_append_template(nav, "language");
        sw_set_text(link, language->label);
        sw_set_query(link, "lang", language->code);
        if (!strcmp(requested, language->code)) {
            lang = language->code;
            sw_set_class(link, "is-active", true);
        }
    }
    if (!sw_ui(SW_DOCUMENT, &(sw_ui_desc){.translator = tr, .lang = lang}))
        sw_notify("Could not initialize translations.", 3000);
    sw_translator_destroy(tr);
}

#endif
