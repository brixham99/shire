/* by_game.c - the drive: time of day and English weather, the red Model X (gentle bicycle-model handling held to the
 * tarmac by the hedges), cameras, the lane traffic and its single-track etiquette, and the Sunday-drive autopilot. */

enum { CAM_CHASE, CAM_LOW, CAM_COCKPIT, CAM_BONNET, CAM_ROADSIDE, NCAM };
static const char *CAM_NAME[NCAM] = { "chase camera", "low chase camera", "driver's seat", "bonnet camera", "roadside camera" };
enum { WX_CLEAR, WX_FAIR, WX_CLOUDY, WX_OVERCAST, WX_DRIZZLE, WX_RAIN, WX_MIST, NWX };
static const char *WX_NAME[NWX] = { "clear skies", "fair weather", "cloudy", "overcast", "drizzle", "rain", "mist" };
static const float WX_P[NWX][4] = {   /* cloud cover, rain, fog, wind */
    { 0.1f, 0, 0.0f, 0.2f }, { 0.4f, 0, 0.04f, 0.35f }, { 0.7f, 0, 0.1f, 0.5f }, { 0.96f, 0, 0.22f, 0.45f },
    { 0.9f, 0.35f, 0.35f, 0.4f }, { 1.0f, 1.0f, 0.42f, 0.75f }, { 0.6f, 0, 1.0f, 0.05f } };

enum { AI_DRIVE, AI_TURN, AI_PULLIN, AI_WAIT, AI_REVERSE };
#define MAXV 14
typedef struct {
    int active, type; vec3 paint;
    redge *e; int dir; float s, lat, lat_t, speed, target;
    redge *ne; int ndir; float ns;
    double bx[3], bz[3]; float by0, by2, tt, tlen;
    int state; float wait_t, flash_t, honk_t, pp_s, pp_side, rev_to; int yielding, passing_tucked, honked, passed;
    double x, z; float y, yaw, pitch, spin, steer; int brake, rev;
} veh;

static struct {
    float t, tod, tod_rate;
    int wx, wx_set; float wx_t, cloud, rain, fog, wind, wet;
    /* player */
    double px, pz; float py, yaw, speed, steer, pitch, roll, spin, vy, pyv;
    int rev_gear; float rev_hold, fwd_hold; int brake_lamp; float brush;
    redge *pe; float ps, plat; int pdir; float pd;
    int autopilot; redge *ap_e; int ap_dir; redge *ap_ne; int ap_ndir; float ap_ns;
    /* stand-off with one AI on single track */
    int so_ai; int so_player_rev; float so_t; int so_decided; float so_pp_s, so_pp_side; int so_pp_ok; float so_ref_dist; int so_thank;
    /* camera */
    int cam_mode; vec3 cam, look; float corb_y, corb_p, cam_rev, fov; int cam_init;
    double rs_x, rs_z; float rs_y; int rs_ok;
    double trx[48], trz[48]; float try_[48]; int ntr; float tr_acc;
    float cyaw_s; float sc_yaw, sc_dist, sc_h; double sc_lx, sc_lz; int sc_look;
    /* traffic */
    veh V[MAXV]; float spawn_t; int ntarget;
    /* ui */
    char cap[128], cap2[128]; float cap_t; float title; char hint[160]; float hint_t; int hud;
    float wiper_ph, wiper_on; int last_node; float mute_t;
    hood H; double hx, hz; int hood_ok;
    int scene; float flash, thr_in; int ev_horn; float hl_flash;
} G;

static void edge_ref(redge *e) { pthread_mutex_lock(&emu); e->ref++; pthread_mutex_unlock(&emu); }
static void refresh_hood(int force) {
    double dx = G.px - G.hx, dz = G.pz - G.hz;
    if (!force && G.hood_ok && dx * dx + dz * dz < 120 * 120) return;
    hood nh; hood_get(&nh, G.px - 450, G.pz - 450, G.px + 450, G.pz + 450);
    if (G.hood_ok) hood_put(&G.H);
    G.H = nh; G.hx = G.px; G.hz = G.pz; G.hood_ok = 1;
}

static vec3 sun_dir_at(float tod) {
    float lat = 51.5f * PI / 180, dec = 17.0f * PI / 180, Hh = (tod - 13.0f) / 24.0f * TAU;
    float el = asinf(sinf(lat) * sinf(dec) + cosf(lat) * cosf(dec) * cosf(Hh));
    float az = atan2f(sinf(Hh), cosf(Hh) * sinf(lat) - tanf(dec) * cosf(lat));
    return v3_norm(v3(-sinf(az) * cosf(el), sinf(el), -cosf(az) * cosf(el)));
}

/* ---------------------------------------------------------------- road helpers */
static void edge_point(const redge *e, float s, float lat, double *x, double *z, float *y, float *tx, float *tz) {
    float px, pz, h, ux, uz; edge_at(e, s, &px, &pz, &h, &ux, &uz);
    *x = e->ox + px + uz * lat; *z = e->oz + pz - ux * lat; if (y) *y = h; if (tx) { *tx = ux; *tz = uz; }
}
static void edge_end_node(const redge *e, int dir, int *ni, int *nj) {
    if (dir > 0) { *ni = e->dir == 0 ? e->i + 1 : e->i; *nj = e->dir == 0 ? e->j : e->j + 1; } else { *ni = e->i; *nj = e->j; }
}
static float s_end(const redge *e, int dir) { return dir > 0 ? e->len - edge_trim1(e) : edge_trim0(e); }
static float s_start(const redge *e, int dir) { return dir > 0 ? edge_trim0(e) : e->len - edge_trim1(e); }
static redge *pick_next(const redge *e, int dir, int *ndir, float *ns, uint32_t salt) {
    int ni, nj; edge_end_node(e, dir, &ni, &nj);
    int ei[4], ej[4], ed[4], ae[4]; int n = node_roads(ni, nj, ei, ej, ed, ae);
    int cand[4], nc = 0;
    for (int k = 0; k < n; k++) if (!(ei[k] == e->i && ej[k] == e->j && ed[k] == e->dir)) cand[nc++] = k;
    if (!nc) { *ndir = -dir; redge *q = get_edge(EK_ROAD, e->i, e->j, e->dir); *ns = s_start(q, *ndir); return q; }
    int k = cand[(ihash(ni, nj, salt) ^ rnd()) % nc];
    redge *q = get_edge(EK_ROAD, ei[k], ej[k], ed[k]);
    *ndir = ae[k] ? -1 : 1; *ns = s_start(q, *ndir);
    return q;
}
static float lane_of(const redge *e) { return e->type == 0 ? e->hw * 0.47f : 0.0f; }
static float wrapf(float a) { while (a > PI) a -= TAU; while (a < -PI) a += TAU; return a; }
/* heading change over the next d metres from s in dir (curvature probe) */
static float bend_ahead(const redge *e, float s, int dir, float d) {
    float t0x, t0z, t1x, t1z; float s1 = clampf(s + dir * d, 0, e->len);
    edge_at(e, s, 0, 0, 0, &t0x, &t0z); edge_at(e, s1, 0, 0, 0, &t1x, &t1z);
    return fabsf(wrapf(atan2f(t1x, t1z) - atan2f(t0x, t0z)));
}

