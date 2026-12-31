#include "by_core.h"
#include "input.h"
#include <time.h>
#include "by_world.c"
#include "by_chunk.c"
#include "by_models.c"
#include "by_game.c"
static double now_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
int main(int argc, char **argv) {
    double secs = argc > 1 ? atof(argv[1]) : 120;
    double t0 = now_s();
    build_models();
    printf("models %.2fs  modelx body %d glass %d inner %d wheel %d\n", now_s() - t0, VM[0].body.n, VM[0].glass.n, VM[0].inner.n, VM[0].wheel.n);
    for (int t = 0; t < NTT; t++) printf("tree %d lods %d %d %d %d\n", t, TT[t].m[0].n, TT[t].m[1].n, TT[t].m[2].n, TT[t].m[3].n);
    t0 = now_s();
    game_init();
    printf("init %.2fs at %.1f %.1f y %.1f\n", now_s() - t0, G.px, G.pz, G.py);
    for (int lod = 0; lod < 2; lod++) { chunk c; memset(&c, 0, sizeof c); c.cx = ifloor(G.px / CHUNK); c.cz = ifloor(G.pz / CHUNK); c.lod = lod;
        t0 = now_s(); build_chunk(&c); printf("chunk lod%d %.1f ms: wm %d rm %d wa %d cm %d trees %d signs %d\n", lod, (now_s() - t0) * 1000, c.wm.n, c.rm.n, c.wa.n, c.cm.n, c.ntr, c.nsign); }
    { double tt = now_s(); int n = 0, verts = 0; for (int j = -3; j <= 3; j++) for (int i = -3; i <= 3; i++) { chunk c; memset(&c, 0, sizeof c); c.cx = ifloor(G.px / CHUNK) + i; c.cz = ifloor(G.pz / CHUNK) + j; c.lod = 0; build_chunk(&c); n++; verts += c.wm.n + c.rm.n + c.cm.n; }
      printf("%d chunks lod0 in %.1f ms avg, %d verts avg\n", n, (now_s() - tt) * 1000 / n, verts / n); }
    G.autopilot = 1;
    mgs_input z; memset(&z, 0, sizeof z);
    int so = 0, rev = 0; float dist = 0, maxoff = 0;
    for (long i = 0; i < (long)(secs * 60); i++) {
        double ox = G.px, oz = G.pz;
        game_update(&z, 1.0f / 60);
        dist += (float)hypot(G.px - ox, G.pz - oz);
        if (G.so_ai >= 0) so++;
        if (G.rev_gear) rev++;
        if (G.pe && G.pd - G.pe->hw > maxoff) maxoff = G.pd - G.pe->hw;
        if (i % 1200 == 0 || (getenv("DBG") && G.t > atof(getenv("DBG")) && G.t < atof(getenv("DBG")) + 25 && i % 30 == 0)) { int nv = 0; for (int k = 0; k < MAXV; k++) nv += G.V[k].active; printf("t=%5.1f yaw %5.2f st %5.2f brush %.2f ps %.1f pdir %d sopp %.1f side %.0f ok %d | pos %8.1f %8.1f y %6.1f v %5.1f road %s lat %5.2f nveh %d so %d rev %d cap '%s' hint '%s'\n", G.t, G.yaw, G.steer, G.brush, G.ps, G.pdir, G.so_pp_s, G.so_pp_side, G.so_pp_ok, G.px, G.pz, G.py, G.speed, G.pe ? (G.pe->type ? "lane" : "B") : "-", G.plat, nv, G.so_ai, G.rev_gear, G.cap_t > 0 ? G.cap : "", G.hint_t > 0 ? G.hint : ""); }
    }
    printf("sim %.0fs: %.0f m driven (avg %.1f m/s), stand-off frames %d, reverse frames %d, max off-road %.2f\n", secs, dist, dist / secs, so, rev, maxoff);
    return 0;
}
