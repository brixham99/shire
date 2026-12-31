/* The Shire - Modern Game Studio's sixth game: a red Tesla Model X on an endless Sunday drive through the English
 * countryside. B-roads and single-track lanes with passing places, hedgerows and field patchwork, humpback bridges
 * over brooks, lakes, villages and farms, traffic and tractors to give way to, and an English sky that changes its
 * mind. There is nowhere to get to.
 * C on Raspberry Pi OS Lite: EGL + OpenGL ES 3.1 straight onto DRM/KMS through GBM, evdev input, procedural audio.
 * The world is generated as pure functions of position and streamed in 64 m chunks on worker threads; textures and
 * the font are baked offline by tools/genassets.py and tools/genfont.py; every mesh is crafted in code. */
#include "by_core.h"
#include "gl.h"
#include "input.h"
#include "audio.h"
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <zlib.h>
#include <libgen.h>
static double now_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

static mat4 m4_ortho(float l, float r, float b, float t, float n, float f) {
    mat4 m = {{0}};
    m.m[0] = 2 / (r - l); m.m[5] = 2 / (t - b); m.m[10] = -2 / (f - n);
    m.m[12] = -(r + l) / (r - l); m.m[13] = -(t + b) / (t - b); m.m[14] = -(f + n) / (f - n); m.m[15] = 1;
    return m;
}
static mat4 m4_inverse(mat4 a) {
    const float *m = a.m; float inv[16]; mat4 r;
    inv[0] = m[5]*m[10]*m[15]-m[5]*m[11]*m[14]-m[9]*m[6]*m[15]+m[9]*m[7]*m[14]+m[13]*m[6]*m[11]-m[13]*m[7]*m[10];
    inv[4] = -m[4]*m[10]*m[15]+m[4]*m[11]*m[14]+m[8]*m[6]*m[15]-m[8]*m[7]*m[14]-m[12]*m[6]*m[11]+m[12]*m[7]*m[10];
    inv[8] = m[4]*m[9]*m[15]-m[4]*m[11]*m[13]-m[8]*m[5]*m[15]+m[8]*m[7]*m[13]+m[12]*m[5]*m[11]-m[12]*m[7]*m[9];
    inv[12] = -m[4]*m[9]*m[14]+m[4]*m[10]*m[13]+m[8]*m[5]*m[14]-m[8]*m[6]*m[13]-m[12]*m[5]*m[10]+m[12]*m[6]*m[9];
    inv[1] = -m[1]*m[10]*m[15]+m[1]*m[11]*m[14]+m[9]*m[2]*m[15]-m[9]*m[3]*m[14]-m[13]*m[2]*m[11]+m[13]*m[3]*m[10];
    inv[5] = m[0]*m[10]*m[15]-m[0]*m[11]*m[14]-m[8]*m[2]*m[15]+m[8]*m[3]*m[14]+m[12]*m[2]*m[11]-m[12]*m[3]*m[10];
    inv[9] = -m[0]*m[9]*m[15]+m[0]*m[11]*m[13]+m[8]*m[1]*m[15]-m[8]*m[3]*m[13]-m[12]*m[1]*m[11]+m[12]*m[3]*m[9];
    inv[13] = m[0]*m[9]*m[14]-m[0]*m[10]*m[13]-m[8]*m[1]*m[14]+m[8]*m[2]*m[13]+m[12]*m[1]*m[10]-m[12]*m[2]*m[9];
    inv[2] = m[1]*m[6]*m[15]-m[1]*m[7]*m[14]-m[5]*m[2]*m[15]+m[5]*m[3]*m[14]+m[13]*m[2]*m[7]-m[13]*m[3]*m[6];
    inv[6] = -m[0]*m[6]*m[15]+m[0]*m[7]*m[14]+m[4]*m[2]*m[15]-m[4]*m[3]*m[14]-m[12]*m[2]*m[7]+m[12]*m[3]*m[6];
    inv[10] = m[0]*m[5]*m[15]-m[0]*m[7]*m[13]-m[4]*m[1]*m[15]+m[4]*m[3]*m[13]+m[12]*m[1]*m[7]-m[12]*m[3]*m[5];
    inv[14] = -m[0]*m[5]*m[14]+m[0]*m[6]*m[13]+m[4]*m[1]*m[14]-m[4]*m[2]*m[13]-m[12]*m[1]*m[6]+m[12]*m[2]*m[5];
    inv[3] = -m[1]*m[6]*m[11]+m[1]*m[7]*m[10]+m[5]*m[2]*m[11]-m[5]*m[3]*m[10]-m[9]*m[2]*m[7]+m[9]*m[3]*m[6];
    inv[7] = m[0]*m[6]*m[11]-m[0]*m[7]*m[10]-m[4]*m[2]*m[11]+m[4]*m[3]*m[10]+m[8]*m[2]*m[7]-m[8]*m[3]*m[6];
    inv[11] = -m[0]*m[5]*m[11]+m[0]*m[7]*m[9]+m[4]*m[1]*m[11]-m[4]*m[3]*m[9]-m[8]*m[1]*m[7]+m[8]*m[3]*m[5];
    inv[15] = m[0]*m[5]*m[10]-m[0]*m[6]*m[9]-m[4]*m[1]*m[10]+m[4]*m[2]*m[9]+m[8]*m[1]*m[6]-m[8]*m[2]*m[5];
    float det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
    det = det != 0 ? 1.0f / det : 0;
    for (int i = 0; i < 16; i++) r.m[i] = inv[i] * det;
    return r;
}

