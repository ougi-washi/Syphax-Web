#ifndef _WIN32
#    ifndef _POSIX_C_SOURCE
#        define _POSIX_C_SOURCE 200809L
#    endif
#endif

#include "base/thread.h"

#ifdef _WIN32
#include <stdlib.h>

typedef struct {
    sw_thread_fn fn;
    void* arg;
} sw_thread_start;

static DWORD WINAPI sw_thread_entry(void* data) {
    sw_thread_start start = *(sw_thread_start*)data;
    free(data);
    start.fn(start.arg);
    return 0;
}

b8 sw_thread_create(sw_thread* thread, sw_thread_fn fn, void* arg) {
    if (!thread || !fn) return false;
    sw_thread_start* start = malloc(sizeof(*start));
    if (!start) return false;
    *start = (sw_thread_start){fn, arg};
    *thread = CreateThread(NULL, 0, sw_thread_entry, start, 0, NULL);
    if (!*thread) free(start);
    return *thread != NULL;
}

b8 sw_thread_join(sw_thread* thread) {
    if (!thread || !*thread || WaitForSingleObject(*thread, INFINITE) != WAIT_OBJECT_0) return false;
    if (!CloseHandle(*thread)) return false;
    *thread = NULL;
    return true;
}

void sw_thread_sleep_ms(u32 ms) {
    if (ms == INFINITE) {
        Sleep(ms - 1);
        ms = 1;
    }
    Sleep(ms);
}

b8 sw_mutex_init(sw_mutex* mutex) {
    return mutex && InitializeCriticalSectionAndSpinCount(mutex, 0);
}

void sw_mutex_lock(sw_mutex* mutex) { EnterCriticalSection(mutex); }
void sw_mutex_unlock(sw_mutex* mutex) { LeaveCriticalSection(mutex); }
void sw_mutex_destroy(sw_mutex* mutex) { DeleteCriticalSection(mutex); }

#else
#include <errno.h>
#include <time.h>

b8 sw_thread_create(sw_thread* thread, sw_thread_fn fn, void* arg) {
    return thread && fn && pthread_create(thread, NULL, fn, arg) == 0;
}

b8 sw_thread_join(sw_thread* thread) {
    return thread && pthread_join(*thread, NULL) == 0;
}

void sw_thread_sleep_ms(u32 ms) {
    struct timespec delay = {ms / 1000, (long)(ms % 1000) * 1000000L};
    while (nanosleep(&delay, &delay) == -1 && errno == EINTR) {}
}

b8 sw_mutex_init(sw_mutex* mutex) {
    return mutex && pthread_mutex_init(mutex, NULL) == 0;
}

void sw_mutex_lock(sw_mutex* mutex) { pthread_mutex_lock(mutex); }
void sw_mutex_unlock(sw_mutex* mutex) { pthread_mutex_unlock(mutex); }
void sw_mutex_destroy(sw_mutex* mutex) { pthread_mutex_destroy(mutex); }
#endif
