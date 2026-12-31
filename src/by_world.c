/* by_world.c - the endless countryside, as pure functions of position and a seed:
 *   terrain      rolling value-noise hills (metres, y up)
 *   road graph   a jittered lattice of junctions 512 m apart; every east-west link and most north-south links
 *                exist, each a meandering B-road (two-way) or a single-track lane with passing places
 *   streams      a second, offset lattice of meandering brooks; every place one crosses a road gets a humpback bridge
 *   lakes        beside some roads, in hollows carved below the surrounding bank
 *   fields       Voronoi patchwork on a 128 m lattice (the terrain shader evaluates the identical hash)
 * Everything is deterministic, so any chunk can be (re)built on any thread in any order and still join up.
 * Absolute positions are doubles; meshes are built relative to their chunk's corner. */
#include <pthread.h>

#define MACRO 512.0
#define CHUNK 64.0
#define FCELL 128.0
#define EMAXP 420

static uint32_t WSEED = 0x5EEDB7u;
static inline uint32_t ihash(int32_t x, int32_t y, uint32_t k) {
    uint32_t h = (uint32_t)x * 0x8da6b343u ^ (uint32_t)y * 0xd8163841u ^ (k + WSEED) * 0xcb1ab31fu;
    h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15; return h;
}
static inline float ihf(int32_t x, int32_t y, uint32_t k) { return (ihash(x, y, k) >> 8) * (1.0f / 16777216.0f); }
static inline int ifloor(double v) { return (int)floor(v); }

/* ---------------------------------------------------------------- terrain */
static double vnd(double x, double z, uint32_t k) {
    int ix = ifloor(x), iz = ifloor(z); double fx = x - ix, fz = z - iz;
    fx = fx * fx * (3 - 2 * fx); fz = fz * fz * (3 - 2 * fz);
    double a = ihf(ix, iz, k), b = ihf(ix + 1, iz, k), c = ihf(ix, iz + 1, k), d = ihf(ix + 1, iz + 1, k);
    return a + (b - a) * fx + (c - a) * fz + (a - b - c + d) * fx * fz;
}
static float terrain_nat(double x, double z) {
    double h = 0;
    h += 70 * (vnd(x / 2600, z / 2600, 11) - 0.5);
    h += 30 * (vnd(x / 900, z / 900, 12) - 0.5);
    h += 11 * (vnd(x / 330, z / 330, 13) - 0.5);
    h += 3.2 * (vnd(x / 110, z / 110, 14) - 0.5);
    h += 0.7 * (vnd(x / 35, z / 35, 15) - 0.5);
    return (float)h;
}

/* ---------------------------------------------------------------- road graph nodes */
typedef struct { double x, z; float h; int village, farm; } rnode;
static rnode node_at(int i, int j) {
    rnode n;
    n.x = (i + 0.5 + (ihf(i, j, 21) - 0.5) * 0.44) * MACRO;
    n.z = (j + 0.5 + (ihf(i, j, 22) - 0.5) * 0.44) * MACRO;
    float h = 0; for (int k = 0; k < 5; k++) { double a = k * 1.2566; h += terrain_nat(n.x + cos(a) * 12 * (k > 0), n.z + sin(a) * 12 * (k > 0)); }
    n.h = h / 5;
    n.village = ihf(i, j, 23) < 0.28f;
    n.farm = !n.village && ihf(i, j, 24) < 0.4f;
    return n;
}
/* dir 0: (i,j)->(i+1,j)   dir 1: (i,j)->(i,j+1) */
static int road_exists(int i, int j, int dir) { return dir == 0 ? 1 : ihf(i, j, 31) < 0.68f; }
static int road_type(int i, int j, int dir) { return ihf(i, j, 32 + dir) < (dir == 0 ? 0.5f : 0.3f) ? 0 : 1; }   /* 0 B-road, 1 single track */

/* streams: nodes at the lattice cell corners, brooks run north -> south (+z) in some columns */
static int stream_col(int i) { return ihf(i, 0, 41) < 0.55f; }
static void snode_at(int i, int j, double *x, double *z) {
    *x = (i + (ihf(i, j, 42) - 0.5) * 0.18) * MACRO;
    *z = (j + (ihf(i, j, 43) - 0.5) * 0.18) * MACRO;
}