/* ---------------------------------------------------------------- time and weather */
static void set_weather(int w, int snap) {
    G.wx = w; G.wx_t = 120 + frand() * 200;
    if (snap) { G.cloud = WX_P[w][0]; G.rain = WX_P[w][1]; G.fog = WX_P[w][2]; G.wind = WX_P[w][3]; G.wet = G.rain > 0 ? 0.6f + G.rain * 0.4f : 0; }
}
static void weather_update(float dt) {
    if (!G.wx_set) {
        G.wx_t -= dt;
        if (G.wx_t <= 0) {
            static const int NEXT[NWX][3] = { { WX_FAIR, WX_FAIR, WX_CLOUDY }, { WX_CLEAR, WX_CLOUDY, WX_CLEAR }, { WX_FAIR, WX_OVERCAST, WX_DRIZZLE },
                { WX_CLOUDY, WX_DRIZZLE, WX_RAIN }, { WX_OVERCAST, WX_RAIN, WX_CLOUDY }, { WX_DRIZZLE, WX_OVERCAST, WX_CLOUDY }, { WX_FAIR, WX_CLOUDY, WX_CLEAR } };
            int w = NEXT[G.wx][rnd() % 3];
            if ((G.tod > 4.5f && G.tod < 7.5f) && (rnd() % 3) == 0) w = WX_MIST;   /* dawn mist in the valleys */
            set_weather(w, 0);
        }
    }
    float k = dt / 45.0f;
    G.cloud += (WX_P[G.wx][0] - G.cloud) * k; G.rain += (WX_P[G.wx][1] - G.rain) * k * 1.3f;
    G.fog += (WX_P[G.wx][2] - G.fog) * k; G.wind += (WX_P[G.wx][3] - G.wind) * k;
    vec3 sd = sun_dir_at(G.tod);
    if (G.rain > 0.05f) G.wet = fminf(1, G.wet + dt * 0.03f * G.rain);
    else G.wet = fmaxf(0, G.wet - dt * (0.002f + 0.006f * fmaxf(sd.y, 0) * (1 - G.cloud)));
    /* nights pass three times faster; dawn and dusk linger a little */
    if (!G.scene) {
        float rate = G.tod_rate * (sd.y < -0.12f ? 3.0f : 1.0f);
        G.tod += dt * rate; if (G.tod >= 24) G.tod -= 24;
    }
}

/* ---------------------------------------------------------------- the player's car */
static float road_h_at(double x, double z, float fb) {
    rhit r; if (!road_near(&G.H, x, z, 40, &r)) return fb;
    float c = r.d < r.hw ? 0.04f * (1 - (r.d / r.hw) * (r.d / r.hw)) : 0;
    return r.h + c;
}
static void player_road(void) {
    rhit r;
    if (road_near(&G.H, G.px, G.pz, 40, &r)) {
        G.pe = r.e; G.ps = r.s; G.plat = r.lat; G.pd = r.d;
        float tx, tz; edge_at(r.e, r.s, 0, 0, 0, &tx, &tz);
        G.pdir = (sinf(G.yaw) * tx + cosf(G.yaw) * tz) >= 0 ? 1 : -1;
    } else G.pe = 0;
}
static void place_player(redge *e, float s, int dir) {
    double x, z; float y, tx, tz;
    edge_point(e, s, dir * lane_of(e), &x, &z, &y, &tx, &tz);
    G.px = x; G.pz = z; G.py = y + 0.02f; G.yaw = atan2f(tx * dir, tz * dir); G.speed = 0; G.pyv = 0;
    refresh_hood(1); player_road();
    if (G.ap_e) put_edge(G.ap_e); if (G.ap_ne) put_edge(G.ap_ne);
    G.ap_e = e; edge_ref(e); G.ap_dir = dir; G.ap_ne = 0;
    G.cam_init = 0; G.ntr = 0;
}
static int in_junction(double x, double z, float pad) {
    for (int k = 0; k < G.H.nnode; k++) {
        double dx = x - G.H.node[k].x, dz = z - G.H.node[k].z;
        float r = junction_r(ifloor(G.H.node[k].x / MACRO), ifloor(G.H.node[k].z / MACRO)) + pad;
        if (dx * dx + dz * dz < r * r) return 1;
    }
    return 0;
}

/* refuge behind something travelling dir at s on e: nearest passing place behind (returns its distance), or the junction */
static float refuge_behind(const redge *e, float s, int dir, float *pp_s, float *pp_side, int *is_pp) {
    float best = 1e9f; *is_pp = 0;
    for (int k = 0; k < e->npp; k++) { float d = (s - e->pp[k].s) * dir; if (d > 3 && d < best) { best = d; *pp_s = e->pp[k].s; *pp_side = e->pp[k].side; *is_pp = 1; } }
    float dj = (s - s_start(e, dir)) * dir + 4;
    if (dj < best) { best = dj; *pp_s = s_start(e, dir) - dir * 4; *pp_side = 0; *is_pp = 0; }
    return best;
}

/* ---------------------------------------------------------------- autopilot: pure pursuit along the road graph */
static void ap_sync(void) {
    if (!G.ap_e) { if (!G.pe) return; G.ap_e = G.pe; edge_ref(G.pe); G.ap_dir = G.pdir; }
    if (!G.ap_ne) G.ap_ne = pick_next(G.ap_e, G.ap_dir, &G.ap_ndir, &G.ap_ns, 600);
    float s, lat; int sg;
    float d = edge_nearest(G.ap_e, G.px, G.pz, 60, &s, &lat, &sg);
    float past = (s - s_end(G.ap_e, G.ap_dir)) * G.ap_dir;
    if (past > 0 || d > G.ap_e->hw + 8) {
        float s2, l2; float d2 = edge_nearest(G.ap_ne, G.px, G.pz, 60, &s2, &l2, &sg);
        if (d2 < G.ap_ne->hw + 2.5f && (s2 - G.ap_ns) * G.ap_ndir > -1) {
            put_edge(G.ap_e); G.ap_e = G.ap_ne; G.ap_dir = G.ap_ndir; G.ap_ne = pick_next(G.ap_e, G.ap_dir, &G.ap_ndir, &G.ap_ns, 601);
        } else if (d > 40 && G.pe && G.pd < G.pe->hw + 1) {   /* lost: adopt the road under the car */
            put_edge(G.ap_e); put_edge(G.ap_ne); G.ap_e = G.pe; edge_ref(G.pe); G.ap_dir = G.pdir; G.ap_ne = pick_next(G.ap_e, G.ap_dir, &G.ap_ndir, &G.ap_ns, 602);
        }
    }
}
/* point L metres ahead (or behind with sign) along the planned route, at the driving lane */
static void ap_target(float L, float lat_override, int use_override, double *x, double *z) {
    float s, lat; int sg; edge_nearest(G.ap_e, G.px, G.pz, 80, &s, &lat, &sg);
    float se = s_end(G.ap_e, G.ap_dir), rem = (se - s) * G.ap_dir;
    if (L <= rem || L < 0) {
        float ts = clampf(s + G.ap_dir * L, 0, G.ap_e->len);
        float ln = use_override ? lat_override : G.ap_dir * lane_of(G.ap_e);
        edge_point(G.ap_e, ts, ln, x, z, 0, 0, 0);
    } else {
        float ts = clampf(G.ap_ns + G.ap_ndir * (L - rem), 0, G.ap_ne->len);
        edge_point(G.ap_ne, ts, G.ap_ndir * lane_of(G.ap_ne), x, z, 0, 0, 0);
    }
}
#define PX_WB 2.97f
static float steer_to(double tx, double tz, float v, float L) {
    float dx = (float)(tx - G.px), dz = (float)(tz - G.pz);
    float th = atan2f(dx, dz), base = v >= 0 ? G.yaw : G.yaw + PI;
    float d = wrapf(th - base);
    float st = atanf((v >= 0 ? 1 : -1) * 2 * d * PX_WB / fmaxf(L, 3));
    return clampf(st, -0.6f, 0.6f);
}