#include "by_world.c"
#include "by_chunk.c"
#include "by_models.c"
#include "by_game.c"
#include "by_render.c"
#include "by_frame.c"
#include "by_sound.c"

/* ---------------------------------------------------------------- screenshot scenes */
typedef int (*epred)(const redge *e, float *s);
static int has_bridge(const redge *e, float *s) { if (e->nbr) { *s = e->br[0].s; return 1; } return 0; }
static int lane_pp(const redge *e, float *s) { if (e->type == 1 && e->npp >= 2 && e->len > 380 && e->pp[1].s - e->pp[0].s > 115) { *s = e->pp[0].s; return 1; } return 0; }
static int lane_grass(const redge *e, float *s) { if (e->type == 1 && e->grass_mid && e->len > 300) { *s = e->len * 0.5f; return 1; } return 0; }
static int broad(const redge *e, float *s) { if (e->type == 0 && e->len > 400 && !e->nbr) { *s = e->len * 0.45f; return 1; } return 0; }
static int village_end(const redge *e, float *s) {
    rnode a = node_at(e->i, e->j); if (a.village && e->type == 0) { *s = edge_trim0(e) + 40; return 1; } return 0; }
static redge *find_edge(epred p, int nth, float *s) {
    for (int r = 0; r < 12; r++) for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) {
        if (abs(i) != r && abs(j) != r) continue;
        for (int d = 0; d < 2; d++) {
            if (!road_exists(i, j, d)) continue;
            redge *e = get_edge(EK_ROAD, i, j, d);
            if (p(e, s)) { if (nth-- <= 0) return e; }
            put_edge(e);
        }
    }
    return 0;
}
static int find_lake_edge(float *s, redge **out) {
    for (int r = 0; r < 10; r++) for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) {
        if (abs(i) != r && abs(j) != r) continue;
        hood H; rnode n = node_at(i, j); hood_get(&H, n.x - 300, n.z - 300, n.x + 300, n.z + 300);
        for (int k = 0; k < H.nlake; k++) {
            rhit rr; if (road_near(&H, H.lake[k].x, H.lake[k].z, H.lake[k].r * H.lake[k].ex * 1.1f + 30, &rr)) {
                G.sc_lx = H.lake[k].x; G.sc_lz = H.lake[k].z; G.sc_look = 1;
                *out = rr.e; edge_ref(rr.e); *s = rr.s; fprintf(stderr, "shire: scene lake at %.0f,%.0f r %.0f ex %.2f level %.1f\n", H.lake[k].x, H.lake[k].z, H.lake[k].r, H.lake[k].ex, H.lake[k].level); hood_put(&H); return 1; }
        }
        hood_put(&H);
    }
    return 0;
}
static void spawn_oncoming(redge *e, float s, int dir, int type, int stay) {
    veh *v = &G.V[0]; for (int k = 0; k < MAXV; k++) if (G.V[k].active) veh_free(&G.V[k]);
    memset(v, 0, sizeof *v);
    v->active = 1; v->e = e; edge_ref(e); v->dir = dir; v->s = s; v->lat = v->lat_t = dir * lane_of(e);
    v->type = type; v->paint = type == VT_TRACTOR ? rgb(40, 110, 50) : VM[type].paint; v->speed = 3; veh_pose(v);
    (void)stay;
}
static void apply_scene(int sc) {
    G.scene = sc; G.title = 0; G.hud = 1; G.cap_t = 0; G.hint_t = 0;
    redge *e = 0; float s = 0; int dir = 1;
    switch (sc) {
    case 1: e = find_edge(broad, 0, &s); G.tod = 15.5f; set_weather(WX_FAIR, 1); G.cam_mode = CAM_CHASE; break;
    case 2: e = find_edge(has_bridge, 0, &s); s -= 18; G.tod = 19.6f; set_weather(WX_FAIR, 1); G.cam_mode = CAM_CHASE; G.sc_yaw = 1.75f; G.sc_dist = 16; G.sc_h = 2.4f; break;
    case 3: e = find_edge(lane_pp, 0, &s); s += 30; G.tod = 11.0f; set_weather(WX_CLOUDY, 1); G.cam_mode = CAM_CHASE; G.sc_yaw = 0.0f; G.sc_dist = 9; G.sc_h = 3.2f; break;
    case 4: e = find_edge(village_end, 0, &s); G.tod = 21.35f; set_weather(WX_FAIR, 1); G.cam_mode = CAM_CHASE; G.sc_yaw = 2.6f; G.sc_dist = 10; G.sc_h = 1.8f; break;
    case 5: e = find_edge(broad, 1, &s); G.tod = 23.4f; set_weather(WX_CLEAR, 1); G.cam_mode = CAM_CHASE; break;
    case 6: e = find_edge(broad, 2, &s); G.tod = 14.0f; set_weather(WX_RAIN, 1); G.cam_mode = CAM_COCKPIT; break;
    case 7: { if (!find_lake_edge(&s, &e)) e = find_edge(broad, 3, &s); G.tod = 5.9f; set_weather(WX_MIST, 1); G.fog *= 0.32f; G.cam_mode = CAM_CHASE; G.sc_yaw = 0.3f; G.sc_dist = 13.5f; G.sc_h = 4.2f; break; }
    case 8: e = find_edge(lane_grass, 0, &s); G.tod = 18.2f; set_weather(WX_DRIZZLE, 1); G.cam_mode = CAM_BONNET; break;
    case 9: e = find_edge(lane_grass, 1, &s); G.tod = 12.5f; set_weather(WX_CLEAR, 1); G.cam_mode = CAM_LOW; break;
    }
    if (getenv("SH_CAM_YAW"))  G.sc_yaw  = (float)atof(getenv("SH_CAM_YAW"));
    if (getenv("SH_CAM_DIST")) G.sc_dist = (float)atof(getenv("SH_CAM_DIST"));
    if (getenv("SH_CAM_H"))    G.sc_h    = (float)atof(getenv("SH_CAM_H"));
    G.wx_set = 1;
    if (!e) { fprintf(stderr, "shire: scene %d: no suitable road found\n", sc); return; }
    place_player(e, s, dir);
    if (getenv("SH_VDBG")) fprintf(stderr, "shire: scene start at %.0f,%.0f\n", G.px, G.pz);
    put_edge(e);
    G.speed = sc == 3 ? 0 : 7; G.autopilot = 1;
    if (sc == 3) { spawn_oncoming(G.pe, G.ps + 42, -1, VT_TRACTOR, 1); G.ntarget = 1; }
    else G.ntarget = sc == 5 || sc == 7 ? 4 : 8;
    if (sc == 6 || sc == 8) G.wiper_ph = 0.3f;
}

