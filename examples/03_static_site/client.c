#include "languages.h"

static void ready(const sw_result* result, void* ctx) {
    (void)ctx;
    mount_languages(result);
    const c8* lang = sw_get_language(SW_DOCUMENT);
    sw_set_query(sw_get("#overview"), "lang", lang);
    sw_set_query(sw_get("#report"), "lang", lang);
    sw_set_query(sw_get("#about"), "lang", lang);
}

int main(void) {
    return !sw_fetch(&(sw_fetch_desc){.url = "/translations.json", .done = ready});
}