/* ---------------------------------------------------------------- traffic */
static int veh_ahead_gap(int self, const redge *e, int dir, float s, float *gap, float *their_speed) {
    float best = 1e9f; int who = -2; float sp = 0;
    for (int k = 0; k < MAXV; k++) {
        veh *w = &G.V[k]; if (!w->active || k == self || w->e != e || w->state == AI_TURN) continue;
        float d = (w->s - s) * dir;
        if (d > 0 && d < best && (w->dir == dir || w->state == AI_WAIT || w->state == AI_PULLIN)) {
            if (w->dir != dir && fabsf(w->lat) > e->hw + 0.4f) continue;   /* tucked into a bay: room to pass */
            best = d; who = k; sp = w->dir == dir ? w->speed : 0;
        }
    }
    if (G.pe == e) {
        float d = (G.ps - s) * dir;
        if (d > 0 && d < best) {
            float mylat = 0; if (self >= 0) mylat = G.V[self].lat;
            if (fabsf(G.plat - mylat) < 2.1f) { best = d; who = -1; sp = G.pdir == dir ? G.speed * (G.rev_gear ? -1 : 1) : 0; }
        }
    }
    *gap = best; *their_speed = sp; return who;
}
/* legal lateral centre-line bounds for a vehicle at s on e, staying inside tarmac + real passing bays and clear of hedges */
static void veh_lat_bounds(const redge *e, float s, float vhw, float *lo, float *hi) {
    float bs = 0, bay = edge_bay(e, s, &bs);
    float pos_p = e->hw + (bs > 0 ? bay : 0.0f);
    float neg_p = e->hw + (bs < 0 ? bay : 0.0f);
    *hi = fmaxf(0.0f, fminf(pos_p - 0.15f, pos_p + 0.35f - vhw));
    *lo = -fmaxf(0.0f, fminf(neg_p - 0.15f, neg_p + 0.35f - vhw));
}
static void veh_pose(veh *v) {
    if (v->state == AI_TURN) {
        float t = v->tt, a = (1 - t) * (1 - t), b = 2 * (1 - t) * t, c = t * t;
        v->x = a * v->bx[0] + b * v->bx[1] + c * v->bx[2]; v->z = a * v->bz[0] + b * v->bz[1] + c * v->bz[2];
        float dx = (float)(2 * (1 - t) * (v->bx[1] - v->bx[0]) + 2 * t * (v->bx[2] - v->bx[1])), dz = (float)(2 * (1 - t) * (v->bz[1] - v->bz[0]) + 2 * t * (v->bz[2] - v->bz[1]));
        v->yaw = atan2f(dx, dz);
        v->y = road_h_at(v->x, v->z, v->by0 + (v->by2 - v->by0) * t);
        return;
    }
    float tx, tz, y; edge_point(v->e, v->s, v->lat, &v->x, &v->z, &y, &tx, &tz);
    v->yaw = atan2f(tx * v->dir, tz * v->dir); v->y = y;
    float yf, yr; float ax, az, bx2, bz2; (void)ax; (void)az; (void)bx2; (void)bz2;
    edge_at(v->e, clampf(v->s + v->dir * 1.4f, 0, v->e->len), 0, 0, &yf, 0, 0); edge_at(v->e, clampf(v->s - v->dir * 1.4f, 0, v->e->len), 0, 0, &yr, 0, 0);
    v->pitch = atanf((yf - yr) / 2.8f);
}
static void veh_free(veh *v) { if (v->e) put_edge(v->e); if (v->ne) put_edge(v->ne); v->e = v->ne = 0; v->active = 0; }
static void veh_spawn(void) {
    int slot = -1; for (int k = 0; k < MAXV; k++) if (!G.V[k].active) { slot = k; break; }
    if (slot < 0 || !G.H.nroad) return;
    redge *e = G.H.road[rnd() % G.H.nroad];
    float s = s_start(e, 1) + frand() * (s_end(e, 1) - s_start(e, 1));
    int dir = (rnd() & 1) ? 1 : -1;
    double x, z; edge_point(e, s, dir * lane_of(e), &x, &z, 0, 0, 0);
    double dx = x - G.px, dz = z - G.pz; float d = (float)sqrt(dx * dx + dz * dz);
    if (d < 170 || d > 480) return;
    vec3 cf = v3_norm(v3_sub(G.look, G.cam));
    if (d < 330 && (dx * cf.x + dz * cf.z) / d > 0.3f) return;   /* never pop in where you are looking */
    for (int k = 0; k < MAXV; k++) if (G.V[k].active && G.V[k].e == e && fabsf(G.V[k].s - s) < 60) return;
    veh *v = &G.V[slot]; memset(v, 0, sizeof *v);
    v->active = 1; v->e = e; edge_ref(e); v->dir = dir; v->s = s; v->lat = v->lat_t = dir * lane_of(e);
    float r = frand();
    v->type = e->type == 1 ? (r < 0.25f ? VT_TRACTOR : r < 0.6f ? VT_HATCH : r < 0.8f ? VT_4X4 : VT_VAN) : (r < 0.1f ? VT_TRACTOR : r < 0.6f ? VT_HATCH : r < 0.75f ? VT_4X4 : VT_VAN);
    static const int PAL[][3] = { { 30, 50, 90 }, { 190, 190, 196 }, { 24, 24, 26 }, { 120, 20, 24 }, { 230, 230, 228 }, { 60, 80, 64 }, { 140, 110, 70 }, { 70, 100, 140 } };
    const int *pc = PAL[rnd() % 8];
    v->paint = v->type == VT_HATCH ? rgb(pc[0], pc[1], pc[2]) : VM[v->type].paint;
    if (v->type == VT_TRACTOR && (rnd() & 1)) v->paint = rgb(170, 30, 26);
    v->speed = 6; veh_pose(v);
}
static float veh_vmax(const veh *v) {
    float m = v->e->type == 0 ? 16.5f : 10.5f;
    if (v->type == VT_TRACTOR) m = 7.0f; else if (v->type == VT_VAN) m *= 0.95f;
    return m;
}
/* the single-track lane code: returns 1 if it set the vehicle's behaviour this frame */
static int single_track(veh *v, int vi, float dt) {
    if (v->e->type != 1 || v->state == AI_TURN) return 0;
    /* who is coming the other way? */
    float best = 80; int who = -2; float os = 0;
    for (int k = 0; k < MAXV; k++) { veh *w = &G.V[k]; if (!w->active || k == vi || w->e != v->e || w->dir == v->dir || w->state == AI_TURN) continue;
        float d = (w->s - v->s) * v->dir; if (d > 0 && d < best) { best = d; who = k; os = w->s; } }
    int player_on = G.pe == v->e && G.pd < v->e->hw + 3.5f && !in_junction(G.px, G.pz, 1);
    if (player_on) { float d = (G.ps - v->s) * v->dir; int facing = G.pdir != v->dir; if (d > 0 && d < best && (facing || fabsf(G.speed) < 0.5f)) { best = d; who = -1; os = G.ps; } }
    if (v->state == AI_WAIT || v->state == AI_PULLIN) {
        /* tucked in (or tucking in): wait until the other has gone by */
        v->wait_t += dt;
        int clear = who == -2 || best > 70;
        if (v->yielding == -1) clear = !(G.pe == v->e && (G.ps - v->s) * v->dir > -3) || v->wait_t > 40;
        if (clear && v->wait_t > 1.0f) { v->state = AI_DRIVE; v->lat_t = 0; v->yielding = -2; v->flash_t = 0.6f; }
        return 1;
    }
    if (v->state == AI_REVERSE) {
        if ((v->s - v->rev_to) * v->dir <= 0.5f) { v->state = v->pp_side != 0 ? AI_PULLIN : AI_WAIT; v->pp_s = v->rev_to; v->lat_t = 0; v->wait_t = 0; v->speed = 0; }
        return 1;
    }
    if (who == -2) { if (G.so_ai == vi) { G.so_ai = -1; G.so_player_rev = 0; } v->passing_tucked = 0; return 0; }
    /* a passing place between us? */
    float pps = 0, ppside = 0; int have = 0; float dme = 1e9f, dother = 0;
    for (int k = 0; k < v->e->npp; k++) {
        float a = (v->e->pp[k].s - v->s) * v->dir, b = (os - v->e->pp[k].s) * v->dir;
        if (a > -2 && b > 6 && a < dme) { dme = a; dother = b; pps = v->e->pp[k].s; ppside = v->e->pp[k].side; have = 1; }
    }
    if (who == -1) {
        /* the player: are they already tucked into a bay or well clear? */
        int tucked = 0;
        for (int k = 0; k < v->e->npp; k++) if (fabsf(G.ps - v->e->pp[k].s) < 11 && G.plat * v->e->pp[k].side > 1.35f) { tucked = 1; ppside = v->e->pp[k].side; }
        if (tucked) { v->lat_t = -ppside * 0.95f; v->passing_tucked = 1; if (G.so_ai == vi && !G.so_thank) { G.so_thank = 1; v->flash_t = 0.5f; v->honk_t = 0.25f; } G.so_player_rev = 0; return 0; }
        if (G.so_ai != vi) { G.so_ai = vi; G.so_decided = 0; G.so_t = 0; G.so_thank = 0; }
        if (fabsf(G.speed) < 0.3f) G.so_t += dt;
    }
    if (have && dme <= dother + 2) {   /* we are nearer the passing place: pull in and wait */
        v->state = AI_PULLIN; v->pp_s = pps; v->pp_side = ppside; v->lat_t = 0; v->wait_t = 0; v->yielding = who;
        if (who == -1) { G.so_player_rev = 0; G.so_decided = 1; }
        return 1;
    }
    if (have) {   /* they are nearer it: stop short and let them tuck in */
        v->target = fminf(v->target, fmaxf(0, (best - 16) * 0.4f));
        if (who == -1) { G.so_player_rev = 0; G.so_pp_s = pps; G.so_pp_side = ppside; G.so_pp_ok = 1; G.so_decided = 1;
            snprintf(G.hint, sizeof G.hint, "Single track: a %s is coming. Pull into the passing place on your %s", v->type == VT_TRACTOR ? "tractor" : v->type == VT_VAN ? "van" : "car", (ppside * G.pdir > 0) ? "left" : "right"); G.hint_t = 1.0f; }
        return 1;
    }
    /* no bay between us: somebody reverses */
    float my_s, my_side; int my_pp; float my_ref = refuge_behind(v->e, v->s, v->dir, &my_s, &my_side, &my_pp);
    if (who >= 0) {
        veh *w = &G.V[who]; float w_s, w_side; int w_pp; float w_ref = refuge_behind(w->e, w->s, w->dir, &w_s, &w_side, &w_pp);
        int me = my_pp && (my_ref < w_ref || !w_pp || (my_ref == w_ref && vi < who));
        if (me && best < 45) { v->state = AI_REVERSE; v->rev_to = my_s; v->pp_s = my_s; v->pp_side = my_pp ? my_side : 0; v->lat_t = 0; v->yielding = who; }
        else v->target = fminf(v->target, fmaxf(0, (best - 10) * 0.4f));
        return 1;
    }
    /* the player */
    if (!G.so_decided) {
        float p = v->type == VT_TRACTOR ? 0.2f : v->type == VT_VAN ? 0.45f : 0.55f;
        G.so_decided = 1;
        G.so_player_rev = !(my_pp && my_ref < 130 && frand() < p);
    }
    if (G.so_player_rev && G.so_t > 35 && my_pp) G.so_player_rev = 0;   /* a patient driver gives up and backs off */
    if (!G.so_player_rev) {
        if (best < 40 || v->state == AI_REVERSE) { v->state = AI_REVERSE; v->rev_to = my_s; v->pp_s = my_s; v->pp_side = my_pp ? my_side : 0; v->lat_t = 0; v->yielding = -1; v->flash_t = 0.4f; }
        else v->target = fminf(v->target, fmaxf(0, (best - 14) * 0.5f));
        snprintf(G.hint, sizeof G.hint, "The %s driver is backing up to let you through", v->type == VT_TRACTOR ? "tractor" : v->type == VT_VAN ? "van" : "other");
        G.hint_t = 1.0f;
    } else {
        v->target = fminf(v->target, fmaxf(0, (best - 11) * 0.5f));
        float ps, pside; int ppp; float pref = refuge_behind(G.pe, G.ps, G.pdir, &ps, &pside, &ppp);
        G.so_pp_s = ps; G.so_pp_side = pside; G.so_pp_ok = ppp; G.so_ref_dist = pref;
        if (ppp) snprintf(G.hint, sizeof G.hint, "Single track: the %s won't budge. Reverse to the passing place %.0f m behind (hold LT)", v->type == VT_TRACTOR ? "tractor" : v->type == VT_VAN ? "van" : "car", pref);
        else snprintf(G.hint, sizeof G.hint, "Single track: reverse back to the junction %.0f m behind (hold LT)", pref);
        G.hint_t = 1.0f;
        if (v->speed < 0.2f && fmodf(G.t, 6.0f) < dt) v->flash_t = 0.35f;
    }
    return 1;
}
static void traffic_update(float dt) {
    G.spawn_t -= dt;
    int n = 0; for (int k = 0; k < MAXV; k++) n += G.V[k].active;
    if (G.spawn_t <= 0 && n < G.ntarget) { G.spawn_t = 0.4f; for (int t = 0; t < 4; t++) veh_spawn(); }
    for (int k = 0; k < MAXV; k++) {
        veh *v = &G.V[k]; if (!v->active) continue;
        double dx = v->x - G.px, dz = v->z - G.pz;
        if (dx * dx + dz * dz > 640.0 * 640.0) { veh_free(v); continue; }
        v->flash_t -= dt; v->honk_t -= dt;
        if (v->state == AI_TURN) {
            v->target = fminf(veh_vmax(v), 6.5f);
            v->speed += clampf(v->target - v->speed, -4 * dt, 2 * dt);
            v->tt += v->speed * dt / v->tlen;
            if (v->tt >= 1) { put_edge(v->e); v->e = v->ne; v->ne = 0; v->dir = v->ndir; v->s = v->ns; v->state = AI_DRIVE; v->lat = v->lat_t = v->dir * lane_of(v->e); }
            veh_pose(v); v->spin += v->speed * dt / VM[v->type].wheel_r; continue;
        }
        v->target = veh_vmax(v);
        float bend = bend_ahead(v->e, v->s, v->dir, 30);
        v->target = fminf(v->target, 4.5f + 14.0f / (bend * 4 + 0.6f));
        float toend = (s_end(v->e, v->dir) - v->s) * v->dir;
        if (toend < 30) v->target = fminf(v->target, 6.0f + toend * 0.35f);
        for (int b = 0; b < v->e->nbr; b++) if (fabsf(v->e->br[b].s - v->s) < 25) v->target = fminf(v->target, 9);
        float gap, osp; int ah = veh_ahead_gap(k, v->e, v->dir, v->s, &gap, &osp);
        if (ah != -2) v->target = fminf(v->target, fmaxf(0, osp + (gap - (v->type == VT_TRACTOR ? 9 : 8)) * 0.45f));
        /* B-road: a player in our lane facing us makes us stop */
        int handled = single_track(v, k, dt);
        v->rev = 0;
        if (v->state == AI_REVERSE) {
            v->rev = 1; float d = (v->s - v->rev_to) * v->dir;
            float tgt = -fminf(3.2f, 0.6f + d * 0.4f);
            v->speed += clampf(tgt - v->speed, -3 * dt, 3 * dt);
        } else if (v->state == AI_PULLIN || v->state == AI_WAIT) {
            float d = (v->pp_s - v->s) * v->dir;
            float bs = 0, bay = edge_bay(v->e, v->s, &bs);
            if (v->pp_side != 0 && bay > 0.25f && (bs > 0) == (v->pp_side > 0)) {
                float tuck = fminf(v->e->hw + 1.1f, v->e->hw + bay - VM[v->type].wid * 0.5f - 0.10f);
                v->lat_t = v->pp_side * fmaxf(0.0f, tuck);
            } else {
                v->lat_t = 0.0f;
            }
            float tgt = v->state == AI_PULLIN && d > 0 ? fminf(5, d * 0.5f) : 0;
            if (fabsf(v->lat - v->lat_t) < 0.2f && d < 1.5f) v->state = AI_WAIT;
            v->speed += clampf(tgt - v->speed, -5 * dt, 2 * dt);
        } else {
            if (fabsf(v->lat) > v->e->hw - 0.4f) v->target = fminf(v->target, 3.5f);
            v->speed += clampf(v->target - v->speed, -6 * dt, 1.6f * dt);
            if (v->speed < 0) v->speed = 0;
        }
        (void)handled;
        v->brake = v->speed > 0.3f && v->target < v->speed - 1;
        v->s += v->dir * v->speed * dt;
        v->s = clampf(v->s, 0, v->e->len);
        float lr = (v->state == AI_PULLIN || v->state == AI_WAIT || v->passing_tucked) ? 1.6f : 2.8f;
        v->lat += clampf(v->lat_t - v->lat, -lr * dt, lr * dt);
        { float llo, lhi; veh_lat_bounds(v->e, v->s, VM[v->type].wid * 0.5f, &llo, &lhi); v->lat = clampf(v->lat, llo, lhi); }
        if (v->passing_tucked && !(G.pe == v->e && (G.ps - v->s) * v->dir > -6)) { v->passing_tucked = 0; v->lat_t = v->dir * lane_of(v->e); }
        if (v->state == AI_DRIVE && !v->passing_tucked) v->lat_t = v->dir * lane_of(v->e);
        v->steer = clampf((v->lat_t - v->lat) * v->dir * 0.3f, -0.4f, 0.4f);
        v->spin += v->speed * dt / VM[v->type].wheel_r;
        /* reached the junction: plan the turn */
        if (v->state == AI_DRIVE && (s_end(v->e, v->dir) - v->s) * v->dir <= 0) {
            v->ne = pick_next(v->e, v->dir, &v->ndir, &v->ns, 700 + k);
            int ni, nj; edge_end_node(v->e, v->dir, &ni, &nj); rnode nd = node_at(ni, nj);
            v->bx[0] = v->x; v->bz[0] = v->z; v->by0 = v->y;
            float ty; edge_point(v->ne, v->ns, v->ndir * lane_of(v->ne), &v->bx[2], &v->bz[2], &ty, 0, 0); v->by2 = ty;
            v->bx[1] = nd.x; v->bz[1] = nd.z;
            v->tlen = (float)(hypot(v->bx[1] - v->bx[0], v->bz[1] - v->bz[0]) + hypot(v->bx[2] - v->bx[1], v->bz[2] - v->bz[1])) * 0.9f + 0.1f;
            v->tt = 0; v->state = AI_TURN; v->lat_t = 0;
        }
        veh_pose(v);
    }
}


