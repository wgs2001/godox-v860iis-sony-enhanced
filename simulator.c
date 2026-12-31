#include "control.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct flash restore(const char *path) {
    uint8_t r[4];
    FILE *in = fopen(path, "rb");
    if (!in) return boot(NULL);
    bool ok = fread(r, 1, sizeof r, in) == sizeof r && fgetc(in) == EOF;
    fclose(in);
    return boot(ok ? r : NULL);
}

static bool persist(const struct flash *f) {
    uint8_t r[4];
    save_fec(f, r);
    FILE *out = fopen("sim.fec.tmp", "wb");
    if (!out) return false;
    bool ok = fwrite(r, 1, sizeof r, out) == sizeof r;
    return fclose(out) == 0 && ok && rename("sim.fec.tmp", "sim.fec") == 0;
}

int main(void) {
    struct flash f = restore("sim.fec");
    char line[80];
    puts("+/- dial | m toggle | r restart | s sleep | f fine | t lock | q quit");
    puts("p N = mock TTL main flash, b N = measured error (units of 1/30 EV)");
    for (;;) {
        printf("%s %s FEC %+.2f EV (corrected %+.2f) M %.2f EV from full, step 1/%d\n",
            f.asleep ? "sleep" : "ready", f.mode == TTL ? "TTL" : "M",
            f.fec/30., effective_fec(&f)/30., f.power/30., f.fine ? 10 : 3);
        if (!fgets(line, sizeof line, stdin) || line[0]=='q') return 0;
        int old = f.fec;
        char *end;
        long n;
        switch (line[0]) {
        case '+': case '-': handle(&f,ON_CAMERA_HOME,DIAL,line[0]=='+'?1:-1); break;
        case 's': handle(&f,ON_CAMERA_HOME,SLEEP,0); break;
        case 'm': handle(&f,ON_CAMERA_HOME,TOGGLE,0); break;
        case 'r': f = restore("sim.fec"); break;
        case 'f': if (!f.asleep) f.fine = !f.fine; break;
        case 't':
            if (handle(&f,ON_CAMERA_HOME,TCM,0)==NO_SAMPLE) puts("No confirmed TTL sample");
            break;
        case 'b': case 'p':
            n = strtol(line+1,&end,10);
            if (end==line+1 || (*end && *end!='\n') || n < -240 || n > 30) {
                puts("Invalid input");
                break;
            }
            if (line[0]=='b') calibrate(&f,(int)n);
            else ttl_result(&f,true,(int)n);
            break;
        default: puts("Unknown command");
        }
        if (old != f.fec && !persist(&f)) { perror("sim.fec"); return 1; }
    }
}
