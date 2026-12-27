#include "system.h"

/* Üretim gecikmesinde monitör serbesttir. Tampon doluysa yer açılıncaya
   kadar transfer bekler. */
TASK(producer) {
    Worker *w = arg;
    int value;
    while (pause_work(w->ms)) {
        if (!transfer(w, w->out, &value, true)) break;
    }
    return 0;
}