/* ---------------------------------------------------------------- player update */
static void autopilot_inputs(float *steer, float *thr, float *brk) {
    ap_sync();
    *thr = *brk = 0; *steer = 0;
    if (!G.ap_e) return;
    float v = G.speed;
    /* stand-off: back up to the refuge, then tuck into the bay */
    if (G.so_ai >= 0 && G.so_player_rev && G.pe) {
        float d = (G.ps - G.so_pp_s) * G.pdir;   /* metres still to go back */
        int tuck = G.so_pp_ok && d < 12;
        float blat = tuck ? G.so_pp_side * (G.pe->hw + 1.2f) : 0;
        double tx, tz;
        edge_point(G.pe, clampf(G.ps - G.pdir * 7, 0, G.pe->len), blat, &tx, &tz, 0, 0, 0);
        *steer = steer_to(tx, tz, -1, 7);
        int done = tuck ? (fabsf(G.plat - blat) < 0.6f || d < -7) : d < -2;
        float want = done ? 0 : -fminf(3.0f, 0.7f + fmaxf(d, 0) * 0.3f);
        if (done) { *thr = 0.25f; *steer = 0; return; }
        if (!G.rev_gear) { *brk = 1; return; }
        if (v > want) *brk = clampf((v - want) * 0.9f, 0, 1); else *thr = clampf((want - v) * 0.9f, 0, 0.25f);
        return;
    }
    float L = 7 + fabsf(v) * 0.8f;
    double tx, tz; ap_target(L, 0, 0, &tx, &tz);
    *steer = steer_to(tx, tz, fmaxf(v, 0.1f), L);
    float s, lat; int sg; edge_nearest(G.ap_e, G.px, G.pz, 80, &s, &lat, &sg);
    float want = G.ap_e->type == 0 ? 17.0f : 11.0f;
    float bend = bend_ahead(G.ap_e, s, G.ap_dir, 35);
    want = fminf(want, 5.0f + 15.0f / (bend * 4 + 0.6f));
    float toend = (s_end(G.ap_e, G.ap_dir) - s) * G.ap_dir;
    if (toend < 35 && toend > -10) want = fminf(want, 6.5f + fmaxf(toend, 0) * 0.3f);
    for (int b = 0; b < G.ap_e->nbr; b++) if (fabsf(G.ap_e->br[b].s - s) < 25) want = fminf(want, 9);
    float gap, osp; int ah = veh_ahead_gap(-1, G.ap_e, G.ap_dir, s, &gap, &osp);
    if (ah >= 0) want = fminf(want, fmaxf(0, osp + (gap - 9) * 0.45f));
    /* stand-off where the other driver backs up or waits for us to use a bay ahead */
    if (G.so_ai >= 0 && !G.so_player_rev && G.so_pp_ok && G.V[G.so_ai].active && G.V[G.so_ai].state != AI_REVERSE && G.V[G.so_ai].state != AI_WAIT && G.V[G.so_ai].state != AI_PULLIN) {
        float d = (G.so_pp_s - s) * G.ap_dir;
        if (d > -4 && d < 60) {
            double bx, bz; edge_point(G.ap_e, clampf(s + G.ap_dir * 6, 0, G.ap_e->len), G.so_pp_side * (G.ap_e->hw + 1.3f), &bx, &bz, 0, 0, 0);
            if (d < 14) *steer = steer_to(bx, bz, fmaxf(v, 0.1f), 6);
            want = fminf(want, fmaxf(0, d * 0.4f));
        }
    }
    if (G.rev_gear) { *thr = 1; return; }
    if (v < want) *thr = clampf((want - v) * 0.5f, 0, 1); else *brk = clampf((v - want) * 0.25f, 0, 1);
    if (want < 0.3f && v < 0.5f) { *thr = 0; *brk = 0.05f; }
}
static void player_update(mgs_input *in, float dt) {
    float steer_in, thr, brk; float ang_direct = 0; int direct = 0;
    if (G.autopilot) { autopilot_inputs(&ang_direct, &thr, &brk); direct = 1; }
    else {
        steer_in = -in->lx; if (fabsf(steer_in) < 0.08f) steer_in = 0;
        thr = in->rt; brk = in->lt;
        float mx = 0.58f / (1 + fabsf(G.speed) * 0.07f);
        ang_direct = steer_in * fabsf(steer_in) * 0.3f + steer_in * 0.7f; ang_direct *= mx;
    }
    (void)direct;
    G.steer += (clampf(ang_direct, -0.6f, 0.6f) - G.steer) * fminf(1, dt * (G.autopilot ? 5 : 4));
    float acc = 0, v = G.speed;
    if (!G.rev_gear) {
        acc += 3.0f * thr * (1 - fmaxf(v, 0) / 28.0f);
        if (brk > 0.02f) { if (v > 0.3f) acc -= 7.5f * brk; else { G.speed = v = 0; G.rev_hold += dt * (brk > 0.3f); if (G.rev_hold > 0.3f) { G.rev_gear = 1; G.rev_hold = 0; } } }
        else G.rev_hold = 0;
    } else {
        acc -= 2.4f * brk * (1 - fminf(-v, 5) / 5.2f);
        if (thr > 0.02f) { if (v < -0.3f) acc += 7.5f * thr; else { G.speed = v = 0; G.fwd_hold += dt * (thr > 0.3f); if (G.fwd_hold > 0.15f) { G.rev_gear = 0; G.fwd_hold = 0; } } }
        else G.fwd_hold = 0;
    }
    acc -= v * fabsf(v) * 0.0009f + (v > 0 ? 0.12f : v < 0 ? -0.12f : 0);
    float nv = v + acc * dt;
    if (thr < 0.02f && brk < 0.02f && v * nv < 0) nv = 0;
    if (!G.rev_gear && nv < 0) nv = 0; if (G.rev_gear && nv > 0) nv = 0;
    G.thr_in = G.rev_gear ? brk : thr;
    G.speed = nv; G.brake_lamp = (!G.rev_gear && brk > 0.05f) || (G.rev_gear && thr > 0.05f);
    float yr = G.speed * tanf(G.steer) / PX_WB;
    G.yaw = wrapf(G.yaw + yr * dt);
    G.px += sinf(G.yaw) * G.speed * dt; G.pz += cosf(G.yaw) * G.speed * dt;
    refresh_hood(0);
    /* hedges hold us on the tarmac */
    rhit r; G.brush = 0;
    if (road_near(&G.H, G.px, G.pz, 40, &r)) {
        float lim = r.hw + ((r.bay > 0 && (r.lat > 0) == (r.bayside > 0)) ? r.bay : 0) - 0.72f;
        if (!in_junction(G.px, G.pz, -0.5f) && r.d > lim) {
            float cx, cz; edge_at(r.e, r.s, &cx, &cz, 0, 0, 0);
            double ccx = r.e->ox + cx, ccz = r.e->oz + cz;
            float nx = (float)(G.px - ccx), nz = (float)(G.pz - ccz), l = sqrtf(nx * nx + nz * nz) + 1e-6f; nx /= l; nz /= l;
            float ex = r.d - lim;
            G.px -= nx * ex; G.pz -= nz * ex;
            float into = sinf(G.yaw) * nx + cosf(G.yaw) * nz;
            G.speed *= 1 - fminf(fabsf(into) * 0.6f * fminf(ex * 4, 1), 0.6f) * fminf(dt * 20, 1);
            G.brush = fminf(ex * 3, 1) * fminf(fabsf(G.speed) / 5, 1);
            float tx, tz; edge_at(r.e, r.s, 0, 0, 0, &tx, &tz); float ty = atan2f(tx, tz); if (cosf(G.yaw - ty) < 0) ty += PI;
            if (fabsf(G.speed) > 0.5f) G.yaw = wrapf(G.yaw + wrapf(ty - G.yaw) * fminf(dt * 2.5f * fminf(ex * 4, 1), 1));
        }
    }
    /* bump against other vehicles */
    for (int k = 0; k < MAXV; k++) {
        veh *w = &G.V[k]; if (!w->active) continue;
        for (int a = -1; a <= 1; a += 2) for (int b = -1; b <= 1; b += 2) {
            double ax = G.px + sinf(G.yaw) * a * 1.25f, az = G.pz + cosf(G.yaw) * a * 1.25f;
            double bx = w->x + sinf(w->yaw) * b * (VM[w->type].len * 0.25f), bz = w->z + cosf(w->yaw) * b * (VM[w->type].len * 0.25f);
            float dx = (float)(ax - bx), dz = (float)(az - bz), d = sqrtf(dx * dx + dz * dz), rr = 1.05f + VM[w->type].wid * 0.5f;
            if (d < rr && d > 1e-3f) { float push = (rr - d); G.px += dx / d * push; G.pz += dz / d * push; G.speed *= 0.5f; }
        }
    }
    player_road();
    /* ride height, pitch and roll from the road under the axles */
    float fy = road_h_at(G.px + sinf(G.yaw) * 1.45f, G.pz + cosf(G.yaw) * 1.45f, G.py), ry = road_h_at(G.px - sinf(G.yaw) * 1.5f, G.pz - cosf(G.yaw) * 1.5f, G.py);
    float ly = road_h_at(G.px + cosf(G.yaw) * 0.85f, G.pz - sinf(G.yaw) * 0.85f, G.py), rgt = road_h_at(G.px - cosf(G.yaw) * 0.85f, G.pz + sinf(G.yaw) * 0.85f, G.py);
    float ty = (fy + ry) * 0.5f;
    float k = 60, c = 11;
    G.pyv += ((ty - G.py) * k - G.pyv * c) * dt; G.py += G.pyv * dt;
    if (G.py < ty - 0.08f) { G.py = ty - 0.08f; G.pyv = fmaxf(G.pyv, 0); }
    if (G.py > ty + 0.25f) G.py = ty + 0.25f;
    G.pitch += (atan2f(fy - ry, 2.95f) - acc * 0.006f - G.pitch) * fminf(dt * 8, 1);
    G.roll += (atan2f(ly - rgt, 1.7f) * 0.8f + yr * G.speed * 0.006f - G.roll) * fminf(dt * 6, 1);
    G.spin += G.speed * dt / VM[VT_MODELX].wheel_r;
    /* breadcrumb trail for the chase camera */
    G.tr_acc += fabsf(G.speed) * dt;
    if (G.ntr == 0 || G.tr_acc > 0.8f) {
        G.tr_acc = 0;
        memmove(G.trx + 1, G.trx, sizeof(double) * 47); memmove(G.trz + 1, G.trz, sizeof(double) * 47); memmove(G.try_ + 1, G.try_, sizeof(float) * 47);
        G.trx[0] = G.px; G.trz[0] = G.pz; G.try_[0] = G.py; if (G.ntr < 48) G.ntr++;
    }
}