/* ---------------------------------------------------------------- edges (roads and streams) */
enum { EK_ROAD = 0, EK_STREAM = 1 };
typedef struct { float s, hw, side; } ppass;
typedef struct { float s; float sh; float x, z; } bridge;
typedef struct redge {
    int kind, i, j, dir, type;     /* type: road 0 B-road, 1 single track; stream: 0 */
    int ref; unsigned stamp; int valid;
    double ox, oz;                 /* polyline origin (absolute); points are relative */
    int np; float len, hw;         /* half width of carriageway / channel */
    float px[EMAXP], pz[EMAXP], ph[EMAXP], ps[EMAXP];
    float lo[2], hi[2];            /* bbox (relative) incl. width */
    float blo[EMAXP / 16 + 1][2], bhi[EMAXP / 16 + 1][2];   /* per-16-point bins */
    int npp; ppass pp[16];
    int nbr; bridge br[6];
    int grass_mid, poles, hedge_hi; float hedge_h;
    int na, nb;                    /* node ids packed (i,j) of the ends, for junction lookups */
} redge;

#define ECACHE 1024
static redge *ECA; static int ecn; static unsigned estamp;
static pthread_mutex_t emu = PTHREAD_MUTEX_INITIALIZER;

static float seg_dist2(float px, float pz, float ax, float az, float bx, float bz, float *t) {
    float dx = bx - ax, dz = bz - az, l2 = dx * dx + dz * dz;
    float u = l2 > 0 ? ((px - ax) * dx + (pz - az) * dz) / l2 : 0; u = u < 0 ? 0 : u > 1 ? 1 : u;
    float qx = ax + dx * u - px, qz = az + dz * u - pz; *t = u; return qx * qx + qz * qz;
}
static void edge_bins(redge *e, float pad) {
    e->lo[0] = e->lo[1] = 1e9f; e->hi[0] = e->hi[1] = -1e9f;
    for (int b = 0; b * 16 < e->np - 1; b++) {
        float l0 = 1e9f, l1 = 1e9f, h0 = -1e9f, h1 = -1e9f;
        for (int k = b * 16; k <= b * 16 + 16 && k < e->np; k++) { l0 = fminf(l0, e->px[k]); h0 = fmaxf(h0, e->px[k]); l1 = fminf(l1, e->pz[k]); h1 = fmaxf(h1, e->pz[k]); }
        e->blo[b][0] = l0 - pad; e->blo[b][1] = l1 - pad; e->bhi[b][0] = h0 + pad; e->bhi[b][1] = h1 + pad;
        e->lo[0] = fminf(e->lo[0], l0 - pad); e->lo[1] = fminf(e->lo[1], l1 - pad); e->hi[0] = fmaxf(e->hi[0], h0 + pad); e->hi[1] = fmaxf(e->hi[1], h1 + pad);
    }
}
/* nearest point on the polyline to absolute (x,z): returns distance, sets s, signed lateral (+ = left of travel) */
static float edge_nearest(const redge *e, double x, double z, float maxd, float *s_out, float *lat_out, int *seg_out) {
    float px = (float)(x - e->ox), pz = (float)(z - e->oz);
    if (px < e->lo[0] - maxd || px > e->hi[0] + maxd || pz < e->lo[1] - maxd || pz > e->hi[1] + maxd) return 1e9f;
    float best = maxd * maxd, bs = 0, bl = 0; int bseg = -1;
    for (int b = 0; b * 16 < e->np - 1; b++) {
        if (px < e->blo[b][0] - maxd || px > e->bhi[b][0] + maxd || pz < e->blo[b][1] - maxd || pz > e->bhi[b][1] + maxd) continue;
        for (int k = b * 16; k < b * 16 + 16 && k < e->np - 1; k++) {
            float t, d2 = seg_dist2(px, pz, e->px[k], e->pz[k], e->px[k + 1], e->pz[k + 1], &t);
            if (d2 < best) {
                best = d2; bs = e->ps[k] + (e->ps[k + 1] - e->ps[k]) * t; bseg = k;
                float dx = e->px[k + 1] - e->px[k], dz = e->pz[k + 1] - e->pz[k];
                bl = (dz * (px - e->px[k]) - dx * (pz - e->pz[k])) / (sqrtf(dx * dx + dz * dz) + 1e-6f);   /* + = left of travel? see edge_frame */
            }
        }
    }
    if (bseg < 0) return 1e9f;
    if (s_out) *s_out = bs; if (lat_out) *lat_out = bl; if (seg_out) *seg_out = bseg;
    return sqrtf(best);
}
/* position, tangent and height at arc length s (relative coords) */
static int edge_seg(const redge *e, float s) {
    int lo = 0, hi = e->np - 1;
    if (s <= 0) return 0; if (s >= e->len) return e->np - 2;
    while (hi - lo > 1) { int m = (lo + hi) / 2; if (e->ps[m] <= s) lo = m; else hi = m; }
    return lo;
}
static void edge_at(const redge *e, float s, float *x, float *z, float *h, float *tx, float *tz) {
    int k = edge_seg(e, s);
    float L = e->ps[k + 1] - e->ps[k], t = L > 0 ? (s - e->ps[k]) / L : 0; t = clampf(t, 0, 1);
    if (x) *x = e->px[k] + (e->px[k + 1] - e->px[k]) * t;
    if (z) *z = e->pz[k] + (e->pz[k + 1] - e->pz[k]) * t;
    if (h) {   /* smooth (Catmull-Rom) height so the car does not feel the 4 m polyline */
        int k0 = k > 0 ? k - 1 : k, k3 = k + 2 < e->np ? k + 2 : k + 1;
        float p0 = e->ph[k0], p1 = e->ph[k], p2 = e->ph[k + 1], p3 = e->ph[k3];
        *h = 0.5f * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (-p0 + 3 * p1 - 3 * p2 + p3) * t * t * t);
    }
    if (tx) {   /* tangent blended across the vertex for smooth steering */
        float dx = e->px[k + 1] - e->px[k], dz = e->pz[k + 1] - e->pz[k], l = sqrtf(dx * dx + dz * dz) + 1e-6f;
        dx /= l; dz /= l;
        int kn = t > 0.5f ? (k + 2 < e->np ? k + 1 : k) : (k > 0 ? k - 1 : k);
        float ex = e->px[kn + 1] - e->px[kn], ez = e->pz[kn + 1] - e->pz[kn], el = sqrtf(ex * ex + ez * ez) + 1e-6f;
        ex /= el; ez /= el;
        float w = t > 0.5f ? (t - 0.5f) : (0.5f - t);
        dx = dx * (1 - w) + ex * w; dz = dz * (1 - w) + ez * w; l = sqrtf(dx * dx + dz * dz) + 1e-6f;
        *tx = dx / l; *tz = dz / l;
    }
}
/* extra width of a passing place at s (single track): returns bay width and side (+1 left, -1 right) */
static float edge_bay(const redge *e, float s, float *side) {
    for (int k = 0; k < e->npp; k++) {
        float d = fabsf(s - e->pp[k].s), half = 9.0f;
        if (d < half + 6) { float w = d < half ? 1 : 1 - (d - half) / 6; w = w * w * (3 - 2 * w); if (side) *side = e->pp[k].side; return e->pp[k].hw * w; }
    }
    if (side) *side = 0; return 0;
}

