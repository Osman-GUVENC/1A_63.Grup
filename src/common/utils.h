#ifndef UTILS_H
#define UTILS_H
#include <stdint.h>

/* Tek bir monitörün taşınabilir işletim sistemi arayüzü. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
typedef HANDLE Thread;
#define TASK(name) unsigned __stdcall name(void *arg)
#else
#include <pthread.h>
typedef pthread_t Thread;
#define TASK(name) void *name(void *arg)
#endif

void sync_init(void);
void sync_destroy(void);
void lock(void);
void unlock(void);
void wait_event(void);
void notify_all(void);
int launch(Thread *t, TASK((*fn)), void *data);
void join_thread(Thread t);
uint64_t now_us(void);
void sleep_ms(unsigned ms);
#endif