/* ---------------------------------------------------------------- cameras */
/* camera-relative rendering: everything is drawn relative to a render origin that hops in 256 m steps */
static double ROX, ROZ;
static vec3 rel(double x, float y, double z) { return v3((float)(x - ROX), y, (float)(z - ROZ)); }
static void rebase(void) {
    double nx = floor(G.px / 256) * 256, nz = floor(G.pz / 256) * 256;
    if (nx == ROX && nz == ROZ) return;
    vec3 d = v3((float)(ROX - nx), 0, (float)(ROZ - nz));
    G.cam = v3_add(G.cam, d); G.look = v3_add(G.look, d); ROX = nx; ROZ = nz;
}
static void camera_update(mgs_input *in, float dt) {
    float ox = in->rx, oy = in->ry; if (fabsf(ox) < 0.12f) ox = 0; if (fabsf(oy) < 0.12f) oy = 0;
    G.corb_y += ((ox * 2.4f) - G.corb_y) * fminf(dt * (ox ? 3 : 1.5f), 1);
    G.corb_p += ((oy * 0.5f) - G.corb_p) * fminf(dt * (oy ? 3 : 1.5f), 1);
    int rev = G.speed < -0.4f;
    G.cam_rev += ((rev ? 1.0f : 0.0f) - G.cam_rev) * fminf(dt * (rev ? 1.4f : 0.8f), 1);
    float fx = sinf(G.yaw), fz = cosf(G.yaw);
    vec3 cam, look; float fov = 55;
    switch (G.cam_mode) {
    case CAM_CHASE: case CAM_LOW: default: {
        float dist = G.cam_mode == CAM_LOW ? 5.1f : 7.6f, hgt = G.cam_mode == CAM_LOW ? 1.92f : 2.55f;
        /* follow the road we have driven: the breadcrumb about 'dist' behind */
        float want = G.cyaw_s;
        float yt = G.yaw;
        if (G.ntr > 3) { int i = (int)fminf(dist / 0.8f, G.ntr - 1); float dx = (float)(G.px - G.trx[i]), dz = (float)(G.pz - G.trz[i]); if (dx * dx + dz * dz > 4) yt = atan2f(dx, dz); }
        if (fabsf(G.speed) < 1.0f) yt = G.yaw;
        float target = yt + G.cam_rev * PI + G.corb_y;
        if (!G.cam_init) want = target;
        want += wrapf(target - want) * fminf(dt * (G.cam_mode == CAM_LOW ? 5.0f : 2.6f), 1);
        G.cyaw_s = want;
        if (G.scene && G.sc_dist > 0) {
            want = G.yaw + G.sc_yaw; dist = G.sc_dist; hgt = G.sc_h;
            if (G.sc_look) want = atan2f((float)(G.sc_lx - G.px), (float)(G.sc_lz - G.pz)) + G.sc_yaw;   /* frame a landmark beyond the car */
            G.cyaw_s = want;
        }
        float cyw = want, p = 0.17f + G.corb_p;
        double cx = G.px - sinf(cyw) * dist * cosf(p), cz = G.pz - cosf(cyw) * dist * cosf(p);
        float cy = G.py + hgt + sinf(p) * dist * 0.5f;
        float gy = road_h_at(cx, cz, G.py) + 0.6f; if (cy < gy) cy = gy;
        cam = rel(cx, cy, cz); look = rel(G.px + sinf(cyw) * 3.0f, G.py + 1.1f, G.pz + cosf(cyw) * 3.0f);
        if (getenv("SH_EYEX")) {
            cam = rel(atof(getenv("SH_EYEX")), atof(getenv("SH_EYEY")), atof(getenv("SH_EYEZ")));
            look = rel(atof(getenv("SH_ATX")), atof(getenv("SH_ATY")), atof(getenv("SH_ATZ")));
            G.cam = cam; G.look = look; G.cam_init = 1;
        }
        fov = 56 + fminf(fabsf(G.speed) * 0.35f, 6);
        break; }
    case CAM_COCKPIT: case CAM_BONNET: {
        vec3 lp = G.cam_mode == CAM_COCKPIT ? v3(-0.36f, 1.34f, -0.28f) : v3(0, 1.22f, 1.85f);
        /* Match the vehicle's basis so the dashboard stays fixed to the driver's view on cambers. */
        vec3 f = v3(fx * cosf(G.pitch), sinf(G.pitch), fz * cosf(G.pitch));
        vec3 l0 = v3(fz, 0, -fx), u0 = v3_cross(f, l0);
        vec3 l = v3_add(v3_scale(l0, cosf(G.roll)), v3_scale(u0, sinf(G.roll)));
        vec3 u = v3_cross(f, l);
        vec3 eye = v3_add(v3_add(v3_scale(l, lp.x), v3_scale(u, lp.y)), v3_scale(f, lp.z));
        cam = rel(G.px + eye.x, G.py + eye.y, G.pz + eye.z);
        float yy = G.corb_y * 1.2f + G.cam_rev * (G.cam_mode == CAM_COCKPIT ? 2.6f : PI);
        float pp = -(G.cam_mode == CAM_COCKPIT ? 0.12f : 0.05f) + G.corb_p;
        vec3 dir = v3_add(v3_add(v3_scale(l, sinf(yy) * cosf(pp)), v3_scale(u, -sinf(pp))), v3_scale(f, cosf(yy) * cosf(pp)));
        look = v3_add(cam, v3_scale(dir, 10));
        fov = G.cam_mode == CAM_COCKPIT ? 68 : 62;
        break; }
    case CAM_ROADSIDE: {
        double dx = G.px - G.rs_x, dz = G.pz - G.rs_z;
        float d = (float)sqrt(dx * dx + dz * dz);
        float ahead = (float)(dx * fx + dz * fz);
        if (!G.rs_ok || d > 75 || (ahead > 35)) {
            /* a new spot down the road on the verge */
            double tx, tz; float s2, lat2; int sg;
            if (G.pe) {
                float s = clampf(G.ps + G.pdir * (30 + fminf(fabsf(G.speed) * 2.2f, 40)), 0, G.pe->len);
                float side = (rnd() & 1) ? 1.f : -1.f;
                edge_point(G.pe, s, side * (G.pe->hw + 1.0f), &tx, &tz, 0, 0, 0);
                G.rs_x = tx; G.rs_z = tz; G.rs_y = road_h_at(tx, tz, G.py) + 0.9f + frand() * 1.6f; G.rs_ok = 1;
                (void)s2; (void)lat2; (void)sg;
            }
        }
        cam = rel(G.rs_x, G.rs_y, G.rs_z); look = rel(G.px, G.py + 0.9f, G.pz);
        fov = clampf(40 - d * 0.3f, 22, 45) + 10;
        break; }
    }
    if (!G.cam_init) { G.cam = cam; G.look = look; G.cam_init = 1; }
    float k = G.cam_mode >= CAM_COCKPIT ? 1 : fminf(dt * 6, 1);
    G.cam = v3_lerp(G.cam, cam, k); G.look = v3_lerp(G.look, look, G.cam_mode >= CAM_COCKPIT ? 1 : fminf(dt * 9, 1));
    G.fov += (fov - G.fov) * fminf(dt * 3, 1);
}

