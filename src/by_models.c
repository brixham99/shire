/* by_models.c - crafted meshes: six hedgerow / woodland trees (three LODs each), the red Model X (body, glass, lamps,
 * interior, wipers, wheels) and the lane traffic: a hatchback, a white van, a tractor and a Land Rover-ish 4x4.
 * Everything is built from the brush in by_core.h at start-up. Vehicle local space: +z forward, +x left, y up. */

/* ---------------------------------------------------------------- trees */
typedef struct { mesh m[3]; int cut[3]; float h; } ttemplate;
static ttemplate TT[NTT];
static void canopy_cards(vec3 c, float rx, float ry, float rz, int n, int tile, float size, vec3 col, uint32_t seed) {
    int sl = BR.layer, sm = BR.mat; BR.layer = L_TREELEAF; BR.mat = M_CARD;
    for (int i = 0; i < n; i++) {
        uint32_t h = ihash(i, seed, 400);
        float u = (h & 1023) / 1023.f * TAU, v = acosf(1 - 2 * ((h >> 10) & 1023) / 1023.f);
        vec3 d = v3(sinf(v) * cosf(u), cosf(v), sinf(v) * sinf(u));
        if (d.y < -0.6f) d.y = -0.6f;
        vec3 p = v3(c.x + d.x * rx * 0.92f, c.y + d.y * ry * 0.92f, c.z + d.z * rz * 0.92f);
        float s = size * (0.8f + ((h >> 20) & 255) / 255.f * 0.5f);
        vec3 up = v3_scale(v3_norm(v3_add(d, v3(0, 0.9f, 0))), s);
        vec3 sd = v3_scale(v3_norm(v3_cross(d, v3(0.3f, 1, 0.2f))), s);
        float k = 0.75f + 0.45f * (d.y * 0.5f + 0.5f);
        BR.col = v3_scale(col, k);
        BR.wind = 0.6f;
        card(v3_sub(p, v3_scale(up, 0.45f)), up, sd, tile, d);
    }
    BR.layer = sl; BR.mat = sm; BR.wind = 0;
}
static void build_tree(int type) {
    /* English hedgerow and parkland trees: a short stout bole that forks into limbs, carrying a crown of
     * leaf clumps spread over an ellipsoid shell, so the silhouette is a broad lumpy dome (oak, beech),
     * an upright oval (ash), a low weeping mound (willow) or a small tangled bush-tree (hawthorn). */
    struct { float trunk_h, trunk_r, cy, rx, ry, clump; int clumps; vec3 leaf, bark; int tile; float droop; } P;
    switch (type) {
    case T_OAK:   P = (typeof(P)){ 2.6f, 0.62f, 7.6f, 6.4f, 4.2f, 2.9f, 13, rgb(66, 90, 36), rgb(104, 96, 84), 0, 0.0f }; break;
    case T_OAK2:  P = (typeof(P)){ 3.0f, 0.5f, 7.4f, 5.2f, 3.9f, 2.6f, 11, rgb(62, 86, 34), rgb(98, 92, 82), 0, 0.0f }; break;
    case T_ASH:   P = (typeof(P)){ 4.2f, 0.4f, 10.2f, 4.3f, 5.4f, 2.3f, 12, rgb(92, 116, 52), rgb(146, 144, 132), 1, 0.0f }; break;
    case T_BEECH: P = (typeof(P)){ 3.2f, 0.48f, 9.2f, 5.6f, 5.0f, 2.8f, 12, rgb(70, 98, 36), rgb(150, 150, 146), 2, 0.0f }; break;
    case T_WILLOW:P = (typeof(P)){ 2.0f, 0.5f, 5.6f, 4.6f, 3.0f, 2.5f, 11, rgb(118, 136, 84), rgb(108, 98, 84), 3, 1.0f }; break;
    default:      P = (typeof(P)){ 2.4f, 0.26f, 4.9f, 2.7f, 2.1f, 1.6f, 9, rgb(70, 90, 40), rgb(92, 82, 70), 0, 0.0f }; break;
    }
    for (int lod = 0; lod < 3; lod++) {
        mesh *m = &TT[type].m[lod]; BR.m = m; br_reset();
        uint32_t seed = 900 + type * 17;
        BR.layer = L_BARK; BR.mat = M_OPAQUE; BR.col = P.bark;
        int sides = lod == 0 ? 9 : lod == 1 ? 6 : 4;
        vec3 fork = v3(0.08f, P.trunk_h, 0.04f);
        tube(v3(0, -0.4f, 0), fork, P.trunk_r * 1.25f, P.trunk_r * 0.85f, sides, 0.3f);
        if (lod < 2) tube(fork, v3(0, lerpf(P.trunk_h, P.cy, 0.8f), 0), P.trunk_r * 0.85f, P.trunk_r * 0.3f, sides, 0.3f);   /* the leader */
        /* clump centres on the crown shell: one heart clump, the rest spread round it, upper half favoured */
        vec3 cc[20]; float cr[20] = { 0 };
        vec3 C = v3(0, P.cy, 0);
        for (int k = 0; k < P.clumps; k++) {
            uint32_t h = ihash(k, seed, 401);
            if (k == 0) { cc[k] = v3(0, P.cy + P.ry * 0.15f, 0); cr[k] = P.clump * 1.25f; continue; }
            float a = TAU * (k * 0.618034f) + ((h & 255) / 255.f - 0.5f) * 0.5f;
            float e = -0.45f + 1.3f * (((h >> 8) & 255) / 255.f);           /* elevation -0.45..0.85 */
            if (P.droop > 0) e -= 0.35f;
            float ce = cosf(e), se = sinf(e);
            float shell = 0.62f + 0.12f * (((h >> 16) & 255) / 255.f);
            cc[k] = v3(cosf(a) * ce * P.rx * shell, P.cy + se * P.ry * shell, sinf(a) * ce * P.rx * shell);
            cr[k] = P.clump * (0.8f + 0.35f * ((h >> 24) & 255) / 255.f);
        }
        /* limbs from the fork out to the clumps (main ones thick, near, rising) */
        if (lod < 2) for (int k = 1; k < P.clumps; k++) {
            if (lod == 1 && (k & 1)) continue;
            vec3 tip = v3(cc[k].x * 0.72f, lerpf(P.trunk_h, cc[k].y, 0.75f) - cr[k] * 0.2f, cc[k].z * 0.72f);
            /* limbs leave the leader at staggered heights rather than all from one fork */
            float bh = lerpf(P.trunk_h * 0.85f, lerpf(P.trunk_h, P.cy, 0.55f), (float)((k * 5) % P.clumps) / P.clumps);
            vec3 base = v3(0.08f * (1 - (bh - P.trunk_h) / (P.cy - P.trunk_h + 0.01f)), bh, 0.04f);
            if (bh < tip.y - 0.5f) tip.y = fmaxf(tip.y, bh + 0.8f);
            vec3 mid = v3(tip.x * 0.5f, lerpf(bh, tip.y, 0.45f), tip.z * 0.5f);
            tube(base, mid, P.trunk_r * 0.5f, P.trunk_r * 0.34f, lod ? 4 : 6, 0.3f);
            tube(mid, tip, P.trunk_r * 0.34f, P.trunk_r * 0.14f, lod ? 4 : 5, 0.3f);
        }
        BR.layer = L_TREELEAF; BR.mat = M_FOLIAGE;
        if (lod == 2) {   /* far: one lumpy crown ellipsoid plus a couple of shoulders */
            float sh = 0.85f;
            BR.col = v3_scale(P.leaf, sh);
            blob(v3(0, P.cy, 0), P.rx * 0.95f, P.ry * 0.95f, P.rx * 0.95f, 5, 7, 0.22f, seed);
            for (int k = 1; k <= 2; k++) { BR.col = v3_scale(P.leaf, 0.8f + 0.1f * k);
                blob(cc[k * 3], cr[k * 3] * 1.1f, cr[k * 3], cr[k * 3] * 1.1f, 4, 6, 0.2f, seed + k); }
        } else for (int k = 0; k < P.clumps; k++) {
            if (lod == 1 && k > 0 && (k % 3) == 2) continue;
            uint32_t h = ihash(k, seed, 402);
            float r = cr[k] * (lod == 1 ? 1.12f : 1.0f);
            /* self-shading: clumps low and inside the crown are darker */
            float up = clampf((cc[k].y - (P.cy - P.ry)) / (P.ry * 2.0f), 0, 1);
            float out = clampf(v3_len(v3_sub(cc[k], C)) / fmaxf(P.rx, P.ry), 0, 1);
            float sh = 0.5f + 0.35f * up + 0.2f * out;
            BR.col = v3_scale(P.leaf, sh * (0.9f + 0.2f * ((h >> 8) & 255) / 255.f));
            int la = lod == 0 ? 6 : 5, lo = lod == 0 ? 9 : 7;
            float ry = P.droop > 0 ? r * 1.2f : r * 0.85f;
            vec3 c = cc[k]; if (P.droop > 0) c.y -= r * 0.25f;
            blob(c, r, ry, r, la, lo, 0.3f, seed + k);
            cc[k] = c;
        }
        /* the solid part is drawn back-face culled; the leaf cards after it, two-sided */
        TT[type].cut[lod] = m->n;
        if (lod < 2) for (int k = 0; k < P.clumps; k++) {
            if (lod == 1 && (k % 2)) continue;
            float r = cr[k];
            float ry = P.droop > 0 ? r * 1.2f : r * 0.85f;
            if (lod == 0) canopy_cards(cc[k], r, ry, r, type == T_THORN ? 7 : 10, P.tile, type == T_THORN ? 0.95f : 1.45f, P.leaf, seed * 31 + k);
            else canopy_cards(cc[k], r, ry, r, 4, P.tile, 2.6f, P.leaf, seed * 31 + k);
        }
    }
    TT[type].h = P.cy + P.ry * 1.1f;
    br_reset();
}