static void build_polyline(redge *e, double ax, double az, double bx, double bz, float step, float wig, float mea, uint32_t seed) {
    e->ox = ax; e->oz = az;
    double dx = bx - ax, dz = bz - az, L0 = sqrt(dx * dx + dz * dz);
    double nx = -dz / L0, nz = dx / L0;
    float a1 = (ihf(seed, 1, 51) - 0.5f) * 2 * wig, a2 = (ihf(seed, 2, 51) - 0.5f) * 2 * wig * 0.5f, a3 = (ihf(seed, 3, 51) - 0.5f) * 2 * wig * 0.3f;
    /* dense raw curve, then resample by arc length */
    enum { NR = 1200 };
    static __thread float rx[NR + 1], rz[NR + 1], rs[NR + 1];
    for (int k = 0; k <= NR; k++) {
        double t = (double)k / NR, env = sin(M_PI * t);
        double off = L0 * (a1 * sin(M_PI * t) + a2 * sin(2 * M_PI * t) + a3 * sin(3 * M_PI * t));
        double mx = ax + dx * t, mz = az + dz * t;
        off += mea * env * (vnd(mx / 70.0, mz / 70.0, seed % 997 + 52) - 0.5) * 2;
        off += mea * 0.35 * env * (vnd(mx / 23.0, mz / 23.0, seed % 991 + 53) - 0.5) * 2;
        rx[k] = (float)(dx * t + nx * off); rz[k] = (float)(dz * t + nz * off);
        rs[k] = k ? rs[k - 1] + sqrtf((rx[k] - rx[k - 1]) * (rx[k] - rx[k - 1]) + (rz[k] - rz[k - 1]) * (rz[k] - rz[k - 1])) : 0;
    }
    float total = rs[NR]; int n = (int)ceilf(total / step); if (n > EMAXP - 1) n = EMAXP - 1; if (n < 2) n = 2;
    int j = 0;
    for (int k = 0; k <= n; k++) {
        float s = total * k / n;
        while (j < NR - 1 && rs[j + 1] < s) j++;
        float t = (s - rs[j]) / (rs[j + 1] - rs[j] + 1e-9f);
        e->px[k] = rx[j] + (rx[j + 1] - rx[j]) * t; e->pz[k] = rz[j] + (rz[j + 1] - rz[j]) * t; e->ps[k] = s;
    }
    e->np = n + 1; e->len = total;
}
static void smooth_heights(float *h, int n, int win, int passes) {
    static __thread float tmp[EMAXP];
    for (int p = 0; p < passes; p++) {
        for (int k = 0; k < n; k++) {
            float a = 0; int c = 0;
            for (int d = -win; d <= win; d++) { int q = k + d; if (q < 0) q = 0; if (q >= n) q = n - 1; a += h[q]; c++; }
            tmp[k] = a / c;
        }
        memcpy(h, tmp, sizeof(float) * n);
    }
}

