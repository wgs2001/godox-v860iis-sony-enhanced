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
    puts("+/- dial | m MODE | d double SET | r restart | s sleep | q quit");
    for (;;) {
        if (f.asleep) puts("Sleep");
        else if (f.mode == TTL) printf("TTL  %+.1f EV\n", f.fec / 30.);
        else {
            int stops = (-f.power + 15) / 30;
            int trim = f.power + 30 * stops;
            printf("M  1/%d", 1 << stops);
            if (trim) printf(" %+.1f EV", trim / 30.);
            puts("");
        }
        if (!fgets(line, sizeof line, stdin) || line[0]=='q') return 0;
        int old = f.fec;
        switch (line[0]) {
        case '+': case '-': handle(&f,ON_CAMERA_HOME,DIAL,line[0]=='+'?1:-1); break;
        case 's': handle(&f,ON_CAMERA_HOME,SLEEP,0); break;
        case 'm': handle(&f,ON_CAMERA_HOME,TOGGLE,0); break;
        case 'd': handle(&f,ON_CAMERA_HOME,DOUBLE_SET,0); break;
        case 'r': f = restore("sim.fec"); break;
        default: puts("Unknown command");
        }
        if (old != f.fec && !persist(&f)) { perror("sim.fec"); return 1; }
    }
}
