#include "base/memory.h"

#include <stdlib.h>

void* sw_reserve(void* data, sz* capacity, sz count, sz stride) {
    if (!capacity || !stride || (!data && *capacity)) return NULL;
    const sz limit = SIZE_MAX / stride;
    if (count > limit || *capacity > limit) return NULL;
    if (count <= *capacity) return data;

    sz next = *capacity ? *capacity : 8;
    if (*capacity && next <= limit / 2) next *= 2;
    if (next < count || next > limit) next = count;

    void* replacement = realloc(data, next * stride);
    if (replacement) *capacity = next;
    return replacement;
}