static void gen_stream(redge *e, int i, int j) {
    double ax, az, bx, bz; snode_at(i, j, &ax, &az); snode_at(i, j + 1, &bx, &bz);
    build_polyline(e, ax, az, bx, bz, 3.0f, 0.05f, 34.0f, ihash(i, j, 61));
    e->hw = 1.3f + ihf(i, j, 62) * 1.0f;
    for (int k = 0; k < e->np; k++) e->ph[k] = terrain_nat(e->ox + e->px[k], e->oz + e->pz[k]);
    smooth_heights(e->ph, e->np, 6, 3);
    for (int k = 0; k < e->np; k++) e->ph[k] -= 1.5f;   /* bed */
    edge_bins(e, e->hw + 4);
    e->npp = 0; e->nbr = 0;
}
static redge *get_edge(int kind, int i, int j, int dir);
static void put_edge(redge *e);

static void gen_road(redge *e, int i, int j, int dir) {
    rnode A = node_at(i, j), B = dir == 0 ? node_at(i + 1, j) : node_at(i, j + 1);
    e->type = road_type(i, j, dir);
    uint32_t seed = ihash(i, j, 70 + dir);
    build_polyline(e, A.x, A.z, B.x, B.z, 4.0f, dir == 0 ? 0.09f : 0.06f, e->type ? 22.0f : 12.0f, seed);
    e->hw = e->type == 0 ? 3.1f : 1.75f;
    for (int k = 0; k < e->np; k++) e->ph[k] = terrain_nat(e->ox + e->px[k], e->oz + e->pz[k]);
    smooth_heights(e->ph, e->np, e->type ? 3 : 5, 3);
    /* pin the ends to the junction heights */
    float d0 = A.h - e->ph[0], d1 = B.h - e->ph[e->np - 1];
    for (int k = 0; k < e->np; k++) { float t = e->ps[k] / e->len; e->ph[k] += d0 * (1 - t) + d1 * t; }
    edge_bins(e, e->hw + 8);
    /* humpback bridges where a brook crosses */
    e->nbr = 0;
    int ci = ifloor((A.x + B.x) * 0.5 / MACRO), cj = ifloor((A.z + B.z) * 0.5 / MACRO);
    for (int si = ci - 1; si <= ci + 2 && e->nbr < 6; si++) {
        if (!stream_col(si)) continue;
        for (int sj = cj - 2; sj <= cj + 1 && e->nbr < 6; sj++) {
            redge *st = get_edge(EK_STREAM, si, sj, 1);
            float ox = (float)(st->ox - e->ox), oz = (float)(st->oz - e->oz);
            if (st->hi[0] + ox < e->lo[0] || st->lo[0] + ox > e->hi[0] || st->hi[1] + oz < e->lo[1] || st->lo[1] + oz > e->hi[1]) { put_edge(st); continue; }
            for (int a = 0; a < e->np - 1 && e->nbr < 6; a++) {
                float x1 = e->px[a], z1 = e->pz[a], x2 = e->px[a + 1], z2 = e->pz[a + 1];
                for (int b = 0; b < st->np - 1; b++) {
                    float x3 = st->px[b] + ox, z3 = st->pz[b] + oz, x4 = st->px[b + 1] + ox, z4 = st->pz[b + 1] + oz;
                    if (fmaxf(x3, x4) < fminf(x1, x2) || fminf(x3, x4) > fmaxf(x1, x2) || fmaxf(z3, z4) < fminf(z1, z2) || fminf(z3, z4) > fmaxf(z1, z2)) continue;
                    float den = (x1 - x2) * (z3 - z4) - (z1 - z2) * (x3 - x4); if (fabsf(den) < 1e-6f) continue;
                    float t = ((x1 - x3) * (z3 - z4) - (z1 - z3) * (x3 - x4)) / den, u = -((x1 - x2) * (z1 - z3) - (z1 - z2) * (x1 - x3)) / den;
                    if (t < 0 || t > 1 || u < 0 || u > 1) continue;
                    float s = e->ps[a] + (e->ps[a + 1] - e->ps[a]) * t;
                    if (s < 30 || s > e->len - 30) continue;
                    int dup = 0; for (int q = 0; q < e->nbr; q++) if (fabsf(e->br[q].s - s) < 40) dup = 1;
                    if (dup) continue;
                    bridge *br = &e->br[e->nbr++]; br->s = s; br->x = x1 + (x2 - x1) * t; br->z = z1 + (z2 - z1) * t;
                    br->sh = st->ph[b] + (st->ph[b + 1] - st->ph[b]) * u;   /* brook bed under the arch */
                }
            }
            put_edge(st);
        }
    }
    for (int q = 0; q < e->nbr; q++) {   /* the hump: road rises ~1.7 m over a 30 m crest */
        float sb = e->br[q].s;
        float need = e->br[q].sh + 1.5f + 2.6f;   /* bed + water + arch clearance + deck */
        for (int k = 0; k < e->np; k++) {
            float d = fabsf(e->ps[k] - sb) / 17.0f; if (d >= 1) continue;
            float w = 0.5f + 0.5f * cosf(d * PI);
            float base = e->ph[k];
            float top = fmaxf(base + 1.4f, need);
            e->ph[k] = base + (top - base) * w;
        }
    }
    /* passing places on single track */
    e->npp = 0;
    if (e->type == 1) {
        float s = 35 + ihf(i, j, 81 + dir) * 30;
        int q = 0;
        while (s < e->len - 35 && e->npp < 16) {
            int clash = 0; for (int b = 0; b < e->nbr; b++) if (fabsf(e->br[b].s - s) < 32) clash = 1;
            if (!clash) { ppass *p = &e->pp[e->npp++]; p->s = s; p->hw = 2.7f; p->side = ihf(i * 7 + q, j, 83 + dir) < 0.5f ? 1.0f : -1.0f; }
            s += 75 + ihf(i * 13 + q, j, 84 + dir) * 55; q++;
        }
    }
    e->grass_mid = e->type == 1 && ihf(i, j, 85 + dir) < 0.55f;
    e->poles = ihf(i, j, 87 + dir) < 0.45f ? (ihf(i, j, 88 + dir) < 0.5f ? 1 : -1) : 0;
    e->hedge_h = e->type == 1 ? 1.22f + ihf(i, j, 89 + dir) * 0.78f : 0.95f + ihf(i, j, 89 + dir) * 0.42f;
    e->na = i * 65536 + j; e->nb = dir == 0 ? (i + 1) * 65536 + j : i * 65536 + j + 1;
}

