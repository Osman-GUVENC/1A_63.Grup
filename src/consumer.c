#include "system.h"

/* Okuma ve yazma ayrı kritik bölgelerdir. İşlem boyunca değer yalnızca
   bu iş parçacığının yığınındadır. Aktarım bitmeden yeni okuma yapılmaz. */
TASK(consumer) {
    Worker *w = arg;
    int value;
    if (!pause_work(0)) return 0;
    test_locks(w);
    while (transfer(w, w->in, &value, false)) {
        if (!pause_work(w->ms)) break;
        if (w->out != NONE && !transfer(w, w->out, &value, true)) break;
        ++w->done; /* Diğer iş parçacıkları bu sayacı ancak join sonrası okur. */
    }
    return 0;
}
