#ifndef SYSTEM_H
#define SYSTEM_H
#include "common/utils.h"
#include <stdbool.h>
#include <stdio.h>

enum { MAX_WORKERS = 64, BUFFERS = 2, NONE = -1 };
typedef enum { READY, EMPTY, FULL, BUSY, GATE } State;
typedef struct {
    int capacity, head, size, peak;
    int *items;
    int owner;              /* Monitörün yönettiği özel erişim hakkı */
    uint64_t puts, gets;
} Buffer;

typedef struct {
    char name[16];
    int in, out, ms;        /* NONE girdi: üretici, NONE çıktı: son tüketici */
    bool connected, timed, tested;
    State state;
    int target;
    uint64_t entered, blocked, waits, puts, gets, done, contention;
    Thread thread;
} Worker;

typedef struct {
    Worker workers[MAX_WORKERS];
    Buffer buffers[BUFFERS];
    int count, seconds, pair[2], arrived;
    bool started, stopping, cancel, episode;
    uint64_t start, end, events, limit, deadlocks, stalls;
    bool stalled;
    int next_value;
} System;
extern System sys;

bool read_config(const char *path);
void log_event(bool always, const char *format, ...);
void block_on(Worker *w, State state, int target);
void resume_work(Worker *w);
bool transfer(Worker *w, int b, int *value, bool write);
bool pause_work(int ms);
TASK(producer);
TASK(consumer);
void test_locks(Worker *w);
void inspect(void);
int summary(void);
#endif