static redge *get_edge(int kind, int i, int j, int dir) {
    pthread_mutex_lock(&emu);
    if (!ECA) ECA = calloc(ECACHE, sizeof(redge));
    estamp++;
    for (int k = 0; k < ecn; k++) {
        redge *e = &ECA[k];
        if (e->valid && e->kind == kind && e->i == i && e->j == j && e->dir == dir) { e->ref++; e->stamp = estamp; pthread_mutex_unlock(&emu); while (__atomic_load_n(&e->valid, __ATOMIC_ACQUIRE) == 1) sched_yield(); return e; }
    }
    int slot = -1;
    if (ecn < ECACHE) slot = ecn++;
    else { unsigned old = ~0u; for (int k = 0; k < ECACHE; k++) if (!ECA[k].ref && ECA[k].stamp < old) { old = ECA[k].stamp; slot = k; } }
    if (slot < 0) { fprintf(stderr, "byway: edge cache exhausted\n"); exit(1); }
    redge *e = &ECA[slot];
    e->valid = 1; e->kind = kind; e->i = i; e->j = j; e->dir = dir; e->ref = 1; e->stamp = estamp;
    pthread_mutex_unlock(&emu);
    if (kind == EK_STREAM) gen_stream(e, i, j); else gen_road(e, i, j, dir);
    __atomic_store_n(&e->valid, 2, __ATOMIC_RELEASE);
    return e;
}
static void put_edge(redge *e) { pthread_mutex_lock(&emu); e->ref--; pthread_mutex_unlock(&emu); }

