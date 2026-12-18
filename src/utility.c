#ifndef _WIN32
#    ifndef _XOPEN_SOURCE
#        define _XOPEN_SOURCE 700
#    endif
#    ifndef _POSIX_C_SOURCE
#        define _POSIX_C_SOURCE 200809L
#    endif
#endif

#include "utility.h"
#include "internal.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

char* sw_strdup_cstr(const c8* str) {
    if (str == NULL) {
        return NULL;
    }
    return sw_strdup_range(str, strlen(str));
}

char* sw_strdup_range(const c8* str, sz len) {
    char* out = (char*)malloc(len + 1);
    if (out == NULL) {
        return NULL;
    }
    if (len > 0) {
        memcpy(out, str, len);
    }
    out[len] = '\0';
    return out;
}

int sw_stricmp_ascii(const c8* lhs, const c8* rhs) {
    if (lhs == NULL && rhs == NULL) {
        return 0;
    }
    if (lhs == NULL) {
        return -1;
    }
    if (rhs == NULL) {
        return 1;
    }

    while (*lhs != '\0' && *rhs != '\0') {
        const int lhs_ch = tolower((unsigned char)*lhs);
        const int rhs_ch = tolower((unsigned char)*rhs);
        if (lhs_ch != rhs_ch) {
            return lhs_ch - rhs_ch;
        }
        ++lhs;
        ++rhs;
    }
    return (int)((unsigned char)*lhs) - (int)((unsigned char)*rhs);
}

const c8* sw_strcasestr_ascii(const c8* haystack, const c8* needle) {
    sz needle_len;
    sz haystack_len;
    sz i;
    sz j;

    if (haystack == NULL || needle == NULL) {
        return NULL;
    }

    needle_len = strlen(needle);
    haystack_len = strlen(haystack);

    if (needle_len == 0) {
        return haystack;
    }

    if (needle_len > haystack_len) {
        return NULL;
    }

    for (i = 0; i + needle_len <= haystack_len; ++i) {
        for (j = 0; j < needle_len; ++j) {
            if (tolower((unsigned char)haystack[i + j]) != tolower((unsigned char)needle[j])) {
                break;
            }
        }
        if (j == needle_len) {
            return haystack + i;
        }
    }

    return NULL;
}

b8 sw_matches_query(const c8* text, const c8* query, b8 case_sensitive) {
    sz query_len;
    sz text_len;
    sz i;
    sz j;

    if (text == NULL || query == NULL) {
        return 0;
    }

    query_len = strlen(query);
    text_len = strlen(text);

    if (query_len == 0) {
        return 1;
    }
    if (query_len > text_len) {
        return 0;
    }

    for (i = 0; i + query_len <= text_len; ++i) {
        for (j = 0; j < query_len; ++j) {
            c8 text_ch = text[i + j];
            c8 query_ch = query[j];

            if (!case_sensitive) {
                text_ch = (c8)tolower((unsigned char)text_ch);
                query_ch = (c8)tolower((unsigned char)query_ch);
            }

            if (text_ch != query_ch) {
                break;
            }
        }
        if (j == query_len) {
            return 1;
        }
    }

    return 0;
}

f64 sw_now_ms(void) {
#ifdef _WIN32
    LARGE_INTEGER frequency;
    LARGE_INTEGER counter;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&counter);
    return ((f64)counter.QuadPart * 1000.0) / (f64)frequency.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ((f64)ts.tv_sec * 1000.0) + ((f64)ts.tv_nsec / 1000000.0);
#endif
}
