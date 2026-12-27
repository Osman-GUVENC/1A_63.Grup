#include "system.h"
#include <inttypes.h>

/* Deney 3: koşul beklemesi monitörü bırakır, tamponun özel erişim
   hakkını bırakmaz. Denetleyici böylece çevrimi inceleyip çözebilir. */
void test_locks(Worker *w) {
    int me = (int)(w - sys.workers);
    if (me != sys.pair[0] && me != sys.pair[1]) return;
    lock();
    Buffer *first = &sys.buffers[w->in], *second = &sys.buffers[w->out];
    first->owner = me;
    log_event(true,"%s %c kilidini aldı.",w->name,'A'+w->in);
    ++sys.arrived;
    notify_all();
    while (!sys.stopping && sys.arrived < 2) block_on(w,GATE,w->in);
    resume_work(w);
    bool victim = me == sys.pair[1];
    while (!sys.stopping && second->owner != NONE && !(sys.cancel && victim)) {
        if (w->state == READY) {
            ++w->contention;
            log_event(true,"%s %c kilidini bekliyor.",w->name,'A'+w->out);
        }
        block_on(w,BUSY,w->out);
    }
    resume_work(w);
    if (!sys.stopping && !(sys.cancel && victim)) {
        second->owner = me;
        log_event(true,"%s %c kilidini aldı ve bıraktı.",w->name,'A'+w->out);
        second->owner = NONE;
    }
    first->owner = NONE;
    log_event(true,"%s %c kilidini bıraktı.",w->name,'A'+w->in);
    notify_all();
    unlock();
}

/* Her satır bir bit kümesidir. Boş tampon için olası yazıcıların,
   dolu tampon için olası okuyucuların herhangi biri yeterlidir.
   Koşulu sağlanmış fakat henüz uyanmamış çalışanı bağımlı sayma. */
static uint64_t dependencies(int i, bool *blocked) {
    Worker *w = &sys.workers[i];
    *blocked = false;
    if (w->state == READY || w->state == GATE) return 0;
    Buffer *b = &sys.buffers[w->target];
    if (w->state == BUSY) {
        if (b->owner == NONE) return 0;
        *blocked = true;
        return UINT64_C(1) << b->owner;
    }
    if ((w->state == EMPTY && b->size > 0) ||
        (w->state == FULL && b->size < b->capacity)) return 0;
    *blocked = true;
    uint64_t set = 0;
    for (int j=0; j<sys.count; ++j) {
        Worker *v = &sys.workers[j];
        if ((w->state == EMPTY ? v->out : v->in) == w->target)
            set |= UINT64_C(1) << j;
    }
    return set;
}

/* Yalnızca kapalı bekleme kümelerinde çevrim ara. Dışarıda çalışabilen
   tek bir sağlayıcı bile varsa satırı ele. Tüm tarama monitör altındadır. */
void inspect(void) {
    uint64_t edges[MAX_WORKERS], closed = 0, old, cycle = 0;
    for (int i=0; i<sys.count; ++i) {
        bool blocked;
        edges[i] = dependencies(i,&blocked);
        if (blocked) closed |= UINT64_C(1) << i;
    }
    do {
        old = closed;
        for (int i=0; i<sys.count; ++i)
            if (edges[i] & ~closed) closed &= ~(UINT64_C(1) << i);
    } while (old != closed);

    /* Geçişli kapanışta kendine ulaşan düğüm çevrimin üyesidir. */
    uint64_t reach[MAX_WORKERS];
    for (int i=0; i<sys.count; ++i) reach[i] = edges[i] & closed;
    for (int k=0; k<sys.count && closed; ++k)
        for (int i=0; i<sys.count; ++i)
            if (reach[i] & (UINT64_C(1)<<k)) reach[i] |= reach[k];
    for (int i=0; i<sys.count; ++i)
        cycle |= reach[i] & (UINT64_C(1)<<i);
    if (cycle && !sys.episode) {
        ++sys.deadlocks;
        log_event(true,"KİLİTLENME #%" PRIu64 " | kapalı bekleme çevrimi",sys.deadlocks);
        for (int i=0; i<sys.count; ++i) {
            if (!(closed & (UINT64_C(1)<<i))) continue;
            Worker *w = &sys.workers[i];
            const char *why = w->state == BUSY ? "kilit" : w->state == FULL ? "dolu" : "boş";
            log_event(true,"%s %c (%s) için bekliyor%s",w->name,'A'+w->target,why,
                      cycle & (UINT64_C(1)<<i) ? " [çevrim]" : "");
            for (int j=0; j<sys.count; ++j)
                if (edges[i] & (UINT64_C(1)<<j))
                    log_event(true,"  %s -> %s",w->name,sys.workers[j].name);
        }
    }
    /* Geri alma yalnızca kontrollü deney çiftine uygulanır. */
    if (sys.pair[1] >= 0 && !sys.cancel && (cycle & (UINT64_C(1)<<sys.pair[1]))) {
        sys.cancel = true;
        log_event(true,"Kurtarma: %s ikinci kilit isteğini geri alacak.",
                  sys.workers[sys.pair[1]].name);
        notify_all();
    }
    bool stalled = closed && !cycle;
    if (stalled && !sys.stalled) {
        ++sys.stalls;
        log_event(true,"Çevrimsiz tıkanma: sağlayıcı yok.");
    }
    sys.stalled = stalled;
    sys.episode = cycle != 0;
}
