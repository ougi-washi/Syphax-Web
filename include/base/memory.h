#ifndef SW_BASE_MEMORY_H
#define SW_BASE_MEMORY_H

#include "base/types.h"
#include "export.h"

#ifdef __cplusplus
extern "C" {
#endif

////////////////
//~ Capacity

SW_API void* sw_reserve(void* data, sz* capacity, sz count, sz stride);

#ifdef __cplusplus
}
#endif

#endif