/* ---------------------------------------------------------------- captions: signposts and villages */
static void captions(float dt) {
    G.cap_t -= dt; G.hint_t -= dt;
    for (int k = 0; k < G.H.nnode; k++) {
        double dx = G.px - G.H.node[k].x, dz = G.pz - G.H.node[k].z;
        int id = ifloor(G.H.node[k].x / MACRO) * 7919 + ifloor(G.H.node[k].z / MACRO);
        if (dx * dx + dz * dz < 60 * 60 && id != G.last_node) {
            G.last_node = id;
            int ni = ifloor(G.H.node[k].x / MACRO), nj = ifloor(G.H.node[k].z / MACRO);
            char nm[64]; node_name(ni, nj, nm, sizeof nm);
            if (G.H.node[k].village) { snprintf(G.cap, sizeof G.cap, "%s", nm); snprintf(G.cap2, sizeof G.cap2, "please drive carefully"); }
            else {
                /* read the fingerpost */
                int ei[4], ej[4], ed[4], ae[4]; int n = node_roads(ni, nj, ei, ej, ed, ae); int l = 0; G.cap2[0] = 0;
                for (int q = 0; q < n && l < 110; q++) {
                    int oi = ae[q] ? ei[q] : (ed[q] == 0 ? ei[q] + 1 : ei[q]), oj = ae[q] ? ej[q] : (ed[q] == 0 ? ej[q] : ej[q] + 1);
                    char o[48]; node_name(oi, oj, o, sizeof o);
                    redge *e = get_edge(EK_ROAD, ei[q], ej[q], ed[q]); char mi[8]; miles(e->len, mi, sizeof mi); put_edge(e);
                    l += snprintf(G.cap2 + l, sizeof G.cap2 - l, "%s%s %s", l ? "   " : "", o, mi);
                }
                snprintf(G.cap, sizeof G.cap, "%s", nm);
            }
            G.cap_t = 7;
        }
    }
}

