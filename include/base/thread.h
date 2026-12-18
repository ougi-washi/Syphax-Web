#ifndef SW_BASE_THREAD_H
#define SW_BASE_THREAD_H

#include "base/types.h"
#include "export.h"

#ifdef _WIN32
#    ifndef WIN32_LEAN_AND_MEAN
#        define WIN32_LEAN_AND_MEAN
#    endif
#    include <windows.h>
typedef HANDLE sw_thread;
typedef CRITICAL_SECTION sw_mutex;
#else
#    include <pthread.h>
typedef pthread_t sw_thread;
typedef pthread_mutex_t sw_mutex;
#endif

#ifdef __cplusplus
extern "C" {
#endif

////////////////
//~ Threads

typedef void* (*sw_thread_fn)(void* arg);

SW_API b8 sw_thread_create(sw_thread* thread, sw_thread_fn fn, void* arg);
SW_API b8 sw_thread_join(sw_thread* thread);
SW_API void sw_thread_sleep_ms(u32 ms);

////////////////
//~ Mutexes

SW_API b8 sw_mutex_init(sw_mutex* mutex);
SW_API void sw_mutex_lock(sw_mutex* mutex);
SW_API void sw_mutex_unlock(sw_mutex* mutex);
SW_API void sw_mutex_destroy(sw_mutex* mutex);

#ifdef __cplusplus
}
#endif

#endif