/* ---------------------------------------------------------------- neighbourhoods */
typedef struct {
    redge *road[72]; int nroad;
    redge *stream[16]; int nstream;
    struct { double x, z; float r, level, ex; float ang; int ok; } lake[12]; int nlake;
    rnode node[16]; int nnode; int ni0, nj0;
} hood;
static void lake_of(int i, int j, hood *H);
/* gather everything that can influence the square [x0,x1]x[z0,z1] */
static void hood_get(hood *H, double x0, double z0, double x1, double z1) {
    H->nroad = H->nstream = H->nlake = H->nnode = 0;
    int i0 = ifloor(x0 / MACRO - 0.75), i1 = ifloor(x1 / MACRO + 0.75), j0 = ifloor(z0 / MACRO - 0.75), j1 = ifloor(z1 / MACRO + 0.75);
    for (int i = i0 - 1; i <= i1; i++) for (int j = j0 - 1; j <= j1; j++) for (int d = 0; d < 2; d++) {
        if (!road_exists(i, j, d) || H->nroad >= 72) continue;
        redge *e = get_edge(EK_ROAD, i, j, d);
        float ax = (float)(x0 - e->ox), az = (float)(z0 - e->oz), bx = (float)(x1 - e->ox), bz = (float)(z1 - e->oz);
        if (e->hi[0] < ax - 30 || e->lo[0] > bx + 30 || e->hi[1] < az - 30 || e->lo[1] > bz + 30) { put_edge(e); continue; }
        H->road[H->nroad++] = e;
    }
    for (int i = i0; i <= i1 + 1; i++) { if (!stream_col(i)) continue; for (int j = j0 - 1; j <= j1 + 1; j++) {
        if (H->nstream >= 16) break;
        redge *e = get_edge(EK_STREAM, i, j, 1);
        float ax = (float)(x0 - e->ox), az = (float)(z0 - e->oz), bx = (float)(x1 - e->ox), bz = (float)(z1 - e->oz);
        if (e->hi[0] < ax - 20 || e->lo[0] > bx + 20 || e->hi[1] < az - 20 || e->lo[1] > bz + 20) { put_edge(e); continue; }
        H->stream[H->nstream++] = e;
    } }
    for (int i = i0 - 1; i <= i1; i++) for (int j = j0 - 1; j <= j1; j++) lake_of(i, j, H);
    for (int i = i0; i <= i1 && H->nnode < 16; i++) for (int j = j0; j <= j1 && H->nnode < 16; j++) {
        rnode n = node_at(i, j);
        if (n.x > x0 - 200 && n.x < x1 + 200 && n.z > z0 - 200 && n.z < z1 + 200) H->node[H->nnode++] = n;
    }
}
static void hood_put(hood *H) {
    for (int k = 0; k < H->nroad; k++) put_edge(H->road[k]);
    for (int k = 0; k < H->nstream; k++) put_edge(H->stream[k]);
    H->nroad = H->nstream = 0;
}