/* ---------------------------------------------------------------- vehicles */
enum { VT_MODELX, VT_HATCH, VT_VAN, VT_TRACTOR, VT_4X4, NVT };
enum { LAMP_HEAD = 1, LAMP_TAIL = 2, LAMP_BRAKE = 3, LAMP_REV = 4, LAMP_DRL = 5, LAMP_IND = 6, LAMP_SCREEN = 7 };
typedef struct {
    mesh body, glass, inner, wheel, wiper;
    float wheelbase, track, wheel_r, len, wid, hgt, front_axle, rear_axle;
    float rear_wheel_r;          /* tractors */
    vec3 paint;
} vmodel;
static vmodel VM[NVT];

static float pw_lerp(const float *pts, int n, float u) {   /* piecewise-linear (u,y) pairs, smoothed */
    if (u <= pts[0]) return pts[1];
    for (int i = 0; i < n - 1; i++) if (u <= pts[i * 2 + 2]) { float t = (u - pts[i * 2]) / (pts[i * 2 + 2] - pts[i * 2]); t = t * t * (3 - 2 * t); return pts[i * 2 + 1] + (pts[i * 2 + 3] - pts[i * 2 + 1]) * t; }
    return pts[n * 2 - 1];
}
typedef struct {
    const float *top, *belt, *bot, *wid, *roofw; int ntop, nbelt, nbot, nwid, nroofw;
    float len;
    float glass_side0, glass_side1, ws0, ws1, rw0, rw1;   /* side window u-range, windscreen u-range, rear window u-range */
    int pillar;                                           /* 1: dark pillars between side windows */
    float ax0, ax1, arch_r, arch_y;                      /* wheel arches cut into the sill (arch_r 0: none) */
} carprof;
/* lofted car body: stations along local z, cross-sections symmetric about x = 0 */
static void loft_body(vmodel *vm, const carprof *cp, vec3 paint) {
    enum { NS = 72, NP = 12 };
    vec3 S[NS + 1][NP]; float U[NS + 1];
    for (int i = 0; i <= NS; i++) {
        float u = (float)i / NS; U[i] = u;
        float z = (u - 0.5f) * cp->len;
        float yt = pw_lerp(cp->top, cp->ntop, u), yb = pw_lerp(cp->bot, cp->nbot, u), ys = fminf(pw_lerp(cp->belt, cp->nbelt, u), yt - 0.02f);
        float w = pw_lerp(cp->wid, cp->nwid, u), wr = pw_lerp(cp->roofw, cp->nroofw, u);
        float g = smoothstepf(0.04f, 0.3f, yt - ys);
        if (cp->arch_r > 0) for (int a = 0; a < 2; a++) {   /* the sill rises over each wheel */
            float dz = z - (a ? cp->ax1 : cp->ax0);
            if (fabsf(dz) < cp->arch_r) yb = fmaxf(yb, cp->arch_y + sqrtf(cp->arch_r * cp->arch_r - dz * dz));
        }
        /* plan-view rounding: the corners of nose and tail pull in more up high */
        float endr = fminf(u, 1 - u), pinch = 1.0f - 0.10f * (1.0f - smoothstepf(0.0f, 0.12f, endr));
        float lo = fminf(yb + 0.25f, ys - 0.1f); if (lo < yb + 0.04f) lo = yb + 0.04f;
        S[i][0] = v3(w * 0.84f, yb, z);
        S[i][1] = v3(w * 0.95f, yb + 0.07f, z);
        S[i][2] = v3(w * 0.995f, lo, z);
        S[i][3] = v3(w * 1.01f, lerpf(lo, ys, 0.5f), z);
        S[i][4] = v3(w * 0.995f * pinch, ys - 0.07f, z);
        S[i][5] = v3(w * 0.95f * pinch, ys, z);
        S[i][6] = v3(lerpf(w * 0.93f, wr * 1.05f, g * 0.55f) * pinch, ys + (yt - ys) * 0.42f, z);
        S[i][7] = v3(lerpf(w * 0.9f, wr, g) * pinch, ys + (yt - ys) * 0.8f, z);
        S[i][8] = v3(lerpf(w * 0.78f, wr * 0.88f, g) * pinch, yt - 0.035f, z);
        S[i][9] = v3(lerpf(w * 0.55f, wr * 0.62f, g) * pinch, yt - 0.01f, z);
        S[i][10] = v3(lerpf(w * 0.26f, wr * 0.3f, g) * pinch, yt, z);
        S[i][11] = v3(0, yt + 0.003f, z);
    }
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 0; i < NS; i++) for (int k = 0; k < NP - 1; k++) {
            vec3 a = S[i][k], b = S[i][k + 1], c = S[i + 1][k + 1], d = S[i + 1][k];
            a.x *= side; b.x *= side; c.x *= side; d.x *= side;
            float um = (U[i] + U[i + 1]) * 0.5f;
            int glass = 0;
            if ((k == 5 || k == 6) && um > cp->glass_side0 && um < cp->glass_side1) glass = 1;
            if (k >= 5 && ((um > cp->ws0 && um < cp->ws1) || (um > cp->rw0 && um < cp->rw1))) glass = 1;
            if ((k == 5 || k == 6) && cp->pillar && glass && !(um > cp->ws0 && um < cp->ws1)) { float q = fmodf((um - cp->glass_side0) / (cp->glass_side1 - cp->glass_side0) * 3, 1); if (q > 0.96f || q < 0.03f) glass = 0; }
            BR.m = glass ? &vm->glass : &vm->body;
            BR.layer = 0; BR.mat = glass ? M_GLASS : M_PAINT; BR.col = glass ? v3(0.02f, 0.025f, 0.03f) : paint;
            if (!glass && k == 0) { BR.col = v3(0.03f, 0.03f, 0.03f); BR.mat = M_OPAQUE; }   /* black lower valance */
            vec3 n1 = v3_norm(v3_cross(v3_sub(b, a), v3_sub(d, a)));
            if (side < 0) n1 = v3_scale(n1, -1);
            if (side > 0) { tri_n(a, b, c, n1, n1, n1, 0, 0, 1, 0, 1, 1); tri_n(a, c, d, n1, n1, n1, 0, 0, 1, 1, 0, 1); }
            else { tri_n(a, c, b, n1, n1, n1, 0, 0, 1, 1, 1, 0); tri_n(a, d, c, n1, n1, n1, 0, 0, 0, 1, 1, 1); }
        }
    }
    /* smooth the paint normals: recompute per-vertex by averaging coincident positions */
    {
        mesh *m = &vm->body;
        for (int i = 0; i < m->n; i++) { V *v = &m->v[i]; if (v->m[1] != M_PAINT) continue;
            float nx = 0, ny = 0, nz = 0;
            for (int j = 0; j < m->n; j++) { V *w = &m->v[j]; if (w->m[1] != M_PAINT) continue;
                if (fabsf(w->p[0] - v->p[0]) < 1e-4f && fabsf(w->p[1] - v->p[1]) < 1e-4f && fabsf(w->p[2] - v->p[2]) < 1e-4f) {
                    float d = w->n[0] * v->n[0] + w->n[1] * v->n[1] + w->n[2] * v->n[2];
                    if (d > 0.5f) { nx += w->n[0]; ny += w->n[1]; nz += w->n[2]; } } }
            float l = sqrtf(nx * nx + ny * ny + nz * nz); if (l > 0) { v->n[0] = nx / l; v->n[1] = ny / l; v->n[2] = nz / l; }
        }
    }
    /* end caps */
    for (int end = 0; end < 2; end++) {
        int i = end ? NS : 0; float sz = end ? 1.f : -1.f;
        BR.m = &vm->body; BR.mat = M_PAINT; BR.col = paint;
        vec3 n = v3(0, 0, sz);
        for (int side = -1; side <= 1; side += 2) for (int k = 0; k < NP - 1; k++) {
            vec3 a = S[i][k], b = S[i][k + 1]; a.x *= side; b.x *= side;
            vec3 a0 = v3(0, a.y, a.z), b0 = v3(0, b.y, b.z);
            if ((side > 0) == (end == 1)) { tri_n(a0, a, b, n, n, n, 0, 0, 1, 0, 1, 1); tri_n(a0, b, b0, n, n, n, 0, 0, 1, 1, 0, 1); }
            else { tri_n(a0, b, a, n, n, n, 0, 0, 1, 1, 1, 0); tri_n(a0, b0, b, n, n, n, 0, 0, 0, 1, 1, 1); }
        }
        /* underside */
    }
    BR.m = &vm->body; BR.mat = M_OPAQUE; BR.col = v3(0.03f, 0.03f, 0.03f);
    { float l = cp->len * 0.5f - 0.1f, w = pw_lerp(cp->wid, cp->nwid, 0.5f) * 0.88f, y = pw_lerp(cp->bot, cp->nbot, 0.5f);
      quad_uv(v3(w, y, -l), v3(-w, y, -l), v3(-w, y, l), v3(w, y, l), 0, 0, 1, 1); }
}
static void lamp_quad(vec3 c, float w, float h, vec3 n, int group, vec3 col) {
    int sm = BR.mat, sl = BR.layer; float se = BR.emis;
    BR.mat = M_LAMP; BR.layer = 0; BR.emis = group / 255.0f; BR.col = col;
    vec3 u, v; frame_of(n, &u, &v);
    if (fabsf(n.y) < 0.9f) { u = v3_norm(v3_cross(v3(0, 1, 0), n)); v = v3_cross(n, u); }
    vec3 a = v3_add(c, v3_add(v3_scale(u, -w), v3_scale(v, -h))), b = v3_add(c, v3_add(v3_scale(u, w), v3_scale(v, -h)));
    vec3 cc = v3_add(c, v3_add(v3_scale(u, w), v3_scale(v, h))), d = v3_add(c, v3_add(v3_scale(u, -w), v3_scale(v, h)));
    quad_uv(a, b, cc, d, 0, 0, 1, 1);
    BR.mat = sm; BR.layer = sl; BR.emis = se;
}
static void build_wheel(vmodel *vm, float r, float w, int style) {
    BR.m = &vm->wheel; br_reset();
    /* tyre: a torus-ish lathe around the x axis, built around y then rotated by swapping coordinates */
    mesh tmp = { 0 }; BR.m = &tmp;
    BR.layer = 0; BR.mat = M_TYRE; BR.col = v3(0.05f, 0.05f, 0.05f);
    float rim = r * 0.68f;
    float prof[] = { rim, -w * 0.5f, r * 0.94f, -w * 0.5f, r, -w * 0.35f, r, w * 0.35f, r * 0.94f, w * 0.5f, rim, w * 0.5f };
    lathe(prof, 6, 28, 1);
    /* rim face (outer, +y side here) */
    BR.mat = M_CHROME; BR.col = style == 0 ? v3(0.18f, 0.19f, 0.2f) : style == 1 ? v3(0.55f, 0.56f, 0.58f) : v3(0.75f, 0.2f, 0.15f);
    disc(v3(0, w * 0.42f, 0), v3(0, 1, 0), rim, 24);
    if (style == 0) {   /* turbine spokes in silver over the dark face */
        BR.col = v3(0.62f, 0.64f, 0.66f);
        for (int k = 0; k < 5; k++) {
            float a = TAU * k / 5, b = a + 0.38f;
            vec3 p0 = v3(cosf(a) * rim * 0.25f, w * 0.43f, sinf(a) * rim * 0.25f), p1 = v3(cosf(a + 0.25f) * rim * 0.97f, w * 0.43f, sinf(a + 0.25f) * rim * 0.97f);
            vec3 p2 = v3(cosf(b + 0.25f) * rim * 0.97f, w * 0.43f, sinf(b + 0.25f) * rim * 0.97f), p3 = v3(cosf(b) * rim * 0.25f, w * 0.43f, sinf(b) * rim * 0.25f);
            vec3 n = v3(0, 1, 0); tri_n(p0, p2, p1, n, n, n, 0, 0, 1, 1, 1, 0); tri_n(p0, p3, p2, n, n, n, 0, 0, 0, 1, 1, 1);
        }
        BR.col = v3(0.75f, 0.76f, 0.78f); disc(v3(0, w * 0.44f, 0), v3(0, 1, 0), rim * 0.22f, 12);
    }
    disc(v3(0, -w * 0.42f, 0), v3(0, -1, 0), rim, 16);
    /* rotate: lathe axis y -> wheel axle x */
    for (int i = 0; i < tmp.n; i++) {
        V v = tmp.v[i]; float px = v.p[0], py = v.p[1], pz = v.p[2], nx = v.n[0], ny = v.n[1], nz = v.n[2];
        v.p[0] = py; v.p[1] = px; v.p[2] = pz; v.n[0] = ny; v.n[1] = nx; v.n[2] = nz;
        BR.m = &vm->wheel; mpush(&vm->wheel, &v);
    }
    free(tmp.v); free(tmp.d);
    /* faces wound for +x outward; the -x wheels are mirrored by their model matrix and drawn without culling */
}

