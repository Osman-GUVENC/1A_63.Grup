#include "system.h"
#include <stdlib.h>
#include <inttypes.h>
#include <string.h>

System sys;

/* Özet yalnızca bütün çalışanlar döndükten sonra oluşturulur.
   Bir ara aktarım, son kullanıcıya ulaşan ikinci bir iş değildir. */
int summary(void) {
    uint64_t done=0, taken=0, waits=0, blocked=0, pending=0, queued=0;
    bool valid = true;
    puts("\nKimlik    Yazma    Okuma    Biten   Bekleme   Bloke(ms)   Ort.(ms)   Çekişme");
    for (int i=0; i<sys.count; ++i) {
        Worker *w = &sys.workers[i];
        printf("%-7s %7" PRIu64 " %8" PRIu64 " %8" PRIu64 " %9" PRIu64
               " %11.3f %10.3f %9" PRIu64 "\n", w->name,w->puts,w->gets,w->done,
               w->waits,w->blocked/1000.,w->waits ? w->blocked/1000./w->waits : 0.,w->contention);
        taken += w->gets;
        if (w->out == NONE) done += w->done;
        pending += w->gets - w->done;
        waits += w->waits;
        blocked += w->blocked;
    }
    for (int i=0; i<BUFFERS; ++i) {
        Buffer *b = &sys.buffers[i];
        if (!b->capacity) continue;
        printf("%c: yazma=%" PRIu64 " okuma=%" PRIu64 " kalan=%d tepe=%d kapasite=%d\n",
               'A'+i,b->puts,b->gets,b->size,b->peak,b->capacity);
        queued += b->size;
        valid &= b->puts == b->gets + b->size && b->peak <= b->capacity;
    }
    valid &= (uint64_t)sys.next_value == done + pending + queued;
    printf("Üretilen=%d Tamamlanan=%" PRIu64 " İşlemde=%" PRIu64 " Kuyrukta=%" PRIu64
           " Denge=%s\n",sys.next_value,done,pending,queued,valid ? "OK" : "HATA");
    printf("Verim=%.3f iş/sn | Okuma=%.3f öğe/sn | Bekleme=%" PRIu64
           " | Ortalama=%.3f ms | ToplamBloke=%.3f ms\n",
           (double)done/sys.seconds,(double)taken/sys.seconds,waits,
           waits ? blocked/1000./waits : 0.,blocked/1000.);
    printf("Kilitlenme=%" PRIu64 " | Sıklık=%.3f olay/dk | ÇevrimsizTıkanma=%" PRIu64 "\n",
           sys.deadlocks,sys.deadlocks*60./sys.seconds,sys.stalls);
    return valid ? 0 : 1;
}

static int run(void) {
    int launched=0;
    for (; launched<sys.count; ++launched) {
        Worker *w = &sys.workers[launched];
        if (!launch(&w->thread,w->in == NONE ? producer : consumer,w)) break;
    }
    lock();
    if (launched == sys.count) {
        sys.start = now_us();
        sys.end = sys.start + (uint64_t)sys.seconds * 1000000;
        sys.started = true;
        notify_all();
        /* Ana iş parçacığı aynı zamanda denetleyicidir. */
        while (now_us() < sys.end) {
            inspect();
            uint64_t now = now_us();
            if (now >= sys.end) break;
            uint64_t left = (sys.end - now + 999)/1000;
            unlock();
            sleep_ms(left < 10 ? (unsigned)left : 10);
            lock();
        }
        log_event(true,"Ölçüm sonu. Çalışanlar uyandırılıyor.");
    } else {
        fprintf(stderr,"İş parçacığı oluşturulamadı.\n");
    }
    sys.stopping = true;
    notify_all();
    unlock();
    for (int i=0; i<launched; ++i) join_thread(sys.workers[i].thread);
    return launched == sys.count ? summary() : 1;
}

int main(int argc, char **argv) {
    if (argc < 2 || argc > 3 ||
        (argc == 3 && strcmp(argv[2],"--sample") && strcmp(argv[2],"--quiet"))) {
        fprintf(stderr,"Kullanım: %s dosya.cfg [--sample | --quiet]\n",argv[0]);
        return 2;
    }
    sys.limit = argc == 2 ? UINT64_MAX : !strcmp(argv[2],"--sample") ? 100 : 0;
    if (!read_config(argv[1])) return 2;
    sync_init();
    int rc = 1;
    for (int i=0; i<BUFFERS; ++i) {
        Buffer *b = &sys.buffers[i];
        b->owner = NONE;
        if (!b->capacity) continue;
        b->items = calloc(b->capacity,sizeof *b->items);
        if (!b->items) { fputs("Bellek yetersiz.\n",stderr); goto cleanup; }
    }
    printf("Dosya=%s | Süre=%d sn | Çalışan=%d | Kayıt=%s\n",argv[1],sys.seconds,
           sys.count,argc == 2 ? "tam" : sys.limit ? "ilk 100 olay" : "özet");
    fflush(stdout);
    rc = run();
cleanup:
    for (int i=0; i<BUFFERS; ++i) free(sys.buffers[i].items);
    sync_destroy();
    return rc;
}