typedef struct { redge *e; float d, s, lat, hw, h, bay, bayside; } rhit;
/* nearest road (centre-line distance minus nothing) among the hood's roads */
static int road_near(const hood *H, double x, double z, float maxd, rhit *o) {
    o->e = 0; o->d = 1e9f;
    for (int k = 0; k < H->nroad; k++) {
        float s, lat; int sg;
        float d = edge_nearest(H->road[k], x, z, maxd, &s, &lat, &sg);
        if (d < o->d) { o->d = d; o->e = H->road[k]; o->s = s; o->lat = lat; }
    }
    if (!o->e) return 0;
    edge_at(o->e, o->s, 0, 0, &o->h, 0, 0);
    o->bay = edge_bay(o->e, o->s, &o->bayside);
    o->hw = o->e->hw;
    return 1;
}
/* distance to the paved edge, accounting for which side a passing bay is on */
static float road_edge_dist(const rhit *r) {
    float w = r->hw;
    if (r->bay > 0 && ((r->lat > 0) == (r->bayside > 0))) w += r->bay;
    return r->d - w;
}
static float stream_near(const hood *H, double x, double z, float maxd, float *bed, float *hw) {
    float best = 1e9f;
    for (int k = 0; k < H->nstream; k++) {
        float s, lat; int sg;
        float d = edge_nearest(H->stream[k], x, z, maxd, &s, &lat, &sg);
        if (d < best) { best = d; float hh; edge_at(H->stream[k], s, 0, 0, &hh, 0, 0); if (bed) *bed = hh; if (hw) *hw = H->stream[k]->hw; }
    }
    return best;
}

/* lakes beside some east-west roads */
static void lake_of(int i, int j, hood *H) {
    if (ihf(i, j, 91) > 0.24f || H->nlake >= 12) return;
    redge *e = get_edge(EK_ROAD, i, j, 0);
    float s = e->len * (0.35f + 0.3f * ihf(i, j, 92));
    float x, z, h, tx, tz; edge_at(e, s, &x, &z, &h, &tx, &tz);
    float side = ihf(i, j, 93) < 0.5f ? 1 : -1;
    float r = 38 + ihf(i, j, 94) * 52, ex = 1.0f + ihf(i, j, 95) * 0.7f;
    float off = r * ex + 30;
    double cx = e->ox + x - tz * side * off, cz = e->oz + z + tx * side * off;
    put_edge(e);
    /* keep clear of every road near it */
    for (int a = i - 1; a <= i + 1; a++) for (int b = j - 1; b <= j + 1; b++) for (int d = 0; d < 2; d++) {
        if (!road_exists(a, b, d)) continue;
        redge *q = get_edge(EK_ROAD, a, b, d);
        float dd = edge_nearest(q, cx, cz, r * ex + 40, 0, 0, 0);
        put_edge(q);
        if (dd < r * ex + 22) return;
    }
    float lvl = 1e9f;
    for (int k = 0; k < 20; k++) { float a = k * TAU / 20; lvl = fminf(lvl, terrain_nat(cx + cosf(a) * r * ex * 1.15f, cz + sinf(a) * r * 1.15f)); }
    int n = H->nlake++;
    H->lake[n].x = cx; H->lake[n].z = cz; H->lake[n].r = r; H->lake[n].ex = ex; H->lake[n].level = lvl - 0.5f; H->lake[n].ang = ihf(i, j, 96) * TAU; H->lake[n].ok = 1;
}
/* lake shape: returns normalised radius (1 = shoreline) */
static float lake_rn(const hood *H, int k, double x, double z) {
    double dx = x - H->lake[k].x, dz = z - H->lake[k].z;
    float ca = cosf(H->lake[k].ang), sa = sinf(H->lake[k].ang);
    float u = (float)(dx * ca + dz * sa) / H->lake[k].ex, v = (float)(-dx * sa + dz * ca);
    float th = atan2f(v, u);
    float wob = 1 + 0.12f * sinf(th * 3 + H->lake[k].ang * 5) + 0.07f * sinf(th * 5 + 1.3f) ;
    return sqrtf(u * u + v * v) / (H->lake[k].r * wob);
}

/* ---------------------------------------------------------------- fields: the identical hash is in terrain.fs */
typedef struct { double x, z; int a, b; uint32_t h; int type; } fseed;
enum { F_PASTURE, F_MEADOW, F_WHEAT, F_BARLEY, F_PLOUGH, F_RAPE, F_WOOD, F_STUBBLE };
static int field_type_h(uint32_t h) {
    float f = (h & 0xffff) / 65536.0f;
    if (f < 0.34f) return F_PASTURE; if (f < 0.45f) return F_MEADOW; if (f < 0.63f) return F_WHEAT; if (f < 0.71f) return F_BARLEY;
    if (f < 0.79f) return F_PLOUGH; if (f < 0.85f) return F_RAPE; if (f < 0.93f) return F_WOOD; return F_STUBBLE;
}
static fseed fseed_at(int a, int b) {
    fseed s; s.a = a; s.b = b; s.h = ihash(a, b, 101);
    s.x = (a + 0.12 + 0.76 * ((s.h >> 8 & 0xff) / 255.0)) * FCELL;
    s.z = (b + 0.12 + 0.76 * ((s.h >> 16 & 0xff) / 255.0)) * FCELL;
    s.type = field_type_h(s.h);
    return s;
}
static fseed field_at(double x, double z) {
    int a = ifloor(x / FCELL), b = ifloor(z / FCELL); fseed best = { 0 }; double bd = 1e30;
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
        fseed s = fseed_at(a + dx, b + dy); double d = (s.x - x) * (s.x - x) + (s.z - z) * (s.z - z);
        if (d < bd) { bd = d; best = s; }
    }
    return best;
}

