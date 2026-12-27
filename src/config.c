#include "system.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* Yalnızca tam eşleşen belirteçleri kabul et. Örneğin P1x, P1 sayılmaz. */
static int positive(const char *s, int max) {
    if (!isdigit((unsigned char)*s)) return 0;
    char *end;
    long x = strtol(s, &end, 10);
    return *end || x < 1 || x > max ? 0 : (int)x;
}
static int buffer_id(const char *s) {
    return (*s == 'A' || *s == 'B') && !s[1] ? *s - 'A' : NONE;
}
static int worker_id(const char *s) {
    if ((*s != 'P' && *s != 'C') || s[1] == '0' || !positive(s+1,999999))
        return NONE;
    for (int i = 0; i < sys.count; ++i)
        if (!strcmp(sys.workers[i].name, s)) return i;
    if (sys.count == MAX_WORKERS) return NONE;
    Worker *w = &sys.workers[sys.count];
    strcpy(w->name, s);
    w->in = w->out = w->target = NONE;
    return sys.count++;
}

/* Hız satırı bağlantıdan önce de gelebilir. Eksik hızlar en son tamamlanır. */
static bool parse_line(char *s) {
    char *p = strchr(s, ':');
    if (p) {
        *p++ = 0;
        if (!strcmp(s, "t")) {
            if (sys.seconds) return false;
            return (sys.seconds = positive(p, 86400)) != 0;
        }
        if (!strcmp(s, "deadlock")) {
            char *q = strchr(p, ',');
            if (!q || sys.pair[0] != NONE) return false;
            *q++ = 0;
            sys.pair[0] = worker_id(p);
            sys.pair[1] = worker_id(q);
            return sys.pair[0] >= 0 && sys.pair[1] >= 0 && sys.pair[0] != sys.pair[1];
        }
        int id = worker_id(s);
        if (id < 0 || sys.workers[id].timed) return false;
        sys.workers[id].timed = true;
        return (sys.workers[id].ms = positive(p,60000)) != 0;
    }
    if ((s[0]=='A' || s[0]=='B') && s[1]=='[') {
        Buffer *b = &sys.buffers[s[0]-'A'];
        size_t len = strlen(s);
        if (s[len-1] != ']' || b->capacity) return false;
        s[len-1] = 0;
        return (b->capacity = positive(s+2,1000000)) != 0;
    }
    p = strchr(s, '>');
    if (!p) return false;
    *p++ = 0;
    int in = NONE, out = NONE, id;
    if (*s == 'P') {
        id = worker_id(s);
        if ((out = buffer_id(p)) < 0) return false;
    } else {
        if ((in = buffer_id(s)) < 0 || *p != 'C') return false;
        char *q = strchr(p, '>');
        if (q) {
            *q++ = 0;
            out = buffer_id(q);
            if (out < 0 || in == out) return false;
        }
        id = worker_id(p);
    }
    if (id < 0 || sys.workers[id].connected) return false;
    Worker *w = &sys.workers[id];
    w->connected = true;
    w->in = in;
    w->out = out;
    return true;
}

bool read_config(const char *path) {
    FILE *fp = fopen(path, "r");
    if (!fp) { perror(path); return false; }
    sys.pair[0] = sys.pair[1] = NONE;
    char line[1024];
    int number = 0;
    while (fgets(line, sizeof line, fp)) {
        ++number;
        if (!strchr(line,'\n') && !feof(fp)) goto invalid;
        char *s = line;
        if (number == 1 && !strncmp(s,"\xef\xbb\xbf",3)) s += 3;
        char *comment = strstr(s,"//");
        if (comment) *comment = 0;
        char *dest = line;
        for (; *s; ++s) if (!isspace((unsigned char)*s)) *dest++ = *s;
        *dest = 0;
        if (line[0] && !parse_line(line)) goto invalid;
    }
    bool ok = !ferror(fp);
    fclose(fp);
    if (!ok || sys.count < 3 || !sys.seconds) {
        fprintf(stderr,"Okuma hatası, eksik süre veya üçten az iş parçacığı.\n");
        return false;
    }
    for (int i=0; i<sys.count; ++i) {
        Worker *w = &sys.workers[i];
        if (!w->connected || (w->in >= 0 && !sys.buffers[w->in].capacity) ||
            (w->out >= 0 && !sys.buffers[w->out].capacity)) {
            fprintf(stderr,"%s için bağlantı veya tampon eksik.\n",w->name);
            return false;
        }
        if (!w->timed) {
            w->ms = 10;
            fprintf(stderr,"%s için varsayılan süre 10 ms.\n",w->name);
        }
    }
    if (sys.pair[0] >= 0) {
        Worker *a = &sys.workers[sys.pair[0]], *b = &sys.workers[sys.pair[1]];
        if (a->in < 0 || a->out < 0 || a->in != b->out || b->in != a->out) {
            fputs("Deney çifti ters yönlü iki aktarıcı olmalı.\n",stderr);
            return false;
        }
    }
    return true;
invalid:
    fprintf(stderr,"%s satır %d: geçersiz veya yinelenen tanım.\n",path,number);
    fclose(fp);
    return false;
}