static void build_modelx(void) {
    vmodel *vm = &VM[VT_MODELX];
    vm->len = 5.06f; vm->wid = 2.0f; vm->hgt = 1.68f; vm->wheelbase = 2.97f; vm->track = 1.68f; vm->wheel_r = 0.39f;
    vm->front_axle = 1.47f; vm->rear_axle = -1.50f; vm->paint = rgb(150, 8, 12);
    static const float top[] = { 0.0f, 0.98f, 0.03f, 1.12f, 0.08f, 1.30f, 0.16f, 1.52f, 0.28f, 1.655f, 0.42f, 1.68f, 0.52f, 1.64f, 0.6f, 1.48f, 0.66f, 1.26f, 0.71f, 1.04f, 0.76f, 0.99f, 0.86f, 0.93f, 0.95f, 0.83f, 1.0f, 0.66f };
    static const float belt[] = { 0.0f, 0.96f, 0.06f, 1.02f, 0.3f, 1.04f, 0.6f, 1.02f, 0.7f, 0.99f, 0.76f, 0.97f, 0.86f, 0.9f, 0.95f, 0.8f, 1.0f, 0.64f };
    static const float bot[] = { 0.0f, 0.42f, 0.07f, 0.27f, 0.93f, 0.27f, 1.0f, 0.36f };
    static const float wid[] = { 0.0f, 0.64f, 0.03f, 0.86f, 0.1f, 0.98f, 0.18f, 1.0f, 0.84f, 1.0f, 0.95f, 0.9f, 1.0f, 0.62f };
    static const float roofw[] = { 0.0f, 0.62f, 0.12f, 0.76f, 0.5f, 0.8f, 0.68f, 0.84f, 0.78f, 0.8f, 1.0f, 0.6f };
    carprof cp = { top, belt, bot, wid, roofw, 14, 9, 4, 7, 6, vm->len, 0.14f, 0.69f, 0.47f, 0.715f, 0.05f, 0.2f, 1,
                   vm->rear_axle, vm->front_axle, vm->wheel_r + 0.07f, vm->wheel_r };
    loft_body(vm, &cp, vm->paint);
    /* wheel-well housings: black half-tubes over each axle, seen through the arches */
    BR.m = &vm->body; BR.mat = M_OPAQUE; BR.layer = 0; BR.col = v3(0.02f, 0.02f, 0.02f);
    for (int ax = 0; ax < 2; ax++) {
        float zc = ax ? vm->front_axle : vm->rear_axle, yc = vm->wheel_r, R0 = cp.arch_r;
        float xw = pw_lerp(wid, 7, zc / vm->len + 0.5f) * 0.99f;
        for (int k = 0; k < 16; k++) {
            float a0 = PI * k / 16, a1 = PI * (k + 1) / 16;
            vec3 p0 = v3(-xw, yc + sinf(a0) * R0, zc + cosf(a0) * R0), p1 = v3(xw, yc + sinf(a0) * R0, zc + cosf(a0) * R0);
            vec3 p2 = v3(xw, yc + sinf(a1) * R0, zc + cosf(a1) * R0), p3 = v3(-xw, yc + sinf(a1) * R0, zc + cosf(a1) * R0);
            vec3 n0 = v3(0, -sinf(a0), -cosf(a0)), n1 = v3(0, -sinf(a1), -cosf(a1));
            tri_n(p0, p1, p2, n0, n0, n1, 0, 0, 1, 0, 1, 1); tri_n(p0, p2, p3, n0, n1, n1, 0, 0, 1, 1, 0, 1);
            tri_n(p0, p2, p1, n0, n1, n0, 0, 0, 1, 1, 1, 0); tri_n(p0, p3, p2, n0, n1, n1, 0, 0, 0, 1, 1, 1);
        }
    }
    BR.m = &vm->body; br_reset();
    /* falcon-wing seams along the roof, and the door cut lines */
    BR.mat = M_OPAQUE; BR.layer = 0; BR.col = v3(0.04f, 0.01f, 0.01f);
    for (int s = -1; s <= 1; s += 2) {
        float x = s * 0.06f;
        for (int k = 0; k < 10; k++) {
            float u0 = 0.21f + k * 0.026f, u1 = u0 + 0.026f, z0 = (u0 - 0.5f) * vm->len, z1 = (u1 - 0.5f) * vm->len;
            float y0 = pw_lerp(top, 14, u0) + 0.012f, y1 = pw_lerp(top, 14, u1) + 0.012f;
            quad_uv(v3(x - 0.008f, y0, z0), v3(x + 0.008f, y0, z0), v3(x + 0.008f, y1, z1), v3(x - 0.008f, y1, z1), 0, 0, 1, 1);
        }
    }
    /* black wheel-arch liners, so the body reads as a tall crossover sitting over big wheels */
    BR.m = &vm->body; BR.mat = M_OPAQUE; BR.layer = 0; BR.col = v3(0.025f, 0.025f, 0.025f);
    for (int ax = 0; ax < 2; ax++) for (int s = -1; s <= 1; s += 2) {
        float zc = ax ? vm->front_axle : vm->rear_axle, yc = vm->wheel_r;
        float uu = zc / vm->len + 0.5f, x = s * (pw_lerp(wid, 7, uu) * 1.012f + 0.006f);
        float r0 = vm->wheel_r + 0.07f, r1 = vm->wheel_r + 0.12f;
        for (int k = 0; k < 14; k++) {
            float a0 = 0.02f + (PI - 0.04f) * k / 14, a1 = 0.02f + (PI - 0.04f) * (k + 1) / 14;
            vec3 p0 = v3(x, yc + sinf(a0) * r0, zc + cosf(a0) * r0), p1 = v3(x, yc + sinf(a0) * r1, zc + cosf(a0) * r1);
            vec3 p2 = v3(x, yc + sinf(a1) * r1, zc + cosf(a1) * r1), p3 = v3(x, yc + sinf(a1) * r0, zc + cosf(a1) * r0);
            vec3 n = v3((float)s, 0, 0);
            if (s > 0) { tri_n(p0, p2, p1, n, n, n, 0, 0, 1, 1, 1, 0); tri_n(p0, p3, p2, n, n, n, 0, 0, 0, 1, 1, 1); }
            else { tri_n(p0, p1, p2, n, n, n, 0, 0, 1, 0, 1, 1); tri_n(p0, p2, p3, n, n, n, 0, 0, 1, 1, 0, 1); }
        }
    }
    /* chrome window surround along the belt */
    BR.mat = M_CHROME; BR.col = v3(0.5f, 0.52f, 0.55f);
    for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 16; k++) {
        float u0 = 0.14f + (0.69f - 0.14f) * k / 16, u1 = 0.14f + (0.69f - 0.14f) * (k + 1) / 16;
        float z0 = (u0 - 0.5f) * vm->len, z1 = (u1 - 0.5f) * vm->len;
        float y0 = pw_lerp(belt, 9, u0), y1 = pw_lerp(belt, 9, u1), x0 = s * (pw_lerp(wid, 7, u0) * 0.952f + 0.004f), x1 = s * (pw_lerp(wid, 7, u1) * 0.952f + 0.004f);
        vec3 n = v3((float)s, 0.3f, 0);
        vec3 a = v3(x0, y0 - 0.012f, z0), b = v3(x1, y1 - 0.012f, z1), c = v3(x1, y1 + 0.012f, z1), d = v3(x0, y0 + 0.012f, z0);
        if (s > 0) { tri_n(a, c, b, n, n, n, 0, 0, 1, 1, 1, 0); tri_n(a, d, c, n, n, n, 0, 0, 0, 1, 1, 1); }
        else { tri_n(a, b, c, n, n, n, 0, 0, 1, 0, 1, 1); tri_n(a, c, d, n, n, n, 0, 0, 1, 1, 0, 1); }
    }
    /* lamps: slim headlights, a red tail-light bar, brake, reverse, indicators */
    float fz = vm->len * 0.5f;
    for (int s = -1; s <= 1; s += 2) {
        lamp_quad(v3(s * 0.68f, 0.76f, fz - 0.07f), 0.17f, 0.045f, v3_norm(v3(s * 0.5f, 0.15f, 1)), LAMP_HEAD, v3(1, 1, 1));
        lamp_quad(v3(s * 0.66f, 0.70f, fz - 0.09f), 0.14f, 0.012f, v3_norm(v3(s * 0.5f, 0.1f, 1)), LAMP_DRL, v3(1, 1, 1));
        lamp_quad(v3(s * 0.84f, 0.73f, fz - 0.2f), 0.05f, 0.02f, v3_norm(v3(s, 0, 0.6f)), LAMP_IND, v3(1, 0.6f, 0.1f));
        lamp_quad(v3(s * 0.66f, 1.0f, -fz + 0.02f), 0.2f, 0.035f, v3_norm(v3(s * 0.4f, 0.1f, -1)), LAMP_TAIL, v3(1, 0.05f, 0.03f));
        lamp_quad(v3(s * 0.62f, 0.93f, -fz + 0.03f), 0.12f, 0.02f, v3_norm(v3(s * 0.3f, 0, -1)), LAMP_BRAKE, v3(1, 0.02f, 0.02f));
        lamp_quad(v3(s * 0.45f, 0.55f, -fz + 0.08f), 0.07f, 0.02f, v3(0, 0, -1), LAMP_REV, v3(1, 1, 1));
        lamp_quad(v3(s * 0.84f, 0.98f, -fz + 0.16f), 0.05f, 0.02f, v3_norm(v3(s, 0, -0.6f)), LAMP_IND, v3(1, 0.6f, 0.1f));
    }
    /* mirrors */
    BR.m = &vm->body; BR.mat = M_PAINT; BR.col = vm->paint;
    for (int s = -1; s <= 1; s += 2) {
        br_place(s * 1.02f, 1.08f, 0.62f, 0, 1);
        blob(v3(s * 0.06f, 0, 0), 0.1f, 0.075f, 0.12f, 6, 8, 0, 3);
        BR.mat = M_OPAQUE; BR.col = v3(0.02f, 0.02f, 0.02f);
        box(v3(-0.05f, -0.03f, -0.03f), v3(0.05f, 0.02f, 0.03f));
        BR.mat = M_PAINT; BR.col = vm->paint;
        br_reset();
    }
    /* interior: dashboard, the big centre screen, steering wheel (right-hand drive), seats */
    BR.m = &vm->inner; br_reset(); BR.layer = 0; BR.mat = M_OPAQUE;
    BR.col = v3(0.05f, 0.05f, 0.055f);
    box(v3(-0.92f, 0.62f, 0.55f), v3(0.92f, 0.98f, 1.05f));                 /* dash */
    BR.col = v3(0.75f, 0.7f, 0.62f); box(v3(-0.9f, 0.88f, 0.55f), v3(0.9f, 0.93f, 0.7f));   /* wood/cream trim strip */
    BR.col = v3(0.05f, 0.05f, 0.055f);
    box(v3(-0.18f, 0.35f, -0.2f), v3(0.18f, 0.62f, 0.75f));                 /* console */
    {   /* the big centre touchscreen, showing a map of the lanes: dark base, fields, a winding road and the car's arrow */
        vec3 n = v3_norm(v3(0, 0.15f, -1)), c = v3(0.0f, 1.1f, 0.53f);
        vec3 ux = v3(1, 0, 0), uy = v3_norm(v3_cross(n, ux)); if (uy.y < 0) uy = v3_scale(uy, -1);
        lamp_quad(c, 0.13f, 0.165f, n, 0, v3(0.02f, 0.02f, 0.02f));   /* bezel */
        lamp_quad(v3_add(c, v3_scale(n, 0.004f)), 0.115f, 0.15f, n, LAMP_SCREEN, v3(0.16f, 0.2f, 0.18f));
        for (int k = 0; k < 6; k++) {   /* field patches */
            uint32_t h = ihash(k, 77, 3);
            float fx = ((h & 255) / 255.f - 0.5f) * 0.16f, fy = (((h >> 8) & 255) / 255.f - 0.5f) * 0.22f;
            vec3 col = (k & 1) ? v3(0.22f, 0.34f, 0.16f) : v3(0.36f, 0.38f, 0.2f);
            lamp_quad(v3_add(v3_add(c, v3_scale(n, 0.007f)), v3_add(v3_scale(ux, fx), v3_scale(uy, fy))), 0.025f + (h >> 24) / 255.f * 0.02f, 0.03f, n, LAMP_SCREEN, col);
        }
        for (int k = 0; k < 12; k++) {   /* the lane */
            float t0 = k / 12.f - 0.5f, t1 = (k + 1) / 12.f - 0.5f;
            vec3 p0 = v3_add(v3_scale(ux, sinf(t0 * 5) * 0.04f), v3_scale(uy, t0 * 0.28f)), p1 = v3_add(v3_scale(ux, sinf(t1 * 5) * 0.04f), v3_scale(uy, t1 * 0.28f));
            vec3 m = v3_add(c, v3_add(v3_scale(n, 0.010f), v3_scale(v3_add(p0, p1), 0.5f)));
            lamp_quad(m, 0.006f, v3_len(v3_sub(p1, p0)) * 0.55f, n, LAMP_SCREEN, v3(0.9f, 0.88f, 0.8f));
        }
        lamp_quad(v3_add(c, v3_scale(n, 0.013f)), 0.01f, 0.01f, n, LAMP_SCREEN, v3(0.2f, 0.5f, 1.0f));
        lamp_quad(v3_add(v3_add(c, v3_scale(n, 0.010f)), v3_scale(uy, 0.13f)), 0.115f, 0.018f, n, LAMP_SCREEN, v3(0.08f, 0.08f, 0.09f));   /* status bar */
        /* the instrument display behind the wheel */
        BR.mat = M_OPAQUE; BR.col = v3(0.01f, 0.01f, 0.012f);
        box(v3(-0.56f, 0.95f, 0.6f), v3(-0.24f, 1.07f, 0.66f));
        lamp_quad(v3(-0.4f, 1.01f, 0.595f), 0.14f, 0.05f, v3_norm(v3(0, 0.25f, -1)), LAMP_SCREEN, v3(0.12f, 0.13f, 0.15f));
        lamp_quad(v3(-0.46f, 1.01f, 0.59f), 0.03f, 0.025f, v3_norm(v3(0, 0.25f, -1)), LAMP_SCREEN, v3(0.85f, 0.86f, 0.9f));
        /* rear-view mirror */
        BR.col = v3(0.02f, 0.02f, 0.02f); box(v3(-0.13f, 1.44f, 0.12f), v3(0.13f, 1.52f, 0.16f));
        BR.col = v3(0.25f, 0.27f, 0.3f); BR.mat = M_CHROME; box(v3(-0.12f, 1.45f, 0.115f), v3(0.12f, 1.51f, 0.12f));
        BR.mat = M_OPAQUE;
    }
    /* seats */
    for (int s = -1; s <= 1; s += 2) {
        BR.col = v3(0.12f, 0.11f, 0.1f);
        box(v3(s * 0.4f - 0.27f, 0.35f, -0.35f), v3(s * 0.4f + 0.27f, 0.55f, 0.15f));
        box(v3(s * 0.4f - 0.26f, 0.5f, -0.45f), v3(s * 0.4f + 0.26f, 1.25f, -0.32f));
        box(v3(s * 0.4f - 0.12f, 1.25f, -0.45f), v3(s * 0.4f + 0.12f, 1.42f, -0.36f));
    }
    /* rear seats */
    BR.col = v3(0.11f, 0.1f, 0.095f); box(v3(-0.8f, 0.45f, -1.0f), v3(0.8f, 1.15f, -0.62f));
    /* door cards */
    BR.col = v3(0.08f, 0.08f, 0.08f);
    for (int s = -1; s <= 1; s += 2) box(v3(s * 0.9f - 0.02f, 0.5f, -1.0f), v3(s * 0.9f + 0.02f, 0.98f, 0.95f));
    /* steering wheel on the right (-x) */
    BR.col = v3(0.04f, 0.04f, 0.04f);
    { vec3 c = v3(-0.4f, 1.0f, 0.42f); vec3 ax = v3_norm(v3(0, 0.42f, -1));
      vec3 u, w; frame_of(ax, &u, &w);
      for (int k = 0; k < 20; k++) { float a0 = TAU * k / 20, a1 = TAU * (k + 1) / 20;
        vec3 p0 = v3_add(c, v3_add(v3_scale(u, cosf(a0) * 0.19f), v3_scale(w, sinf(a0) * 0.19f))), p1 = v3_add(c, v3_add(v3_scale(u, cosf(a1) * 0.19f), v3_scale(w, sinf(a1) * 0.19f)));
        tube(p0, p1, 0.02f, 0.02f, 5, 1); }
      tube(v3_add(c, v3_scale(u, -0.18f)), v3_add(c, v3_scale(u, 0.18f)), 0.018f, 0.018f, 5, 1);
      tube(c, v3_add(c, v3_scale(ax, -0.3f)), 0.03f, 0.04f, 6, 1); }
    /* wipers: one blade mesh, pivot at origin, lying along +x */
    BR.m = &vm->wiper; br_reset(); BR.mat = M_OPAQUE; BR.col = v3(0.02f, 0.02f, 0.02f);
    box(v3(0, -0.01f, -0.012f), v3(0.62f, 0.012f, 0.012f));
    box(v3(0.05f, -0.015f, -0.02f), v3(0.65f, 0.0f, 0.02f));
    build_wheel(vm, vm->wheel_r, 0.26f, 0);
}
static void build_hatch(void) {
    vmodel *vm = &VM[VT_HATCH];
    vm->len = 4.1f; vm->wid = 1.75f; vm->hgt = 1.48f; vm->track = 1.5f; vm->wheel_r = 0.31f; vm->front_axle = 1.3f; vm->rear_axle = -1.25f;
    vm->paint = v3(0.5f, 0.5f, 0.5f);
    static const float top[] = { 0.0f, 1.0f, 0.04f, 1.3f, 0.12f, 1.44f, 0.5f, 1.48f, 0.6f, 1.38f, 0.72f, 1.0f, 0.85f, 0.92f, 1.0f, 0.7f };
    static const float belt[] = { 0.0f, 0.95f, 0.2f, 0.98f, 0.7f, 0.94f, 0.85f, 0.86f, 1.0f, 0.66f };
    static const float bot[] = { 0.0f, 0.36f, 0.08f, 0.22f, 0.92f, 0.22f, 1.0f, 0.32f };
    static const float wid[] = { 0.0f, 0.8f, 0.06f, 0.87f, 0.85f, 0.875f, 1.0f, 0.75f };
    static const float roofw[] = { 0.0f, 0.62f, 0.2f, 0.72f, 0.6f, 0.74f, 1.0f, 0.6f };
    carprof cp = { top, belt, bot, wid, roofw, 8, 5, 4, 4, 4, vm->len, 0.08f, 0.7f, 0.6f, 0.73f, 0.03f, 0.1f, 1 };
    loft_body(vm, &cp, vm->paint);
    BR.m = &vm->body; float fz = vm->len * 0.5f;
    for (int s = -1; s <= 1; s += 2) {
        lamp_quad(v3(s * 0.6f, 0.8f, fz - 0.05f), 0.15f, 0.06f, v3_norm(v3(s * 0.4f, 0.1f, 1)), LAMP_HEAD, v3(1, 1, 1));
        lamp_quad(v3(s * 0.66f, 0.95f, -fz + 0.02f), 0.1f, 0.07f, v3_norm(v3(s * 0.3f, 0, -1)), LAMP_TAIL, v3(1, 0.05f, 0.03f));
    }
    build_wheel(vm, vm->wheel_r, 0.2f, 1);
}
static void boxv(vec3 a, vec3 b, vec3 col, int mat) { BR.col = col; BR.mat = mat; BR.layer = 0; box(a, b); }
static void build_van(void) {
    vmodel *vm = &VM[VT_VAN];
    vm->len = 5.3f; vm->wid = 2.0f; vm->hgt = 2.3f; vm->track = 1.7f; vm->wheel_r = 0.35f; vm->front_axle = 1.65f; vm->rear_axle = -1.6f;
    vm->paint = v3(0.92f, 0.92f, 0.9f);
    BR.m = &vm->body; br_reset(); BR.uvs = 1;
    vec3 P = vm->paint;
    boxv(v3(-0.98f, 0.35f, -2.65f), v3(0.98f, 2.3f, 1.0f), P, M_PAINT);     /* load box */
    boxv(v3(-0.96f, 0.35f, 1.0f), v3(0.96f, 1.1f, 2.6f), P, M_PAINT);       /* bonnet */
    /* raked cab: windscreen */
    BR.m = &vm->glass; BR.mat = M_GLASS; BR.col = v3(0.02f, 0.025f, 0.03f);
    quad_uv(v3(0.9f, 1.15f, 2.0f), v3(-0.9f, 1.15f, 2.0f), v3(-0.9f, 2.15f, 1.02f), v3(0.9f, 2.15f, 1.02f), 0, 0, 1, 1);
    for (int s = -1; s <= 1; s += 2) { float x = s * 0.985f; if (s > 0) quad_uv(v3(x, 1.2f, 0.3f), v3(x, 1.2f, 1.6f), v3(x, 1.95f, 1.1f), v3(x, 1.95f, 0.3f), 0, 0, 1, 1);
        else quad_uv(v3(x, 1.2f, 1.6f), v3(x, 1.2f, 0.3f), v3(x, 1.95f, 0.3f), v3(x, 1.95f, 1.1f), 0, 0, 1, 1); }
    BR.m = &vm->body;
    /* cab roof wedge in paint */
    BR.mat = M_PAINT; BR.col = P;
    quad_uv(v3(0.96f, 1.1f, 2.6f), v3(-0.96f, 1.1f, 2.6f), v3(-0.96f, 1.15f, 2.0f), v3(0.96f, 1.15f, 2.0f), 0, 0, 1, 1);
    for (int s = -1; s <= 1; s += 2) { float x = s * 0.97f;
        if (s > 0) quad_uv(v3(x, 1.1f, 1.0f), v3(x, 1.1f, 2.6f), v3(x, 1.15f, 2.0f), v3(x, 2.2f, 1.0f), 0, 0, 1, 1);
        else quad_uv(v3(x, 1.1f, 2.6f), v3(x, 1.1f, 1.0f), v3(x, 2.2f, 1.0f), v3(x, 1.15f, 2.0f), 0, 0, 1, 1); }
    boxv(v3(-1.0f, 0.3f, 2.5f), v3(1.0f, 0.62f, 2.68f), v3(0.15f, 0.15f, 0.16f), M_OPAQUE);   /* bumper */
    boxv(v3(-0.55f, 0.65f, 2.58f), v3(0.55f, 0.95f, 2.62f), v3(0.08f, 0.08f, 0.09f), M_OPAQUE);  /* grille */
    boxv(v3(-1.0f, 0.3f, -2.72f), v3(1.0f, 0.55f, -2.6f), v3(0.15f, 0.15f, 0.16f), M_OPAQUE);
    float fz = 2.62f;
    for (int s = -1; s <= 1; s += 2) {
        lamp_quad(v3(s * 0.75f, 0.92f, fz), 0.16f, 0.08f, v3(0, 0, 1), LAMP_HEAD, v3(1, 1, 1));
        lamp_quad(v3(s * 0.88f, 0.9f, -2.67f), 0.07f, 0.18f, v3(0, 0, -1), LAMP_TAIL, v3(1, 0.05f, 0.03f));
    }
    build_wheel(vm, vm->wheel_r, 0.22f, 1);
}
static void build_tractor(void) {
    vmodel *vm = &VM[VT_TRACTOR];
    vm->len = 4.4f; vm->wid = 2.3f; vm->hgt = 3.0f; vm->track = 1.9f; vm->wheel_r = 0.5f; vm->rear_wheel_r = 0.85f; vm->front_axle = 1.3f; vm->rear_axle = -0.95f;
    vm->paint = rgb(46, 110, 50);
    BR.m = &vm->body; br_reset();
    vec3 P = vm->paint, Y = rgb(220, 190, 40);
    boxv(v3(-0.45f, 0.8f, -0.4f), v3(0.45f, 1.65f, 2.1f), P, M_PAINT);              /* bonnet */
    boxv(v3(-0.5f, 0.55f, -1.2f), v3(0.5f, 1.1f, 0.3f), v3(0.15f, 0.15f, 0.15f), M_OPAQUE);   /* chassis */
    boxv(v3(-0.42f, 0.95f, 2.1f), v3(0.42f, 1.55f, 2.2f), v3(0.1f, 0.1f, 0.1f), M_OPAQUE);   /* grille */
    /* cab frame + glass */
    boxv(v3(-0.75f, 1.1f, -1.35f), v3(0.75f, 1.25f, 0.2f), P, M_PAINT);              /* cab floor/fenders */
    for (int s = -1; s <= 1; s += 2) for (int f = 0; f < 2; f++) { float z = f ? 0.15f : -1.3f; boxv(v3(s * 0.72f - 0.04f, 1.2f, z - 0.04f), v3(s * 0.72f + 0.04f, 2.85f, z + 0.04f), v3(0.08f, 0.08f, 0.08f), M_OPAQUE); }
    boxv(v3(-0.8f, 2.82f, -1.4f), v3(0.8f, 2.98f, 0.25f), P, M_PAINT);              /* roof */
    BR.m = &vm->glass; BR.mat = M_GLASS; BR.col = v3(0.03f, 0.04f, 0.04f);
    quad_uv(v3(0.72f, 1.25f, 0.18f), v3(-0.72f, 1.25f, 0.18f), v3(-0.72f, 2.82f, 0.18f), v3(0.72f, 2.82f, 0.18f), 0, 0, 1, 1);
    quad_uv(v3(-0.72f, 1.25f, -1.33f), v3(0.72f, 1.25f, -1.33f), v3(0.72f, 2.82f, -1.33f), v3(-0.72f, 2.82f, -1.33f), 0, 0, 1, 1);
    for (int s = -1; s <= 1; s += 2) { float x = s * 0.73f;
        if (s > 0) quad_uv(v3(x, 1.25f, -1.3f), v3(x, 1.25f, 0.15f), v3(x, 2.82f, 0.15f), v3(x, 2.82f, -1.3f), 0, 0, 1, 1);
        else quad_uv(v3(x, 1.25f, 0.15f), v3(x, 1.25f, -1.3f), v3(x, 2.82f, -1.3f), v3(x, 2.82f, 0.15f), 0, 0, 1, 1); }
    BR.m = &vm->body;
    /* mudguards over the big rear wheels, exhaust stack */
    for (int s = -1; s <= 1; s += 2) boxv(v3(s * 0.75f, 1.75f, -1.75f), v3(s * 1.2f, 1.85f, -0.15f), P, M_PAINT);
    BR.col = v3(0.1f, 0.1f, 0.1f); BR.mat = M_OPAQUE; tube(v3(0.3f, 1.6f, 1.6f), v3(0.3f, 3.1f, 1.6f), 0.05f, 0.05f, 6, 1);
    boxv(v3(-0.3f, 0.45f, -1.7f), v3(0.3f, 0.75f, -1.2f), Y, M_PAINT);               /* hitch */
    for (int s = -1; s <= 1; s += 2) {
        lamp_quad(v3(s * 0.3f, 1.3f, 2.21f), 0.08f, 0.06f, v3(0, 0, 1), LAMP_HEAD, v3(1, 1, 1));
        lamp_quad(v3(s * 0.65f, 2.75f, 0.27f), 0.07f, 0.05f, v3(0, 0, 1), LAMP_HEAD, v3(1, 1, 1));
        lamp_quad(v3(s * 1.1f, 1.6f, -1.77f), 0.05f, 0.05f, v3(0, 0, -1), LAMP_TAIL, v3(1, 0.05f, 0.03f));
    }
    lamp_quad(v3(0, 3.0f, -0.5f), 0.08f, 0.08f, v3(0, 1, 0), LAMP_IND, v3(1, 0.6f, 0.1f));   /* amber beacon */
    build_wheel(vm, vm->wheel_r, 0.32f, 2);
}
static void build_4x4(void) {
    vmodel *vm = &VM[VT_4X4];
    vm->len = 4.5f; vm->wid = 1.9f; vm->hgt = 2.0f; vm->track = 1.55f; vm->wheel_r = 0.4f; vm->front_axle = 1.35f; vm->rear_axle = -1.2f;
    vm->paint = rgb(40, 66, 50);
    BR.m = &vm->body; br_reset();
    vec3 P = vm->paint;
    boxv(v3(-0.92f, 0.5f, -2.1f), v3(0.92f, 1.25f, 2.15f), P, M_PAINT);
    boxv(v3(-0.88f, 1.25f, -2.05f), v3(0.88f, 1.95f, 0.65f), v3(0.92f, 0.92f, 0.88f), M_PAINT);   /* white roof section */
    BR.m = &vm->glass; BR.mat = M_GLASS; BR.col = v3(0.02f, 0.025f, 0.03f);
    quad_uv(v3(0.86f, 1.28f, 0.7f), v3(-0.86f, 1.28f, 0.7f), v3(-0.86f, 1.9f, 0.6f), v3(0.86f, 1.9f, 0.6f), 0, 0, 1, 1);
    for (int s = -1; s <= 1; s += 2) { float x = s * 0.89f;
        if (s > 0) quad_uv(v3(x, 1.32f, -1.9f), v3(x, 1.32f, 0.55f), v3(x, 1.85f, 0.55f), v3(x, 1.85f, -1.9f), 0, 0, 1, 1);
        else quad_uv(v3(x, 1.32f, 0.55f), v3(x, 1.32f, -1.9f), v3(x, 1.85f, -1.9f), v3(x, 1.85f, 0.55f), 0, 0, 1, 1); }
    BR.m = &vm->body;
    boxv(v3(-0.95f, 0.4f, 2.1f), v3(0.95f, 0.6f, 2.3f), v3(0.08f, 0.08f, 0.08f), M_OPAQUE);
    boxv(v3(-0.5f, 0.75f, 2.15f), v3(0.5f, 1.15f, 2.18f), v3(0.1f, 0.1f, 0.1f), M_OPAQUE);
    BR.col = v3(0.08f, 0.08f, 0.08f); BR.mat = M_OPAQUE; tube(v3(0, 0.9f, -2.1f), v3(0, 0.9f, -2.35f), 0.38f, 0.38f, 10, 1);   /* spare wheel */
    for (int s = -1; s <= 1; s += 2) {
        lamp_quad(v3(s * 0.7f, 0.95f, 2.19f), 0.1f, 0.1f, v3(0, 0, 1), LAMP_HEAD, v3(1, 1, 1));
        lamp_quad(v3(s * 0.85f, 0.95f, -2.11f), 0.05f, 0.12f, v3(0, 0, -1), LAMP_TAIL, v3(1, 0.05f, 0.03f));
    }
    build_wheel(vm, vm->wheel_r, 0.26f, 1);
}
static void build_models(void) {
    for (int t = 0; t < NTT; t++) build_tree(t);
    build_modelx(); build_hatch(); build_van(); build_tractor(); build_4x4();
}