static float hw_of_type(int t) { return t == 0 ? 3.1f : 1.75f; }
static int node_roads(int i, int j, int *ei, int *ej, int *ed, int *atend) {
    int n = 0;
    if (road_exists(i, j, 0)) { ei[n] = i; ej[n] = j; ed[n] = 0; atend[n] = 0; n++; }
    if (road_exists(i - 1, j, 0)) { ei[n] = i - 1; ej[n] = j; ed[n] = 0; atend[n] = 1; n++; }
    if (road_exists(i, j, 1)) { ei[n] = i; ej[n] = j; ed[n] = 1; atend[n] = 0; n++; }
    if (road_exists(i, j - 1, 1)) { ei[n] = i; ej[n] = j - 1; ed[n] = 1; atend[n] = 1; n++; }
    return n;
}
static float junction_r(int i, int j) {
    int ei[4], ej[4], ed[4], ae[4]; int n = node_roads(i, j, ei, ej, ed, ae); float r = 0;
    for (int k = 0; k < n; k++) r = fmaxf(r, hw_of_type(road_type(ei[k], ej[k], ed[k])));
    return r + 4.0f;
}

/* ---------------------------------------------------------------- the final ground height */
typedef struct { float h; float road_d; float hedge_ao; int water; float bank; } gsample;
static float ground_h(const hood *H, double x, double z, gsample *gs) {
    float h = terrain_nat(x, z);
    int water = 0; float bank = 0;
    for (int k = 0; k < H->nlake; k++) {
        float rn = lake_rn(H, k, x, z);
        if (rn > 1.6f) continue;
        float L = H->lake[k].level;
        if (rn < 1) { float dep = 0.4f + 3.5f * sqrtf(1 - rn); h = fminf(h, L - dep); water = 1; }
        else { float t = (rn - 1) / 0.6f; h = fminf(h, L - 0.4f + t * t * 3.0f + t * 1.2f); bank = fmaxf(bank, 1 - t); }
    }
    rhit r; float rd = 1e9f; int hr = road_near(H, x, z, 40, &r);
    for (int k = 0; k < H->nnode; k++) {
        double dx = x - H->node[k].x, dz = z - H->node[k].z; float d = (float)sqrt(dx * dx + dz * dz);
        if (d > 30) continue;
        float rj = junction_r(ifloor(H->node[k].x / MACRO), ifloor(H->node[k].z / MACRO)), base = (hr ? r.h : H->node[k].h) - 0.12f;
        if (d < rj + 1.5f) h = base; else if (d < rj + 9) { float t = smoothstepf(rj + 1.5f, rj + 9, d); h = base + (h - base) * t; }
    }
    if (hr && r.d < 16) {
        float ed = road_edge_dist(&r); rd = ed;
        float base = r.h - 0.12f;
        if (ed < 1.2f) h = base;
        else if (ed < 9) { float t = smoothstepf(1.2f, 9, ed); h = base + (h - base) * t; }
    }
    float bed, shw;
    float sd = stream_near(H, x, z, 9, &bed, &shw);
    if (sd < shw + 5) {
        float t = sd < shw ? 0 : (sd - shw) / 5.0f;
        float ch = bed - 0.2f * (1 - sd / shw) * (sd < shw);
        float sh = ch + (h - ch) * smoothstepf(0, 1, t);
        if (sh < h) h = sh;
        if (sd < shw + 0.6f) water = 2;
        bank = fmaxf(bank, 1 - t);
    }
    if (gs) { gs->h = h; gs->road_d = rd; gs->water = water; gs->bank = bank; gs->hedge_ao = 0; }
    return h;
}