/* ---------------------------------------------------------------- init / update */
static void game_init(void) {
    memset(&G, 0, sizeof G);
    G.autopilot = 1; G.tod = 15.5f; G.tod_rate = 1.0f / 100.0f; G.hud = 1; G.title = 9; G.so_ai = -1; G.ntarget = 10; G.fov = 56; G.last_node = -1;
    set_weather(WX_FAIR, 1);
    /* start on the first lane south-west of the origin */
    redge *e = get_edge(EK_ROAD, 0, 0, 0);
    place_player(e, e->len * 0.3f, 1);
    put_edge(e);
}
static void game_update(mgs_input *in, float dt) {
    G.t += dt; G.title -= dt; G.mute_t -= dt;
    if (in->pressed & MGS_A) { G.autopilot = !G.autopilot; snprintf(G.hint, sizeof G.hint, "%s", G.autopilot ? "Sunday drive: the car drives itself. Press A to take the wheel" : "You have the wheel"); G.hint_t = 3; }
    if (in->pressed & MGS_Y) { G.cam_mode = (G.cam_mode + 1) % NCAM; G.cam_init = 0; G.rs_ok = 0; snprintf(G.hint, sizeof G.hint, "%s", CAM_NAME[G.cam_mode]); G.hint_t = 1.5f; }
    if (in->pressed & MGS_RB) { G.wx_set = 1; set_weather((G.wx + 1) % NWX, 0); snprintf(G.hint, sizeof G.hint, "Weather: %s", WX_NAME[G.wx]); G.hint_t = 2; }
    if (in->pressed & MGS_LB) { G.wx_set = 0; G.wx_t = 0; snprintf(G.hint, sizeof G.hint, "Weather: left to the English climate"); G.hint_t = 2; }
    if (in->held & MGS_RIGHT) G.tod = fmodf(G.tod + dt * 1.2f, 24); if (in->held & MGS_LEFT) G.tod = fmodf(G.tod - dt * 1.2f + 24, 24);
    if (in->pressed & MGS_UP) G.hud = !G.hud;
    if (in->pressed & MGS_X) G.ev_horn = 1;
    if (in->held & MGS_B) G.hl_flash = 0.15f; else G.hl_flash -= dt;
    weather_update(dt);
    player_update(in, dt);
    rebase();
    traffic_update(dt);
    camera_update(in, dt);
    captions(dt);
    if (G.so_ai >= 0 && (!G.V[G.so_ai].active || G.V[G.so_ai].e != G.pe)) { G.so_ai = -1; G.so_player_rev = 0; G.so_pp_ok = 0; }
    /* wipers follow the rain */
    float ws = G.rain > 0.6f ? 1.4f : G.rain > 0.15f ? 0.8f : G.rain > 0.03f ? 0.35f : 0;
    if (ws > 0 || fmodf(G.wiper_ph, 1) > 0.01f) G.wiper_ph += dt * fmaxf(ws, 0.6f);
    if (ws == 0 && fmodf(G.wiper_ph, 1) < 0.02f) G.wiper_ph = floorf(G.wiper_ph);
}

