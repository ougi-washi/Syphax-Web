#ifndef SW_UTILITY_H
#define SW_UTILITY_H

#include "export.h"
#include "base/types.h"

#ifdef __cplusplus
extern "C" {
#endif

SW_API b8 sw_matches_query(const c8* text, const c8* query, b8 case_sensitive);

#ifdef __cplusplus
}
#endif

#endif