static uint8_t *read_frame(void) {
    static uint8_t *rgba, *rgb;
    if (!rgba) { rgba = malloc((size_t)R.iw * R.ih * 4); rgb = malloc((size_t)R.iw * R.ih * 3); }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, R.fboLdr);
    glReadPixels(0, 0, R.iw, R.ih, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    for (int y = 0; y < R.ih; y++) {
        const uint8_t *s = rgba + (size_t)(R.ih - 1 - y) * R.iw * 4; uint8_t *d = rgb + (size_t)y * R.iw * 3;
        for (int x = 0; x < R.iw; x++) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d += 3; s += 4; }
    }
    return rgb;
}
static int save_ppm(const char *path) {
    uint8_t *rgb = read_frame(); FILE *f = fopen(path, "wb"); if (!f) { perror(path); return -1; }
    fprintf(f, "P6\n%d %d\n255\n", R.iw, R.ih); fwrite(rgb, 3, (size_t)R.iw * R.ih, f); fclose(f); return 0;
}
static void present(mgs_gl *g) {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, R.fboLdr);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, mgs_gl_target(g));
    glViewport(0, 0, g->w, g->h);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);   /* always: no tile loads of the old front buffer */
    float s = fminf((float)g->w / R.iw, (float)g->h / R.ih); int dw = (int)(R.iw * s), dh = (int)(R.ih * s), ox = (g->w - dw) / 2, oy = (g->h - dh) / 2;
    glBlitFramebuffer(0, 0, R.iw, R.ih, ox, oy + dh, ox + dw, oy, GL_COLOR_BUFFER_BIT, (dw == R.iw) ? GL_NEAREST : GL_LINEAR);
    mgs_gl_swap(g);
}
static void preload(void) {   /* stream in everything the rings want before the first frame */
    double t0 = now_s();
    for (;;) {
        chunks_update(G.px, G.pz, 64);
        if (!chunks_pending()) break;
        if (now_s() - t0 > 120) { fprintf(stderr, "shire: preload timed out\n"); break; }
        struct timespec ts = { 0, 2000000 }; nanosleep(&ts, 0);
    }
    far_build(G.px, G.pz);
}

