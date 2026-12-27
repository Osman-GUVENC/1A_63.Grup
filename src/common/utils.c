#include "utils.h"
#include <stdio.h>
#include <stdlib.h>

/* Zaman ölçümü duvar saatinin ileri/geri ayarlanmasından etkilenmez. */
static void check(int failed) {
    if (failed) {
        fputs("İşletim sistemi eşzamanlama hatası.\n", stderr);
        abort();
    }
}

#ifdef _WIN32
#include <process.h>
#include <mmsystem.h>
static CRITICAL_SECTION mutex;
static CONDITION_VARIABLE changed;
static LARGE_INTEGER freq, origin;
static int precise;

void sync_init(void) {
    InitializeCriticalSection(&mutex);
    InitializeConditionVariable(&changed);
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&origin);
    precise = timeBeginPeriod(1) == TIMERR_NOERROR;
}
void sync_destroy(void) {
    if (precise) timeEndPeriod(1);
    DeleteCriticalSection(&mutex);
}
void lock(void) { EnterCriticalSection(&mutex); }
void unlock(void) { LeaveCriticalSection(&mutex); }
void wait_event(void) {
    check(!SleepConditionVariableCS(&changed, &mutex, INFINITE));
}
void notify_all(void) { WakeAllConditionVariable(&changed); }
int launch(Thread *t, TASK((*fn)), void *data) {
    *t = (HANDLE)_beginthreadex(NULL, 0, fn, data, 0, NULL);
    return *t != NULL;
}
void join_thread(Thread t) {
    check(WaitForSingleObject(t, INFINITE) != WAIT_OBJECT_0);
    CloseHandle(t);
}
uint64_t now_us(void) {
    LARGE_INTEGER n;
    QueryPerformanceCounter(&n);
    return (uint64_t)(n.QuadPart - origin.QuadPart) * 1000000ULL / freq.QuadPart;
}
void sleep_ms(unsigned ms) { Sleep(ms); }
#else
#include <time.h>
#include <errno.h>
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
void sync_init(void) {}
void sync_destroy(void) {
    check(pthread_cond_destroy(&changed));
    check(pthread_mutex_destroy(&mutex));
}
void lock(void) { check(pthread_mutex_lock(&mutex)); }
void unlock(void) { check(pthread_mutex_unlock(&mutex)); }
void wait_event(void) { check(pthread_cond_wait(&changed, &mutex)); }
void notify_all(void) { check(pthread_cond_broadcast(&changed)); }
int launch(Thread *t, TASK((*fn)), void *data) {
    return pthread_create(t, NULL, fn, data) == 0;
}
void join_thread(Thread t) { check(pthread_join(t, NULL)); }
uint64_t now_us(void) {
    struct timespec n;
    check(clock_gettime(CLOCK_MONOTONIC, &n));
    return (uint64_t)n.tv_sec * 1000000ULL + n.tv_nsec / 1000;
}
/* sleep() saniye kabul ettiği için milisaniyelik karşılığını kullanıyoruz. */
void sleep_ms(unsigned ms) {
    struct timespec d = {ms / 1000, (long)(ms % 1000) * 1000000L};
    while (nanosleep(&d, &d) && errno == EINTR) {}
}
#endif
