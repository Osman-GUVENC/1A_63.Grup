#include "system.h"
#include <assert.h>
#include <stdarg.h>

/* Çağıran monitörü tutar. Kilitlenme kanıtları örnekleme sınırından muaftır. */
void log_event(bool always, const char *format, ...) {
    if (!always && sys.events++ >= sys.limit) return;
    printf("[%10.3f ms] ", (now_us()-sys.start)/1000.0);
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    putchar('\n');
}

/* Sahte uyanma yeni bir bekleme sayılmaz. Neden değişse bile ilk zaman
   korunur. Koşul sağlandığında veya deney bittiğinde aralık kapanır. */
void block_on(Worker *w, State state, int target) {
    if (w->state == READY) {
        w->entered = now_us();
        ++w->waits;
    }
    if (state != w->state || target != w->target) {
        const char *reason[] = {"hazır","boş","dolu","kilitli","bariyer"};
        log_event(false,"%s bekliyor: %c %s",w->name,'A'+target,reason[state]);
    }
    w->state = state;
    w->target = target;
    wait_event(); /* Kilidi atomik olarak bırakır, dönüşte geri alır. */
}
void resume_work(Worker *w) {
    if (w->state != READY) {
        uint64_t t = now_us();
        if (t > sys.end) t = sys.end;
        if (t > w->entered) w->blocked += t - w->entered;
        w->state = READY;
        w->target = NONE;
    }
}

/* Okuma indisi baştır. Yazma indisi baş ve doluluktan hesaplanır.
   Her uyanışta koşul tekrar sınanır. */
bool transfer(Worker *w, int id, int *value, bool write) {
    Buffer *b = &sys.buffers[id];
    lock();
    while (!sys.stopping && now_us() < sys.end) {
        State why = READY;
        if (b->owner != NONE) why = BUSY;
        else if (write && b->size == b->capacity) why = FULL;
        else if (!write && !b->size) why = EMPTY;
        if (why == READY) break;
        if (w->state == READY) ++w->contention;
        block_on(w, why, id);
    }
    resume_work(w);
    if (sys.stopping || now_us() >= sys.end) {
        unlock();
        return false;
    }
    log_event(false,"%s monitör kilidini aldı (%c)",w->name,'A'+id);
    if (write) {
        /* Üretici sıra numarası verir. Aktarıcı aynı işi taşır. */
        if (w->in == NONE) *value = ++sys.next_value;
        b->items[(b->head + b->size) % b->capacity] = *value;
        ++b->size;
        if (b->size > b->peak) b->peak = b->size;
        ++b->puts;
        ++w->puts;
    } else {
        *value = b->items[b->head];
        b->head = (b->head+1) % b->capacity;
        --b->size;
        ++b->gets;
        ++w->gets;
    }
    assert(b->size >= 0 && b->size <= b->capacity);
    log_event(false,"%s %c %s: %d | doluluk %d/%d",w->name,'A'+id,
              write ? "üretti" : "tüketti",*value,b->size,b->capacity);
    log_event(false,"%s monitör kilidini bırakıyor",w->name);
    notify_all();
    unlock();
    return true;
}

/* Başlangıç bariyeri tüm çalışanları aynı zaman penceresine alır.
   Son uykuyu, kalan deney süresine göre kısalt. */
bool pause_work(int ms) {
    lock();
    while (!sys.started && !sys.stopping) wait_event();
    uint64_t t = now_us(), end = sys.end;
    bool run = !sys.stopping && t < end;
    unlock();
    if (!run) return false;
    uint64_t remaining = (end-t+999)/1000;
    if (ms) sleep_ms(remaining < (uint64_t)ms ? (unsigned)remaining : (unsigned)ms);
    return now_us() < end;
}