static volatile sig_atomic_t g_quit;
static void on_quit(int s) { (void)s; g_quit = 1; }
static void on_crash(int s) { mgs_gl_emergency(); signal(s, SIG_DFL); raise(s); }

int main(int argc, char **argv) {
    int headless = 0, bench = 0, shot_frame = 90, burst = 1; double seconds = 0; const char *shot = 0;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : 0;
        if (!strcmp(a, "--headless")) headless = 1;
        else if (!strcmp(a, "--seconds") && v) { seconds = atof(v); i++; }
        else if (!strcmp(a, "--shot") && v) { shot = v; i++; }
        else if (!strcmp(a, "--shot-frame") && v) { shot_frame = atoi(v); i++; }
        else if (!strcmp(a, "--burst") && v) { burst = atoi(v); i++; }
        else if (!strcmp(a, "--bench")) bench = 1;
        else if (!strcmp(a, "--assets") && v) { snprintf(g_asset_dir, sizeof g_asset_dir, "%s", v); i++; }
        else if (!strcmp(a, "--help") || !strcmp(a, "-h")) {
            printf("usage: %s [--headless] [--seconds S] [--shot out.ppm|DIR] [--shot-frame N] [--burst K] [--bench] [--assets DIR]\n"
                   "env: MGS_RES=WxH (default 1280x720), SH_SCENE=1..9, SH_SIM=seconds, SH_NOHUD=1, SH_FPS=30, SH_TOD=hour, SH_WX=0..6, SH_AUTO=1, MGS_VOLUME, MGS_MUTE\n", argv[0]);
            return 0;
        }
    }
    if (!strcmp(g_asset_dir, "assets")) {
        char exe[512]; ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
        if (n > 0) { exe[n] = 0; char *d = dirname(exe); snprintf(g_asset_dir, sizeof g_asset_dir, "%s/../assets", d); }
    }
    {   /* test hook: KEY=VALUE lines in /tmp/shire.env become environment variables (play.sh passes none) */
        FILE *ef = fopen("/tmp/shire.env", "r"); char line[256];
        if (ef) { while (fgets(line, sizeof line, ef)) { char *eq = strchr(line, '='); if (!eq || line[0] == '#') continue; *eq = 0; char *v = eq + 1; v[strcspn(v, "\r\n")] = 0; setenv(line, v, 1); } fclose(ef); }
    }
    signal(SIGINT, on_quit); signal(SIGTERM, on_quit); signal(SIGHUP, on_quit);
    signal(SIGSEGV, on_crash); signal(SIGABRT, on_crash); signal(SIGFPE, on_crash);
    setvbuf(stdout, 0, _IOLBF, 0);
    double t0 = now_s();
    build_models();
    game_init();
    if (getenv("SH_SIM")) {   /* fast headless simulation of the Sunday-drive autopilot, for testing the game loop */
        double secs = atof(getenv("SH_SIM")); mgs_input z; memset(&z, 0, sizeof z); G.autopilot = 1; G.title = 0;
        float dist = 0; int so = 0;
        for (long i = 0; i < (long)(secs * 60); i++) {
            double ox = G.px, oz = G.pz; game_update(&z, 1.0f / 60); dist += (float)hypot(G.px - ox, G.pz - oz); so += G.so_ai >= 0;
            if (i % 1800 == 0) printf("t=%5.0f pos %8.1f %8.1f v %5.1f %s %s\n", G.t, G.px, G.pz, G.speed, G.cap_t > 0 ? G.cap : "", G.hint_t > 0 ? G.hint : "");
        }
        printf("sim: %.0f s, %.0f m driven, %.1f s in stand-offs\n", secs, dist, so / 60.0f);
        return 0;
    }
    if (!getenv("MGS_FILTER")) setenv("MGS_FILTER", "default", 0);
    mgs_gl_set_default_res(1280, 720);
    int ew = 1280, eh = 720; mgs_gl_env_res(&ew, &eh);
    mgs_gl g;
    if (mgs_gl_open(&g, headless, eh)) return 1;
    int iw = ew, ih = eh;
    g_nohud = getenv("SH_NOHUD") && atoi(getenv("SH_NOHUD"));
    if (!shot && getenv("SH_SHOT")) shot = getenv("SH_SHOT");   /* screenshots from the real display (play.sh passes no arguments) */
    g_skip = (int)mgs_env_int("SH_SKIP", 0);
    if (getenv("SH_SHN")) SHADOW_N = atoi(getenv("SH_SHN"));
    gpu_init(iw, ih);
    if (load_textures()) return 1;
    long ncpu = sysconf(_SC_NPROCESSORS_ONLN);
    chunks_start(ncpu >= 4 ? 3 : 2);
    if (getenv("SH_SECONDS")) seconds = atof(getenv("SH_SECONDS"));
    if (getenv("SH_SCENE")) apply_scene(atoi(getenv("SH_SCENE")));
    if (getenv("SH_TOD")) G.tod = (float)atof(getenv("SH_TOD"));
    if (getenv("SH_WX")) { set_weather(atoi(getenv("SH_WX")), 1); G.wx_set = 1; }
    if (getenv("SH_AUTO")) G.autopilot = atoi(getenv("SH_AUTO"));
    if (getenv("SH_CAM")) G.cam_mode = atoi(getenv("SH_CAM"));
    if (getenv("SH_LOOKX")) { G.sc_lx = atof(getenv("SH_LOOKX")); G.sc_lz = atof(getenv("SH_LOOKZ")); G.sc_look = 1; }
    if (getenv("SH_SCY")) { G.sc_yaw = (float)atof(getenv("SH_SCY")); G.sc_dist = (float)atof(getenv("SH_SCD")); G.sc_h = (float)atof(getenv("SH_SCH")); }
    if (getenv("SH_TLOD")) g_tlod = atoi(getenv("SH_TLOD")); if (getenv("SH_TMAX")) g_tmax = atof(getenv("SH_TMAX"));
    preload();
    printf("shire: The Shire %dx%d -> %dx%d, ready in %.2f s. RT drive, LT brake/reverse, A Sunday drive, Y camera, RB weather, LB natural weather, D-pad time, X horn, B flash, Start mute, Back quits\n",
           iw, ih, headless ? iw : g.w, headless ? ih : g.h, now_s() - t0);

    mgs_input in; memset(&in, 0, sizeof in);
    if (!headless) mgs_input_init(&in);
    snd_start(!headless && !G.scene);
    printf("shire: procedural sound %s (Start toggles mute; MGS_VOLUME=0..4, MGS_MUTE=1)\n", SND_ON ? "on" : "off");
    const double DT = 1.0 / 60.0;
    { long sk = mgs_env_int("MGS_SKIP", G.scene ? 150 : 0); mgs_input z; memset(&z, 0, sizeof z);
      for (long i = 0; i < sk; i++) { game_update(&z, (float)DT); if (i % 30 == 0) chunks_update(G.px, G.pz, 64); }
      if (sk) preload();
      if (getenv("SH_VDBG")) { printf("player e %p s %.1f dir %d lat %.2f v %.1f so %d rev %d\n", (void*)G.pe, G.ps, G.pdir, G.plat, G.speed, G.so_ai, G.so_player_rev); for (int k = 0; k < MAXV; k++) if (G.V[k].active) printf("veh %d type %d e %p s %.1f dir %d lat %.2f v %.1f state %d\n", k, G.V[k].type, (void*)G.V[k].e, G.V[k].s, G.V[k].dir, G.V[k].lat, G.V[k].speed, G.V[k].state); } }
    int fps_cap = (int)mgs_env_int("SH_FPS", 30); double pace = 0;
    double start = now_s(), prev = start, acc = 0, stat_t = start, rsum = 0, rmax = 0, upd_ms = 0;
    long frame = 0, sframes = 0, glerr = 0, tri_sum = 0;
    int idle_pad = 1; double last_input = start;
    while (!g_quit && !in.quit) {
        if (!headless && fps_cap > 0 && fps_cap < 60) {
            double want = pace + 1.0 / fps_cap - 0.006, tn;
            while ((tn = now_s()) < want) { double d = want - tn; struct timespec ts = { 0, (long)(d * 1e9 * 0.9) }; nanosleep(&ts, 0); }
            pace = (tn - pace > 0.1) ? tn : pace + 1.0 / fps_cap; if (pace > tn + 0.01) pace = tn;
        }
        double now = now_s();
        if (!headless && frame > 30) {   /* dynamic resolution: drop the scene scale on missed frames, creep back when steady */
            static double hold_until, calm_since; static float ceiling = 1.0f; static unsigned miss_bits;
            double fd = now - prev;
            int miss = fd > 1.0 / fps_cap + 0.008;
            miss_bits = (miss_bits << 1) | (unsigned)miss;
            int recent = __builtin_popcount(miss_bits & 0x3fffffffu);
            if (recent >= 2 && g_rscale > 0.66f) { ceiling = g_rscale; g_rscale = fmaxf(g_rscale - 0.1f, 0.66f); miss_bits = 0; hold_until = now + 10; calm_since = now; }
            if (miss) calm_since = now;
            if (now - calm_since > 2.0 && g_rscale < 1.0f) {
                float lim = now < hold_until ? ceiling - 0.05f : 1.0f;
                if (g_rscale < lim) { g_rscale = fminf(g_rscale + 0.04f, lim); calm_since = now; }
            }
        }
        if (getenv("SH_RS")) g_rscale = (float)atof(getenv("SH_RS"));
        if (headless) acc += DT; else { double d = now - prev; acc += d > 0.25 ? 0.25 : d; }
        prev = now;
        if (!headless) mgs_input_poll(&in, now);
        if (in.pressed & MGS_START) { mgs_audio_toggle_mute(); G.mute_t = 2; }
        if (in.pressed & (MGS_BACK | MGS_GUIDE)) break;
        /* no pad, or nobody touching it for a while: the car takes itself for a Sunday drive */
        int touched = in.pressed || fabsf(in.lx) > 0.2f || in.rt > 0.1f || in.lt > 0.1f;
        if (touched) last_input = now;
        if (!headless && !G.scene) {
            if (!in.pad_connected && !G.autopilot) G.autopilot = 1;
            if (in.pad_connected && idle_pad && touched && G.autopilot && G.t > 1 && !(in.pressed & MGS_A)) { G.autopilot = 0; idle_pad = 0; }
        }
        double u0 = now_s();
        while (acc >= DT) { game_update(&in, (float)DT); in.pressed = 0; acc -= DT; }
        if (G.ev_horn || 1) snd_frame((float)(now - prev + DT));
        upd_ms += (now_s() - u0) * 1000;
        chunks_update(G.px, G.pz, headless ? 64 : 3);
        far_build(G.px, G.pz);
        double r0 = now_s();
        render_frame((float)R.iw / R.ih);
        if (bench) glFinish();
        double rms = (now_s() - r0) * 1000; rsum += rms; if (rms > rmax) rmax = rms; tri_sum += R.tris;
        if (shot) {
            size_t len = strlen(shot); int ppm = len > 4 && !strcmp(shot + len - 4, ".ppm");
            if (ppm ? frame == shot_frame : (frame >= shot_frame && frame < shot_frame + burst)) {
                char path[512];
                if (ppm) snprintf(path, sizeof path, "%s", shot); else snprintf(path, sizeof path, "%s/frame_%05ld.ppm", shot, frame);
                if (save_ppm(path) == 0) printf("screenshot: %s (frame %ld, %dx%d)\n", path, frame, iw, ih);
                if (ppm && seconds <= 0) g_quit = 1;
            }
        }
        if (!headless) present(&g);
        mgs_gl_tick();
        for (GLenum e; (e = glGetError()) != GL_NO_ERROR;) { if (glerr < 5) fprintf(stderr, "shire: GL error 0x%x\n", e); glerr++; }
        frame++; sframes++;
        double t = now_s();
        if (t - stat_t >= 2.0) {
            int nv = 0; for (int k = 0; k < MAXV; k++) nv += G.V[k].active;
            printf("shire: %.1f fps, update %.2f ms, cpu+submit %.2f ms avg / %.2f max, %ld tris, %d draws, %d chunks, %d uploads, %02d:%02d %s, %.0f mph, %d vehicles, pad %s\n",
                   sframes / (t - stat_t), upd_ms / sframes, rsum / sframes, rmax, tri_sum / sframes, R.draws, ndraw, R.uploads, (int)G.tod, (int)(fmodf(G.tod, 1) * 60), WX_NAME[G.wx], fabsf(G.speed) * 2.237f, nv, in.pad_connected ? in.pad_name : "none (Sunday drive)");
            if (!headless) { printf("  (vsync wait %.2f ms, scene scale %.2f)\n", g.wait_ms / sframes, g_rscale); g.wait_ms = 0; }
            stat_t = t; upd_ms = 0; sframes = 0; rsum = rmax = 0; tri_sum = 0;
        }
        double elapsed = headless ? frame * DT : t - start;
        if (seconds > 0 && elapsed >= seconds) break;
    }
    double wall = now_s() - start;
    printf("shire: %ld frames in %.1f s (%.1f fps), %ld GL errors\n", frame, wall, frame / wall, glerr);
    chunks_stop();
    if (SND_ON) mgs_audio_close();
    if (!headless) mgs_input_close(&in);
    mgs_gl_flipstats(); mgs_gl_close(&g);
    return 0;
}
