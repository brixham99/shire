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
        vec3 p = v3(c.x + d.x * rx * 1.12f, c.y + d.y * ry * 1.12f, c.z + d.z * rz * 1.12f);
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
    case T_OAK:   P = (typeof(P)){ 2.6f, 0.62f, 7.6f, 6.4f, 4.2f, 2.4f, 18, rgb(66, 90, 36), rgb(104, 96, 84), 0, 0.0f }; break;
    case T_OAK2:  P = (typeof(P)){ 3.0f, 0.5f, 7.4f, 5.2f, 3.9f, 2.2f, 16, rgb(62, 86, 34), rgb(98, 92, 82), 0, 0.0f }; break;
    case T_ASH:   P = (typeof(P)){ 4.2f, 0.4f, 10.2f, 4.3f, 5.4f, 1.9f, 17, rgb(92, 116, 52), rgb(146, 144, 132), 1, 0.0f }; break;
    case T_BEECH: P = (typeof(P)){ 3.2f, 0.48f, 9.2f, 5.6f, 5.0f, 2.3f, 17, rgb(70, 98, 36), rgb(150, 150, 146), 2, 0.0f }; break;
    case T_WILLOW:P = (typeof(P)){ 2.0f, 0.5f, 5.6f, 4.6f, 3.0f, 2.1f, 16, rgb(118, 136, 84), rgb(108, 98, 84), 3, 1.0f }; break;
    default:      P = (typeof(P)){ 2.4f, 0.26f, 4.9f, 2.7f, 2.1f, 1.35f, 14, rgb(70, 90, 40), rgb(92, 82, 70), 0, 0.0f }; break;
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
            int la = lod == 0 ? 9 : 6, lo = lod == 0 ? 14 : 8;
            float ry = P.droop > 0 ? r * 1.2f : r * 0.85f;
            vec3 c = cc[k]; if (P.droop > 0) c.y -= r * 0.25f;
            blob(c, r, ry, r, la, lo, 0.3f, seed + k);
            cc[k] = c;
        }
        /* smooth foliage normals toward outward crown shell so canopies read as soft leafy domes, not faceted polygons */
        for (int i = 0; i < m->n; i++) {
            V *v = &m->v[i]; if (v->m[1] != M_FOLIAGE) continue;
            vec3 rad = v3_norm(v3((v->p[0]) / P.rx, (v->p[1] - P.cy) / P.ry + 0.25f, (v->p[2]) / P.rx));
            vec3 fn = v3_norm(v3(v->n[0] * 0.28f + rad.x * 0.72f, v->n[1] * 0.28f + rad.y * 0.72f, v->n[2] * 0.28f + rad.z * 0.72f));
            v->n[0] = fn.x; v->n[1] = fn.y; v->n[2] = fn.z;
        }
        /* the solid part is drawn back-face culled; the leaf cards after it, two-sided */
        TT[type].cut[lod] = m->n;
        if (lod < 2) for (int k = 0; k < P.clumps; k++) {
            if (lod == 1 && (k % 2)) continue;
            float r = cr[k];
            float ry = P.droop > 0 ? r * 1.2f : r * 0.85f;
            if (lod == 0) canopy_cards(cc[k], r * 1.18f, ry * 1.18f, r * 1.18f, type == T_THORN ? 28 : 46, P.tile, type == T_THORN ? 1.25f : 1.85f, P.leaf, seed * 31 + k);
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
    int pano_roof;                                        /* 1: Model X panoramic windscreen + full glass roof */
} carprof;

/* mount a UK number plate quad: band 0=ModelX white front, 1=ModelX yellow rear, 2=traffic white, 3=traffic yellow */
static void plate_quad(vec3 c, float hw, float hh, vec3 n, int band) {
    int sm = BR.mat, sl = BR.layer; vec3 sc = BR.col;
    /* thin black plate backing frame */
    BR.mat = M_OPAQUE; BR.layer = 0; BR.col = v3(0.03f, 0.03f, 0.03f);
    vec3 right = n.z >= 0 ? v3(1, 0, 0) : v3(-1, 0, 0);
    vec3 up = v3(0, 1, 0);
    vec3 back = v3_sub(c, v3_scale(n, 0.008f));
    float fw = hw + 0.012f, fh = hh + 0.010f;
    vec3 ba = v3_add(back, v3_add(v3_scale(right, -fw), v3_scale(up, -fh)));
    vec3 bb = v3_add(back, v3_add(v3_scale(right,  fw), v3_scale(up, -fh)));
    vec3 bc = v3_add(back, v3_add(v3_scale(right,  fw), v3_scale(up,  fh)));
    vec3 bd = v3_add(back, v3_add(v3_scale(right, -fw), v3_scale(up,  fh)));
    tri_n(ba, bb, bc, n, n, n, 0, 0, 1, 0, 1, 1); tri_n(ba, bc, bd, n, n, n, 0, 0, 1, 1, 0, 1);
    /* crisp UV-mapped UK plate face (u=0 on viewer's left, v=band*0.25 at top) */
    BR.mat = M_OPAQUE; BR.layer = L_PLATE; BR.col = v3(1.0f, 1.0f, 1.0f);
    float vtop = band * 0.25f + 0.004f, vbot = (band + 1) * 0.25f - 0.004f;
    vec3 a = v3_add(c, v3_add(v3_scale(right, -hw), v3_scale(up, -hh)));
    vec3 b = v3_add(c, v3_add(v3_scale(right,  hw), v3_scale(up, -hh)));
    vec3 cc = v3_add(c, v3_add(v3_scale(right,  hw), v3_scale(up,  hh)));
    vec3 d = v3_add(c, v3_add(v3_scale(right, -hw), v3_scale(up,  hh)));
    tri_n(a, b, cc, n, n, n, 0.004f, vbot, 0.996f, vbot, 0.996f, vtop);
    tri_n(a, cc, d, n, n, n, 0.004f, vbot, 0.996f, vtop, 0.004f, vtop);
    BR.mat = sm; BR.layer = sl; BR.col = sc;
}

static vec3 cr_eval(vec3 p0, vec3 p1, vec3 p2, vec3 p3, float t) {
    float t2 = t * t, t3 = t2 * t;
    return v3(
        0.5f * ((2*p1.x) + (-p0.x + p2.x)*t + (2*p0.x - 5*p1.x + 4*p2.x - p3.x)*t2 + (-p0.x + 3*p1.x - 3*p2.x + p3.x)*t3),
        0.5f * ((2*p1.y) + (-p0.y + p2.y)*t + (2*p0.y - 5*p1.y + 4*p2.y - p3.y)*t2 + (-p0.y + 3*p1.y - 3*p2.y + p3.y)*t3),
        0.5f * ((2*p1.z) + (-p0.z + p2.z)*t + (2*p0.z - 5*p1.z + 4*p2.z - p3.z)*t2 + (-p0.z + 3*p1.z - 3*p2.z + p3.z)*t3));
}
static vec3 sec_pt(const vec3 *S, int k, float t, int np) {
    int k0 = k > 0 ? k - 1 : k;
    int k3 = k + 2 < np ? k + 2 : k + 1;
    return cr_eval(S[k0], S[k], S[k + 1], S[k3], t);
}
/* lofted car body: stations along local z, cross-sections symmetric about x = 0 */
static void loft_body(vmodel *vm, const carprof *cp, vec3 paint) {
    enum { NS = 80, NP = 12 };
    vec3 S[NS + 1][NP]; float U[NS + 1];
    for (int i = 0; i <= NS; i++) {
        float u = (float)i / NS; U[i] = u;
        float z = (u - 0.5f) * cp->len;
        float yt = pw_lerp(cp->top, cp->ntop, u), yb = pw_lerp(cp->bot, cp->nbot, u), ys = fminf(pw_lerp(cp->belt, cp->nbelt, u), yt - 0.02f);
        float w = pw_lerp(cp->wid, cp->nwid, u), wr = pw_lerp(cp->roofw, cp->nroofw, u);
        float g = smoothstepf(0.04f, 0.30f, yt - ys);
        if (cp->arch_r > 0) for (int a = 0; a < 2; a++) {   /* the sill rises cleanly over each wheel */
            float dz = z - (a ? cp->ax1 : cp->ax0);
            if (fabsf(dz) < cp->arch_r) yb = fmaxf(yb, cp->arch_y + sqrtf(cp->arch_r * cp->arch_r - dz * dz));
        }
        /* plan-view rounding: smooth aerodynamic nose and tail */
        float endr = fminf(u, 1 - u), pinch = 1.0f - (cp->pano_roof ? 0.20f : 0.12f) * (1.0f - smoothstepf(0.0f, cp->pano_roof ? 0.20f : 0.14f, endr));
        float lo = fminf(yb + 0.24f, ys - 0.10f); if (lo < yb + 0.04f) lo = yb + 0.04f;
        S[i][0] = v3(w * 0.84f, yb, z);
        S[i][1] = v3(w * 0.95f, yb + 0.07f, z);
        S[i][2] = v3(w * 0.995f, lo, z);
        S[i][3] = v3(w * 1.015f, lerpf(lo, ys, 0.52f), z);
        S[i][4] = v3(w * 0.995f * pinch, ys - 0.06f, z);
        S[i][5] = v3(w * 0.955f * pinch, ys, z);
        S[i][6] = v3(lerpf(w * 0.94f, wr * 1.05f, g * 0.55f) * pinch, ys + (yt - ys) * 0.48f, z);
        S[i][7] = v3(lerpf(w * 0.89f, wr * 1.01f, g) * pinch, ys + (yt - ys) * 0.87f, z);
        S[i][8] = v3(lerpf(w * 0.82f, wr * 0.92f, g) * pinch, yt - 0.024f, z);
        S[i][9] = v3(lerpf(w * 0.54f, wr * 0.62f, g) * pinch, yt - 0.010f, z);
        S[i][10] = v3(lerpf(w * 0.26f, wr * 0.30f, g) * pinch, yt - 0.002f, z);
        S[i][11] = v3(0, yt + 0.003f, z);
    }
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 0; i < NS; i++) for (int k = 0; k < NP - 1; k++) for (int sub = 0; sub < 3; sub++) {
            float t0 = sub / 3.0f, t1 = (sub + 1) / 3.0f;
            vec3 a = sec_pt(S[i], k, t0, NP), b = sec_pt(S[i], k, t1, NP);
            vec3 d = sec_pt(S[i + 1], k, t0, NP), c = sec_pt(S[i + 1], k, t1, NP);
            a.x *= side; b.x *= side; c.x *= side; d.x *= side;
            float um = (U[i] + U[i + 1]) * 0.5f;
            int glass = 0, dark_trim = 0;
            if (cp->pano_roof) {
                /* Model X greenhouse:
                 * - Side windows (k=5,6) from u=glass_side0..glass_side1 with sleek gloss-black B-pillar (u~0.42) & C-pillar (u~0.22)
                 * - Panoramic windscreen sweeping from base (ws1) all the way up & over the front seats (ws0) across k>=7 (and k=5,6 on steep lower windscreen)
                 * - Overhead falcon-wing roof glass across k>=8 from rear glass up to the B-pillar roof spine
                 * - Sloping fastback rear glass (rw0..rw1) across k>=6
                 * - Sleek red painted A-pillar + roof cant rail along k=7 from u=0.16..0.64! */
                if ((k == 5 || k == 6) && um > cp->glass_side0 && um < cp->glass_side1) glass = 1;
                if (k >= 6 && um > cp->rw0 && um < cp->rw1) glass = 1;
                if (k >= 5 && um > 0.74f && um < cp->ws1) glass = 1;
                if (k >= 8 && um > cp->rw0 && um < cp->ws1) glass = 1;
                /* sleek gloss-black B-pillar (dividing front & falcon-wing doors) and C-pillar */
                if ((k == 5 || k == 6) && glass && (fabsf(um - 0.425f) < 0.016f || fabsf(um - 0.215f) < 0.013f)) { glass = 0; dark_trim = 1; }
                /* slim dark falcon-wing roof spine bar at B-pillar */
                if (k >= 8 && fabsf(um - 0.425f) < 0.014f) { glass = 0; dark_trim = 1; }
                /* slim red A-pillar / cant rail at k=7 framing the panoramic glass */
                if (k == 7 && um >= 0.14f && um <= 0.735f) glass = 0;
            } else {
                if ((k == 5 || k == 6) && um > cp->glass_side0 && um < cp->glass_side1) glass = 1;
                if (k >= 5 && ((um > cp->ws0 && um < cp->ws1) || (um > cp->rw0 && um < cp->rw1))) glass = 1;
                if ((k == 5 || k == 6) && cp->pillar && glass && !(um > cp->ws0 && um < cp->ws1)) {
                    float q = fmodf((um - cp->glass_side0) / (cp->glass_side1 - cp->glass_side0) * 3, 1);
                    if (q > 0.96f || q < 0.03f) { glass = 0; dark_trim = 1; }
                }
            }
            BR.m = glass ? &vm->glass : &vm->body;
            BR.layer = 0;
            if (glass) { BR.mat = M_GLASS; BR.col = v3(0.015f, 0.02f, 0.025f); }
            else if (dark_trim) { BR.mat = M_OPAQUE; BR.col = v3(0.025f, 0.025f, 0.028f); }
            else if (k == 0) { BR.mat = M_OPAQUE; BR.col = v3(0.03f, 0.03f, 0.032f); }   /* matte black lower rocker cladding */
            else { BR.mat = M_PAINT; BR.col = paint; }
            if (!glass && cp->pano_roof && k == 7 && um >= 0.14f && um <= 0.735f) { BR.mat = M_OPAQUE; BR.col = v3(0.035f, 0.028f, 0.030f); }
            vec3 n1 = v3_norm(v3_cross(v3_sub(b, a), v3_sub(d, a)));
            if (side < 0) n1 = v3_scale(n1, -1);
            if (side > 0) { tri_n(a, b, c, n1, n1, n1, 0, 0, 1, 0, 1, 1); tri_n(a, c, d, n1, n1, n1, 0, 0, 1, 1, 0, 1); }
            else { tri_n(a, c, b, n1, n1, n1, 0, 0, 1, 1, 1, 0); tri_n(a, d, c, n1, n1, n1, 0, 0, 0, 1, 1, 1); }
        }
    }
    /* smooth paint AND glass normals for sleek automotive reflections */
    for (int gm = 0; gm < 2; gm++) {
        mesh *m = gm ? &vm->glass : &vm->body;
        for (int i = 0; i < m->n; i++) { V *v = &m->v[i]; if (!gm && v->m[1] != M_PAINT) continue;
            float nx = 0, ny = 0, nz = 0;
            for (int j = 0; j < m->n; j++) { V *w = &m->v[j]; if (!gm && w->m[1] != M_PAINT) continue;
                if (fabsf(w->p[0] - v->p[0]) < 1e-4f && fabsf(w->p[1] - v->p[1]) < 1e-4f && fabsf(w->p[2] - v->p[2]) < 1e-4f) {
                    float d = w->n[0] * v->n[0] + w->n[1] * v->n[1] + w->n[2] * v->n[2];
                    if (d > -0.25f) { nx += w->n[0]; ny += w->n[1]; nz += w->n[2]; } } }
            float l = sqrtf(nx * nx + ny * ny + nz * nz); if (l > 0) { v->n[0] = nx / l; v->n[1] = ny / l; v->n[2] = nz / l; }
        }
    }
    /* smooth rounded end caps */
    for (int end = 0; end < 2; end++) {
        int i = end ? NS : 0; float sz = end ? 1.f : -1.f;
        BR.m = &vm->body; BR.mat = M_PAINT; BR.col = paint;
        for (int side = -1; side <= 1; side += 2) for (int k = 0; k < NP - 1; k++) for (int sub = 0; sub < (cp->pano_roof ? 3 : 1); sub++) {
            float t0 = cp->pano_roof ? sub / 3.0f : 0.0f, t1 = cp->pano_roof ? (sub + 1) / 3.0f : 1.0f;
            vec3 a = cp->pano_roof ? sec_pt(S[i], k, t0, NP) : S[i][k];
            vec3 b = cp->pano_roof ? sec_pt(S[i], k, t1, NP) : S[i][k + 1];
            a.x *= side; b.x *= side;
            float ba, bb;
            if (cp->pano_roof && end) {
                /* long rounded nose: foremost at bumper height, upper nose recedes into the bonnet */
                float ya = a.y, yb = b.y;
                ba = 0.10f * expf(-((ya - 0.52f) * (ya - 0.52f)) / 0.045f) - 0.16f * smoothstepf(0.62f, 0.98f, ya);
                bb = 0.10f * expf(-((yb - 0.52f) * (yb - 0.52f)) / 0.045f) - 0.16f * smoothstepf(0.62f, 0.98f, yb);
            } else if (cp->pano_roof && !end) {
                /* curved tailgate: fullest around the plate, rolling forward into the rear glass and under the bumper */
                float ya = a.y, yb = b.y;
                ba = -0.16f * expf(-((ya - 0.82f) * (ya - 0.82f)) / 0.16f) + 0.06f * smoothstepf(1.10f, 1.40f, ya) + 0.05f * (1.0f - smoothstepf(0.34f, 0.55f, ya));
                bb = -0.16f * expf(-((yb - 0.82f) * (yb - 0.82f)) / 0.16f) + 0.06f * smoothstepf(1.10f, 1.40f, yb) + 0.05f * (1.0f - smoothstepf(0.34f, 0.55f, yb));
            } else {
                ba = sz * 0.03f; bb = sz * 0.03f;
            }
            if (k == 0) { BR.mat = M_OPAQUE; BR.col = v3(0.03f, 0.03f, 0.032f); } else { BR.mat = M_PAINT; BR.col = paint; }
            int nr = cp->pano_roof ? 4 : 1;
            for (int rr = 0; rr < nr; rr++) {
                float f0 = (float)rr / nr, f1 = (float)(rr + 1) / nr;
                float d0 = cp->pano_roof ? cosf(f0 * PI * 0.5f) : (1.0f - f0);
                float d1 = cp->pano_roof ? cosf(f1 * PI * 0.5f) : (1.0f - f1);
                vec3 a0 = v3(a.x * f0, a.y, a.z + ba * d0);
                vec3 b0 = v3(b.x * f0, b.y, b.z + bb * d0);
                vec3 a1 = v3(a.x * f1, a.y, a.z + ba * d1);
                vec3 b1 = v3(b.x * f1, b.y, b.z + bb * d1);
                vec3 t1a, t1b, t1c, t2a, t2b, t2c;
                if ((side > 0) == (end == 1)) { t1a = a0; t1b = a1; t1c = b1; t2a = a0; t2b = b1; t2c = b0; }
                else { t1a = a0; t1b = b1; t1c = a1; t2a = a0; t2b = b0; t2c = b1; }
                vec3 n1 = v3_norm(v3_cross(v3_sub(t1b, t1a), v3_sub(t1c, t1a)));
                vec3 n2 = v3_norm(v3_cross(v3_sub(t2b, t2a), v3_sub(t2c, t2a)));
                if (n1.z * sz < 0) n1 = v3_scale(n1, -1);
                if (n2.z * sz < 0) n2 = v3_scale(n2, -1);
                tri_n(t1a, t1b, t1c, n1, n1, n1, 0, 0, 1, 0, 1, 1);
                tri_n(t2a, t2b, t2c, n2, n2, n2, 0, 0, 1, 1, 0, 1);
            }
        }
    }
    /* blend cap normals into the body so the nose and tail shade as one curved surface */
    for (int gm = 0; gm < 1; gm++) {
        mesh *m = &vm->body;
        for (int i = 0; i < m->n; i++) { V *v = &m->v[i]; if (v->m[1] != M_PAINT) continue;
            float nx = 0, ny = 0, nz = 0;
            for (int j = 0; j < m->n; j++) { V *w = &m->v[j]; if (w->m[1] != M_PAINT) continue;
                if (fabsf(w->p[0] - v->p[0]) < 1e-4f && fabsf(w->p[1] - v->p[1]) < 1e-4f && fabsf(w->p[2] - v->p[2]) < 1e-4f) {
                    float d = w->n[0] * v->n[0] + w->n[1] * v->n[1] + w->n[2] * v->n[2];
                    if (d > -0.15f) { nx += w->n[0]; ny += w->n[1]; nz += w->n[2]; } } }
            float l = sqrtf(nx * nx + ny * ny + nz * nz); if (l > 0) { v->n[0] = nx / l; v->n[1] = ny / l; v->n[2] = nz / l; }
        }
    }
    /* tucked underside floor pan: well inside the wheel track so it NEVER slices through the tyres or protrudes past bumpers */
    BR.m = &vm->body; BR.mat = M_OPAQUE; BR.col = v3(0.025f, 0.025f, 0.025f);
    { float l = cp->len * 0.40f, w = pw_lerp(cp->wid, cp->nwid, 0.5f) * 0.56f, y = pw_lerp(cp->bot, cp->nbot, 0.5f) + 0.02f;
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
    /* tyre + 3D alloy rim built around +y axis, then rotated +90 deg around z (det = +1, preserves outward CCW winding!) */
    mesh tmp = { 0 }; BR.m = &tmp;
    BR.layer = 0; BR.mat = M_TYRE; BR.col = v3(0.045f, 0.045f, 0.048f);
    float rim = r * 0.67f;
    float prof[] = {
        rim * 0.96f, -w * 0.44f,
        rim * 1.03f, -w * 0.50f,
        r * 0.91f,   -w * 0.50f,
        r * 0.985f,  -w * 0.41f,
        r,           -w * 0.28f,
        r,            w * 0.28f,
        r * 0.985f,   w * 0.41f,
        r * 0.91f,    w * 0.50f,
        rim * 1.03f,  w * 0.50f,
        rim * 0.96f,  w * 0.44f
    };
    lathe(prof, 10, 28, 1);
    /* recessed dark inner barrel + brake rotor */
    BR.mat = M_OPAQUE; BR.col = v3(0.025f, 0.025f, 0.028f);
    disc(v3(0, w * 0.24f, 0), v3(0, 1, 0), rim * 0.97f, 24);
    /* metallic brake disc + subtle red caliper on Model X */
    if (style == 0) {
        BR.mat = M_OPAQUE; BR.col = v3(0.11f, 0.115f, 0.12f);
        disc(v3(0, w * 0.26f, 0), v3(0, 1, 0), rim * 0.74f, 20);
        BR.mat = M_PAINT; BR.col = v3(0.75f, 0.06f, 0.06f);
        box(v3(rim * 0.42f, w * 0.25f, -rim * 0.22f), v3(rim * 0.74f, w * 0.35f, rim * 0.22f));
    }
    /* outer alloy lip ring */
    float lip[] = { rim * 0.93f, w * 0.45f, rim * 1.01f, w * 0.45f, rim * 1.01f, w * 0.36f, rim * 0.93f, w * 0.36f };
    BR.mat = M_CHROME;
    BR.col = style == 0 ? v3(0.26f, 0.28f, 0.31f) : style == 1 ? v3(0.50f, 0.52f, 0.55f) : v3(0.75f, 0.62f, 0.14f);
    lathe(lip, 4, 24, 1);
    if (style == 0) {   /* Tesla Model X 22" 10-spoke gunmetal turbine wheel */
        BR.mat = M_OPAQUE; BR.col = v3(0.17f, 0.18f, 0.20f);
        for (int k = 0; k < 10; k++) {
            float a = TAU * k / 10.0f, b = a + 0.18f, tw = 0.22f;
            float r0 = rim * 0.22f, r1 = rim * 0.96f;
            float y0 = w * 0.41f, y1 = w * 0.445f;
            vec3 p0 = v3(cosf(a) * r0, y1, sinf(a) * r0), p1 = v3(cosf(a + tw) * r1, y0, sinf(a + tw) * r1);
            vec3 p2 = v3(cosf(b + tw) * r1, y0, sinf(b + tw) * r1), p3 = v3(cosf(b) * r0, y1, sinf(b) * r0);
            vec3 n = v3(0, 1, 0);
            tri_n(p0, p2, p1, n, n, n, 0, 0, 1, 1, 1, 0); tri_n(p0, p3, p2, n, n, n, 0, 0, 0, 1, 1, 1);
        }
        /* centre hub + lug cap */
        BR.col = v3(0.22f, 0.24f, 0.26f); disc(v3(0, w * 0.43f, 0), v3(0, 1, 0), rim * 0.27f, 16);
        BR.col = v3(0.55f, 0.57f, 0.60f); disc(v3(0, w * 0.45f, 0), v3(0, 1, 0), rim * 0.12f, 12);
    } else if (style == 1) {   /* 5-spoke silver alloy for traffic */
        BR.mat = M_CHROME; BR.col = v3(0.52f, 0.54f, 0.56f);
        for (int k = 0; k < 5; k++) {
            float a = TAU * k / 5.0f, b = a + 0.34f;
            vec3 p0 = v3(cosf(a) * rim * 0.22f, w * 0.42f, sinf(a) * rim * 0.22f), p1 = v3(cosf(a) * rim * 0.95f, w * 0.40f, sinf(a) * rim * 0.95f);
            vec3 p2 = v3(cosf(b) * rim * 0.95f, w * 0.40f, sinf(b) * rim * 0.95f), p3 = v3(cosf(b) * rim * 0.22f, w * 0.42f, sinf(b) * rim * 0.22f);
            vec3 n = v3(0, 1, 0);
            tri_n(p0, p2, p1, n, n, n, 0, 0, 1, 1, 1, 0); tri_n(p0, p3, p2, n, n, n, 0, 0, 0, 1, 1, 1);
        }
        disc(v3(0, w * 0.43f, 0), v3(0, 1, 0), rim * 0.24f, 12);
    } else {   /* yellow tractor steel dish rim */
        BR.mat = M_PAINT; BR.col = rgb(215, 178, 32);
        disc(v3(0, w * 0.38f, 0), v3(0, 1, 0), rim * 0.95f, 18);
        BR.mat = M_OPAQUE; BR.col = v3(0.15f, 0.15f, 0.15f);
        disc(v3(0, w * 0.42f, 0), v3(0, 1, 0), rim * 0.28f, 12);
    }
    /* inner face */
    BR.mat = M_OPAQUE; BR.col = v3(0.03f, 0.03f, 0.03f);
    disc(v3(0, -w * 0.40f, 0), v3(0, -1, 0), rim * 0.96f, 16);
    /* proper +90 deg rotation around Z: (x,y,z) -> (y, -x, z), det = +1, preserves outward CCW winding! */
    for (int i = 0; i < tmp.n; i++) {
        V v = tmp.v[i]; float px = v.p[0], py = v.p[1], pz = v.p[2], nx = v.n[0], ny = v.n[1], nz = v.n[2];
        v.p[0] = py; v.p[1] = -px; v.p[2] = pz; v.n[0] = ny; v.n[1] = -nx; v.n[2] = nz;
        BR.m = &vm->wheel; mpush(&vm->wheel, &v);
    }
    free(tmp.v); free(tmp.d);
}

static void build_modelx(void) {
    vmodel *vm = &VM[VT_MODELX];
    vm->len = 5.04f; vm->wid = 2.00f; vm->hgt = 1.70f; vm->wheelbase = 2.965f; vm->track = 1.76f; vm->wheel_r = 0.405f;
    vm->front_axle = 1.48f; vm->rear_axle = -1.485f; vm->paint = rgb(166, 14, 20);   /* Tesla Multi-Coat Red */
    /* True tall bulbous Tesla Model X crossover SUV silhouette (5.04m L x 2.00m W x 1.70m H):
     * - High, short, rounded tail (1.24m at u=0.05) sweeping smoothly up the fastback hatch
     * - Full high dome roof peaking at 1.70m (u=0.40..0.52) over both front & falcon-wing rows
     * - Long steeply-raked panoramic windscreen (u=0.56..0.78)
     * - Short, high, chunky rounded bonnet & nose (1.06m at u=0.84 -> 0.88m at u=0.95 -> 0.64m at u=0.99) */
    static const float top[] = {
        0.00f, 1.02f,  0.03f, 1.12f,  0.07f, 1.26f,  0.12f, 1.40f,  0.18f, 1.52f,
        0.26f, 1.63f,  0.36f, 1.69f,  0.46f, 1.70f,  0.55f, 1.66f,  0.63f, 1.52f,
        0.70f, 1.34f,  0.76f, 1.16f,  0.82f, 1.04f,  0.88f, 0.98f,  0.93f, 0.92f,
        0.965f, 0.82f,  0.985f, 0.70f,  1.00f, 0.56f
    };
    /* Rising SUV beltline: high chunky doors (1.06m front rising to 1.18m rear haunch!) */
    static const float belt[] = {
        0.00f, 1.08f,  0.06f, 1.16f,  0.18f, 1.18f,  0.36f, 1.14f,  0.54f, 1.08f,
        0.70f, 1.02f,  0.82f, 0.98f,  0.91f, 0.92f,  0.97f, 0.78f,  1.00f, 0.58f
    };
    /* High SUV ground clearance (~0.24m rocker, 0.36m front/rear bumper aprons) */
    static const float bot[] = {
        0.00f, 0.40f,  0.06f, 0.25f,  0.93f, 0.25f,  0.98f, 0.32f,  1.00f, 0.42f
    };
    static const float wid[] = {
        0.00f, 0.72f,  0.03f, 0.90f,  0.10f, 0.98f,  0.20f, 1.00f,
        0.82f, 1.00f,  0.92f, 0.95f,  0.97f, 0.84f,  1.00f, 0.64f
    };
    static const float roofw[] = {
        0.00f, 0.66f,  0.10f, 0.76f,  0.28f, 0.81f,  0.50f, 0.83f,
        0.68f, 0.84f,  0.79f, 0.81f,  1.00f, 0.60f
    };
    carprof cp = { top, belt, bot, wid, roofw, 19, 10, 5, 8, 7, vm->len,
                   0.06f, 0.88f, 0.46f, 0.92f, 0.02f, 0.20f, 1,
                   vm->rear_axle, vm->front_axle, vm->wheel_r + 0.062f, vm->wheel_r, 1 };
    loft_body(vm, &cp, vm->paint);

    /* wheel-well housings: dark inner arches behind each 22" wheel */
    BR.m = &vm->body; BR.mat = M_OPAQUE; BR.layer = 0; BR.col = v3(0.02f, 0.02f, 0.022f);
    for (int ax = 0; ax < 2; ax++) {
        float zc = ax ? vm->front_axle : vm->rear_axle, yc = vm->wheel_r, R0 = cp.arch_r - 0.005f;
        float xw = pw_lerp(wid, 8, zc / vm->len + 0.5f) * 0.96f;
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

    /* signature Model X matte-black SUV wheel-arch flares */
    BR.mat = M_OPAQUE; BR.layer = 0; BR.col = v3(0.028f, 0.028f, 0.030f);
    for (int ax = 0; ax < 2; ax++) for (int s = -1; s <= 1; s += 2) {
        float zc = ax ? vm->front_axle : vm->rear_axle, yc = vm->wheel_r;
        float R0 = cp.arch_r, R1 = cp.arch_r + 0.056f;
        float xw = pw_lerp(wid, 8, zc / vm->len + 0.5f) * 1.005f;
        for (int k = 0; k < 16; k++) {
            float a0 = lerpf(0.14f, PI - 0.14f, k / 16.f), a1 = lerpf(0.14f, PI - 0.14f, (k + 1) / 16.f);
            vec3 p0 = v3(s * xw, yc + sinf(a0) * R0, zc + cosf(a0) * R0);
            vec3 p1 = v3(s * (xw + 0.022f), yc + sinf(a0) * R1, zc + cosf(a0) * R1);
            vec3 p2 = v3(s * (xw + 0.022f), yc + sinf(a1) * R1, zc + cosf(a1) * R1);
            vec3 p3 = v3(s * xw, yc + sinf(a1) * R0, zc + cosf(a1) * R0);
            vec3 n = v3((float)s, 0.1f, 0);
            if (s > 0) { tri_n(p0, p1, p2, n, n, n, 0, 0, 1, 0, 1, 1); tri_n(p0, p2, p3, n, n, n, 0, 0, 1, 1, 0, 1); }
            else { tri_n(p0, p2, p1, n, n, n, 0, 0, 1, 1, 1, 0); tri_n(p0, p3, p2, n, n, n, 0, 0, 0, 1, 1, 1); }
        }
    }

    /* chrome window-belt trim + flush chrome door handles meeting at the B-pillar */
    BR.mat = M_CHROME; BR.col = v3(0.66f, 0.68f, 0.71f);
    for (int s = -1; s <= 1; s += 2) {
        for (int k = 0; k < 14; k++) {
            float u0 = lerpf(0.13f, 0.71f, k / 14.f), u1 = lerpf(0.13f, 0.71f, (k + 1) / 14.f);
            float x0 = pw_lerp(wid, 8, u0) * 0.968f, x1 = pw_lerp(wid, 8, u1) * 0.968f;
            float y0 = pw_lerp(belt, 9, u0), y1 = pw_lerp(belt, 9, u1);
            float z0 = (u0 - 0.5f) * vm->len, z1 = (u1 - 0.5f) * vm->len;
            vec3 a = v3(s * x0, y0 - 0.015f, z0), b = v3(s * x0, y0 + 0.014f, z0), c = v3(s * x1, y1 + 0.014f, z1), d = v3(s * x1, y1 - 0.015f, z1);
            vec3 n = v3((float)s, 0.1f, 0);
            if (s > 0) { tri_n(a, c, b, n, n, n, 0, 0, 1, 1, 1, 0); tri_n(a, d, c, n, n, n, 0, 0, 0, 1, 1, 1); }
            else { tri_n(a, b, c, n, n, n, 0, 0, 1, 0, 1, 1); tri_n(a, c, d, n, n, n, 0, 0, 1, 1, 0, 1); }
        }
        /* signature Model X flush chrome door handles side-by-side at B-pillar */
        float hx = s * 1.008f;
        box(v3(hx - 0.012f, 1.04f, -0.52f), v3(hx + 0.012f, 1.075f, -0.35f));
        box(v3(hx - 0.012f, 1.04f, -0.29f), v3(hx + 0.012f, 1.075f, -0.12f));
    }

    /* smooth grille-less nose: lower matte-black intake slot, slim upper moustache vent & silver Tesla T emblem */
    float fz = vm->len * 0.5f;
    BR.mat = M_OPAQUE; BR.col = v3(0.025f, 0.025f, 0.028f);
    box(v3(-0.60f, 0.34f, fz - 0.09f), v3(0.60f, 0.44f, fz + 0.02f));            /* lower bumper intake */
    box(v3(-0.24f, 0.73f, fz - 0.07f), v3(0.24f, 0.755f, fz - 0.01f));           /* slim Model X upper nose vent */
    for (int s = -1; s <= 1; s += 2) {
        box(v3(s * 0.62f - 0.09f, 0.42f, fz - 0.19f), v3(s * 0.62f + 0.09f, 0.48f, fz - 0.07f)); /* fog/aero intake */
    }
    BR.mat = M_CHROME; BR.col = v3(0.78f, 0.80f, 0.83f);
    box(v3(-0.052f, 0.755f, fz - 0.06f), v3(0.052f, 0.772f, fz + 0.005f));       /* front Tesla T top */
    box(v3(-0.013f, 0.680f, fz - 0.05f), v3(0.013f, 0.760f, fz + 0.008f));       /* front Tesla T stem */

    /* matte-black integrated rear lip spoiler + rear lower SUV diffuser + chrome tailgate bar + Tesla T */
    BR.mat = M_OPAQUE; BR.col = v3(0.03f, 0.03f, 0.034f);
    box(v3(-0.68f, 1.228f, -fz + 0.16f), v3(0.68f, 1.268f, -fz + 0.29f));        /* rear lip spoiler tucked flush */
    box(v3(-0.68f, 0.34f, -fz - 0.01f), v3(0.68f, 0.47f, -fz + 0.12f));          /* rear SUV lower diffuser */
    BR.mat = M_CHROME; BR.col = v3(0.65f, 0.67f, 0.70f);
    /* chrome bar removed: it z-fought the full-width light bar */
    box(v3(-0.048f, 1.175f, -fz - 0.008f), v3(0.048f, 1.192f, -fz + 0.04f));     /* rear T top */
    box(v3(-0.013f, 1.125f, -fz - 0.008f), v3(0.013f, 1.182f, -fz + 0.04f));     /* rear T stem */

    /* UK NUMBER PLATES: White front OP26 SHR + Yellow rear OP26 SHR (0.52m x 0.112m) */
    plate_quad(v3(0.0f, 0.50f,  fz + 0.045f), 0.26f, 0.056f, v3_norm(v3(0, -0.04f,  1)), 0);
    /* recessed plate surround */
    BR.m = &vm->body; BR.mat = M_OPAQUE; BR.col = v3(0.035f, 0.032f, 0.034f);
    box(v3(-0.33f, 0.72f, -fz - 0.165f), v3(0.33f, 0.90f, -fz - 0.12f));
    plate_quad(v3(0.0f, 0.80f, -fz - 0.175f), 0.26f, 0.056f, v3_norm(v3(0,  0.04f, -1)), 1);

    /* sleek flush LED headlights, DRL brows, wrap-around LED tail light bars, centre brake bar */
    for (int s = -1; s <= 1; s += 2) {
        vec3 hn = v3_norm(v3(s * 0.36f, 0.24f, 1.0f));
        lamp_quad(v3(s * 0.56f, 0.78f, fz - 0.125f), 0.17f, 0.042f, hn, 0, v3(0.04f, 0.04f, 0.05f));
        lamp_quad(v3(s * 0.56f, 0.78f, fz - 0.112f), 0.15f, 0.024f, hn, LAMP_HEAD, v3(0.95f, 0.97f, 1.0f));
        lamp_quad(v3(s * 0.55f, 0.812f, fz - 0.116f), 0.16f, 0.008f, hn, LAMP_DRL, v3(1.0f, 1.0f, 1.0f));
        lamp_quad(v3(s * 0.76f, 0.76f, fz - 0.24f), 0.042f, 0.016f, v3_norm(v3(s, 0.1f, 0.55f)), LAMP_IND, v3(1, 0.6f, 0.1f));
        vec3 tn = v3_norm(v3(s * 0.28f, 0.08f, -1.0f));

    }
    lamp_quad(v3(0.0f, 1.54f, -fz + 0.92f), 0.19f, 0.014f, v3_norm(v3(0, 0.35f, -1)), LAMP_BRAKE, v3(1.0f, 0.03f, 0.02f));
    /* full-width rear light bar, wrapped onto the curved tailgate just above the plate */
    BR.m = &vm->body; BR.mat = M_OPAQUE; BR.col = v3(0.38f, 0.025f, 0.02f);
    {
        float rear_half = pw_lerp(wid, 8, 0.02f) * 0.92f;
        for (int k = 0; k < 16; k++) {
            float x0 = lerpf(-0.70f, 0.70f, k / 16.f), x1 = lerpf(-0.70f, 0.70f, (k + 1) / 16.f);
            float f0 = fminf(1.f, fabsf(x0) / rear_half), f1 = fminf(1.f, fabsf(x1) / rear_half);
            float z0 = -fz - 0.155f * (1.f - f0) - 0.012f;
            float z1 = -fz - 0.155f * (1.f - f1) - 0.012f;
            vec3 a = v3(x0, 0.905f, z0), b = v3(x1, 0.905f, z1), c = v3(x1, 0.955f, z1), d = v3(x0, 0.955f, z0);
            vec3 n = v3(0, 0, -1);
            tri_n(a, b, c, n, n, n, 0, 0, 1, 0, 1, 1); tri_n(a, c, d, n, n, n, 0, 0, 1, 1, 0, 1);
            lamp_quad(v3((x0 + x1) * 0.5f, 0.930f, (z0 + z1) * 0.5f - 0.004f), (x1 - x0) * 0.48f, 0.018f, n, LAMP_TAIL, v3(0.85f, 0.04f, 0.025f));
        }
    }

    /* aerodynamic wing mirrors on slim black stalks */
    BR.m = &vm->body;
    for (int s = -1; s <= 1; s += 2) {
        /* body-coloured mirror at the base of the A-pillar, on the front door */
        br_place(s * 0.98f, 1.06f, 0.86f, 0, 1);
        BR.mat = M_OPAQUE; BR.col = v3(0.025f, 0.025f, 0.028f);
        box(v3(-0.03f, -0.02f, -0.02f), v3(0.05f, 0.015f, 0.02f));
        BR.mat = M_OPAQUE; BR.col = v3_scale(vm->paint, 0.55f);
        blob(v3(s * 0.10f, 0.02f, 0.01f), 0.11f, 0.055f, 0.075f, 8, 12, 0, 3);
        BR.mat = M_OPAQUE; BR.col = v3(0.012f, 0.014f, 0.016f);
        box(v3(s * 0.10f - 0.055f, 0.000f, -0.055f), v3(s * 0.10f + 0.055f, 0.032f, -0.048f));
        br_reset();
    }

    /* interior: tall Model X SUV dash, 17" centre touchscreen, driver binnacle, seats */
    BR.m = &vm->inner; br_reset(); BR.layer = 0; BR.mat = M_OPAQUE;
    BR.col = v3(0.04f, 0.042f, 0.046f);
    box(v3(-0.90f, 0.72f, 0.64f), v3(0.90f, 1.04f, 1.18f));                 /* sculpted black dash */
    /* curved dashboard top, dark, running forward to the base of the panoramic screen */
    BR.mat = M_OPAQUE; BR.col = v3(0.045f, 0.046f, 0.050f); box(v3(-0.88f, 0.72f, 0.42f), v3(0.88f, 1.02f, 1.28f));
    for (int k = 0; k < 8; k++) {
        float z0 = lerpf(0.28f, 1.62f, k / 8.f), z1 = lerpf(0.28f, 1.62f, (k + 1) / 8.f);
        float y0 = 1.10f - 0.08f * ((z0 - 0.28f) / 1.34f) * ((z0 - 0.28f) / 1.34f);
        float y1 = 1.10f - 0.08f * ((z1 - 0.28f) / 1.34f) * ((z1 - 0.28f) / 1.34f);
        float w0 = lerpf(0.92f, 0.76f, (z0 - 0.28f) / 1.34f), w1 = lerpf(0.92f, 0.76f, (z1 - 0.28f) / 1.34f);
        quad_uv(v3(-w0, y0, z0), v3(w0, y0, z0), v3(w1, y1, z1), v3(-w1, y1, z1), 0, 0, 1, 1);
    }
    BR.mat = M_OPAQUE; BR.col = v3(0.04f, 0.042f, 0.046f);
    BR.col = v3(0.32f, 0.24f, 0.18f); box(v3(-0.88f, 0.95f, 0.635f), v3(0.88f, 0.99f, 0.76f));   /* walnut wood trim */
    BR.col = v3(0.07f, 0.072f, 0.078f);
    for (int k = 0; k < 10; k++) {
        float x0 = lerpf(-0.86f, 0.86f, k / 10.f), x1 = lerpf(-0.86f, 0.86f, (k + 1) / 10.f);
        float c0 = 1.0f - (x0 / 0.86f) * (x0 / 0.86f), c1 = 1.0f - (x1 / 0.86f) * (x1 / 0.86f);
        vec3 a = v3(x0, 1.045f + 0.025f * c0, 0.50f), b = v3(x1, 1.045f + 0.025f * c1, 0.50f);
        vec3 c = v3(x1, 1.075f + 0.030f * c1, 0.62f), d = v3(x0, 1.075f + 0.030f * c0, 0.62f);
        quad_uv(a, b, c, d, 0, 0, 1, 1);
    }
    BR.col = v3(0.04f, 0.042f, 0.046f);
    box(v3(-0.17f, 0.40f, -0.2f), v3(0.17f, 0.72f, 0.80f));                 /* centre console */
    /* slim, realistic dark-fabric interior A-pillars at far edges of the panoramic windscreen */
    BR.col = v3(0.055f, 0.055f, 0.058f);
    tube(v3(-1.22f, 1.00f, 1.70f), v3(-1.08f, 1.68f, 0.55f), 0.014f, 0.010f, 6, 1);
    tube(v3( 1.24f, 1.00f, 1.70f), v3( 1.10f, 1.68f, 0.55f), 0.014f, 0.010f, 6, 1);
    {   /* 17" Tesla centre touchscreen */
        vec3 n = v3_norm(v3(0, 0.22f, -1)), c = v3(0.00f, 1.10f, 0.70f);
        vec3 ux = v3(1, 0, 0), uy = v3_norm(v3_cross(n, ux)); if (uy.y < 0) uy = v3_scale(uy, -1);
        lamp_quad(c, 0.175f, 0.098f, n, 0, v3(0.015f, 0.015f, 0.018f));
        lamp_quad(v3_add(c, v3_scale(n, 0.004f)), 0.162f, 0.086f, n, LAMP_SCREEN, v3(0.16f, 0.28f, 0.22f));
        for (int k = 0; k < 6; k++) {
            uint32_t h = ihash(k, 77, 3);
            float fx = ((h & 255) / 255.f - 0.5f) * 0.22f, fy = (((h >> 8) & 255) / 255.f - 0.5f) * 0.10f;
            vec3 col = (k & 1) ? v3(0.20f, 0.32f, 0.16f) : v3(0.32f, 0.35f, 0.19f);
            lamp_quad(v3_add(v3_add(c, v3_scale(n, 0.007f)), v3_add(v3_scale(ux, fx), v3_scale(uy, fy))), 0.022f, 0.014f, n, LAMP_SCREEN, col);
        }
        for (int k = 0; k < 12; k++) {
            float t0 = k / 12.f - 0.5f, t1 = (k + 1) / 12.f - 0.5f;
            vec3 p0 = v3_add(v3_scale(ux, t0 * 0.26f), v3_scale(uy, sinf(t0 * 5) * 0.028f)), p1 = v3_add(v3_scale(ux, t1 * 0.26f), v3_scale(uy, sinf(t1 * 5) * 0.028f));
            vec3 m = v3_add(c, v3_add(v3_scale(n, 0.010f), v3_scale(v3_add(p0, p1), 0.5f)));
            lamp_quad(m, 0.005f, v3_len(v3_sub(p1, p0)) * 0.55f, n, LAMP_SCREEN, v3(0.92f, 0.90f, 0.84f));
        }
        lamp_quad(v3_add(c, v3_scale(n, 0.013f)), 0.009f, 0.009f, n, LAMP_SCREEN, v3(0.18f, 0.55f, 1.0f));
        lamp_quad(v3_add(v3_add(c, v3_scale(n, 0.010f)), v3_scale(uy, 0.068f)), 0.150f, 0.010f, n, LAMP_SCREEN, v3(0.06f, 0.06f, 0.07f));
        /* driver instrument binnacle behind the wheel */
        BR.mat = M_OPAQUE; BR.col = v3(0.015f, 0.015f, 0.018f);
        box(v3(-0.56f, 1.00f, 0.68f), v3(-0.24f, 1.11f, 0.74f));
        lamp_quad(v3(-0.40f, 1.055f, 0.675f), 0.14f, 0.045f, v3_norm(v3(0, 0.25f, -1)), LAMP_SCREEN, v3(0.10f, 0.11f, 0.13f));
        lamp_quad(v3(-0.46f, 1.055f, 0.670f), 0.028f, 0.022f, v3_norm(v3(0, 0.25f, -1)), LAMP_SCREEN, v3(0.85f, 0.88f, 0.92f));
        /* sleek frameless rear-view mirror */
        BR.col = v3(0.02f, 0.02f, 0.02f);
        tube(v3(0.02f, 1.70f, 0.42f), v3(0.02f, 1.64f, 0.36f), 0.008f, 0.007f, 5, 1);
        box(v3(-0.09f, 1.60f, 0.33f), v3(0.13f, 1.655f, 0.36f));
        BR.col = v3(0.03f, 0.035f, 0.04f); BR.mat = M_OPAQUE; box(v3(-0.085f, 1.604f, 0.326f), v3(0.125f, 1.650f, 0.332f));
        BR.mat = M_OPAQUE;
    }
    /* seats (dark charcoal vegan leather) */
    for (int s = -1; s <= 1; s += 2) {
        BR.col = v3(0.10f, 0.10f, 0.105f);
        box(v3(s * 0.40f - 0.26f, 0.42f, -0.35f), v3(s * 0.40f + 0.26f, 0.61f, 0.14f));
        box(v3(s * 0.40f - 0.25f, 0.56f, -0.44f), v3(s * 0.40f + 0.25f, 1.28f, -0.32f));
        box(v3(s * 0.40f - 0.11f, 1.28f, -0.44f), v3(s * 0.40f + 0.11f, 1.44f, -0.35f));
    }
    BR.col = v3(0.095f, 0.095f, 0.10f); box(v3(-0.78f, 0.50f, -1.02f), v3(0.78f, 1.20f, -0.62f));
    BR.col = v3(0.06f, 0.06f, 0.065f);
    for (int s = -1; s <= 1; s += 2) box(v3(s * 0.88f - 0.02f, 0.55f, -1.00f), v3(s * 0.88f + 0.02f, 1.04f, 0.96f));
    /* steering wheel on the right (-x, RHD UK spec) */
    BR.col = v3(0.06f, 0.06f, 0.065f);
    { vec3 sw = v3(-0.38f, 1.08f, 0.46f);
      for (int k = 0; k < 20; k++) {
          float a0 = TAU * k / 20, a1 = TAU * (k + 1) / 20, rr = 0.17f;
          vec3 p0 = v3(sw.x + cosf(a0) * rr, sw.y + sinf(a0) * rr * 0.9f, sw.z + sinf(a0) * rr * 0.35f);
          vec3 p1 = v3(sw.x + cosf(a1) * rr, sw.y + sinf(a1) * rr * 0.9f, sw.z + sinf(a1) * rr * 0.35f);
          tube(p0, p1, 0.017f, 0.017f, 5, 1);
      }
      tube(v3(sw.x - 0.16f, sw.y, sw.z), v3(sw.x + 0.16f, sw.y, sw.z), 0.016f, 0.016f, 5, 1);
      tube(v3(sw.x, sw.y, sw.z), v3(sw.x, sw.y - 0.15f, sw.z - 0.05f), 0.016f, 0.016f, 5, 1);
      blob(sw, 0.062f, 0.058f, 0.038f, 4, 6, 0, 1);
      tube(v3(sw.x, sw.y - 0.04f, sw.z + 0.04f), v3(sw.x, sw.y - 0.09f, sw.z + 0.32f), 0.035f, 0.042f, 6, 1); }

    /* sleek flat wiper blade */
    BR.m = &vm->wiper; br_reset(); BR.layer = 0; BR.mat = M_OPAQUE; BR.col = v3(0.03f, 0.03f, 0.035f);
    box(v3(0.0f, -0.004f, -0.003f), v3(0.58f, 0.004f, 0.003f));
    box(v3(0.30f, -0.005f, -0.004f), v3(0.60f, 0.005f, 0.004f));

    build_wheel(vm, vm->wheel_r, 0.275f, 0);
}
static void build_hatch(void) {
    vmodel *vm = &VM[VT_HATCH];
    vm->len = 4.15f; vm->wid = 1.78f; vm->hgt = 1.48f; vm->track = 1.52f; vm->wheel_r = 0.31f; vm->front_axle = 1.30f; vm->rear_axle = -1.25f;
    vm->paint = v3(0.5f, 0.5f, 0.5f);
    static const float top[] = { 0.0f, 1.0f, 0.04f, 1.30f, 0.12f, 1.44f, 0.50f, 1.48f, 0.60f, 1.38f, 0.72f, 1.00f, 0.85f, 0.91f, 1.0f, 0.68f };
    static const float belt[] = { 0.0f, 0.95f, 0.20f, 0.98f, 0.70f, 0.94f, 0.85f, 0.86f, 1.0f, 0.64f };
    static const float bot[] = { 0.0f, 0.36f, 0.08f, 0.22f, 0.92f, 0.22f, 1.0f, 0.32f };
    static const float wid[] = { 0.0f, 0.78f, 0.06f, 0.87f, 0.85f, 0.88f, 1.0f, 0.74f };
    static const float roofw[] = { 0.0f, 0.62f, 0.20f, 0.72f, 0.60f, 0.74f, 1.0f, 0.60f };
    carprof cp = { top, belt, bot, wid, roofw, 8, 5, 4, 4, 4, vm->len, 0.08f, 0.70f, 0.60f, 0.73f, 0.03f, 0.10f, 1,
                   vm->rear_axle, vm->front_axle, vm->wheel_r + 0.055f, vm->wheel_r, 0 };
    loft_body(vm, &cp, vm->paint);
    /* dark wheel-well housings */
    BR.m = &vm->body; BR.mat = M_OPAQUE; BR.layer = 0; BR.col = v3(0.025f, 0.025f, 0.028f);
    for (int ax = 0; ax < 2; ax++) {
        float zc = ax ? vm->front_axle : vm->rear_axle, yc = vm->wheel_r, R0 = cp.arch_r - 0.005f;
        float xw = 0.85f;
        for (int k = 0; k < 12; k++) {
            float a0 = PI * k / 12, a1 = PI * (k + 1) / 12;
            vec3 p0 = v3(-xw, yc + sinf(a0) * R0, zc + cosf(a0) * R0), p1 = v3(xw, yc + sinf(a0) * R0, zc + cosf(a0) * R0);
            vec3 p2 = v3(xw, yc + sinf(a1) * R0, zc + cosf(a1) * R0), p3 = v3(-xw, yc + sinf(a1) * R0, zc + cosf(a1) * R0);
            vec3 n0 = v3(0, -sinf(a0), -cosf(a0)), n1 = v3(0, -sinf(a1), -cosf(a1));
            tri_n(p0, p1, p2, n0, n0, n1, 0, 0, 1, 0, 1, 1); tri_n(p0, p2, p3, n0, n1, n1, 0, 0, 1, 1, 0, 1);
            tri_n(p0, p2, p1, n0, n1, n0, 0, 0, 1, 1, 1, 0); tri_n(p0, p3, p2, n0, n1, n1, 0, 0, 0, 1, 1, 1);
        }
    }
    float fz = vm->len * 0.5f;
    /* dark front grille, lower valance & wing mirrors */
    box(v3(-0.46f, 0.54f, fz - 0.05f), v3(0.46f, 0.68f, fz + 0.02f));
    box(v3(-0.56f, 0.28f, -fz - 0.01f), v3(0.56f, 0.40f, -fz + 0.08f));
    for (int s = -1; s <= 1; s += 2) {
        box(v3(s * 0.88f - 0.04f, 0.96f, 0.46f), v3(s * 0.88f + 0.04f, 1.04f, 0.56f));
        lamp_quad(v3(s * 0.56f, 0.76f, fz - 0.06f), 0.14f, 0.05f, v3_norm(v3(s * 0.35f, 0.1f, 1)), LAMP_HEAD, v3(1, 1, 1));
        lamp_quad(v3(s * 0.60f, 0.94f, -fz + 0.01f), 0.10f, 0.06f, v3_norm(v3(s * 0.25f, 0, -1)), LAMP_TAIL, v3(1, 0.05f, 0.03f));
    }
    /* UK number plates: white front, yellow rear */
    plate_quad(v3(0.0f, 0.42f,  fz + 0.035f), 0.24f, 0.052f, v3(0, 0,  1), 2);
    plate_quad(v3(0.0f, 0.62f, -fz - 0.035f), 0.24f, 0.052f, v3(0, 0, -1), 3);
    build_wheel(vm, vm->wheel_r, 0.21f, 1);
}
static void boxv(vec3 a, vec3 b, vec3 col, int mat) { BR.col = col; BR.mat = mat; BR.layer = 0; box(a, b); }
static void build_van(void) {
    vmodel *vm = &VM[VT_VAN];
    vm->len = 5.3f; vm->wid = 2.0f; vm->hgt = 2.3f; vm->track = 1.72f; vm->wheel_r = 0.35f; vm->front_axle = 1.65f; vm->rear_axle = -1.6f;
    vm->paint = v3(0.92f, 0.92f, 0.9f);
    BR.m = &vm->body; br_reset(); BR.uvs = 1;
    vec3 P = vm->paint;
    boxv(v3(-0.98f, 0.36f, -2.65f), v3(0.98f, 2.30f, 1.00f), P, M_PAINT);     /* load box */
    boxv(v3(-0.96f, 0.36f, 1.00f), v3(0.96f, 1.10f, 2.58f), P, M_PAINT);      /* bonnet */
    /* raked cab: windscreen + side windows + twin rear door windows */
    BR.m = &vm->glass; BR.mat = M_GLASS; BR.col = v3(0.02f, 0.025f, 0.03f);
    quad_uv(v3(0.90f, 1.15f, 2.00f), v3(-0.90f, 1.15f, 2.00f), v3(-0.90f, 2.15f, 1.02f), v3(0.90f, 2.15f, 1.02f), 0, 0, 1, 1);
    for (int s = -1; s <= 1; s += 2) {
        float x = s * 0.985f;
        if (s > 0) quad_uv(v3(x, 1.20f, 0.30f), v3(x, 1.20f, 1.60f), v3(x, 1.95f, 1.10f), v3(x, 1.95f, 0.30f), 0, 0, 1, 1);
        else quad_uv(v3(x, 1.20f, 1.60f), v3(x, 1.20f, 0.30f), v3(x, 1.95f, 0.30f), v3(x, 1.95f, 1.10f), 0, 0, 1, 1);
        /* twin rear barn-door windows */
        float wx0 = s * 0.10f, wx1 = s * 0.80f;
        if (s > 0) quad_uv(v3(wx1, 1.38f, -2.66f), v3(wx0, 1.38f, -2.66f), v3(wx0, 2.05f, -2.66f), v3(wx1, 2.05f, -2.66f), 0, 0, 1, 1);
        else quad_uv(v3(wx0, 1.38f, -2.66f), v3(wx1, 1.38f, -2.66f), v3(wx1, 2.05f, -2.66f), v3(wx0, 2.05f, -2.66f), 0, 0, 1, 1);
    }
    BR.m = &vm->body;
    BR.mat = M_PAINT; BR.col = P;
    quad_uv(v3(0.96f, 1.10f, 2.58f), v3(-0.96f, 1.10f, 2.58f), v3(-0.96f, 1.15f, 2.00f), v3(0.96f, 1.15f, 2.00f), 0, 0, 1, 1);
    for (int s = -1; s <= 1; s += 2) { float x = s * 0.97f;
        if (s > 0) quad_uv(v3(x, 1.10f, 1.00f), v3(x, 1.10f, 2.58f), v3(x, 1.15f, 2.00f), v3(x, 2.20f, 1.00f), 0, 0, 1, 1);
        else quad_uv(v3(x, 1.10f, 2.58f), v3(x, 1.10f, 1.00f), v3(x, 2.20f, 1.00f), v3(x, 1.15f, 2.00f), 0, 0, 1, 1); }
    boxv(v3(-1.00f, 0.30f, 2.48f), v3(1.00f, 0.62f, 2.66f), v3(0.12f, 0.12f, 0.13f), M_OPAQUE);   /* bumper */
    boxv(v3(-0.58f, 0.66f, 2.56f), v3(0.58f, 0.96f, 2.62f), v3(0.07f, 0.07f, 0.08f), M_OPAQUE);   /* grille */
    boxv(v3(-1.00f, 0.30f, -2.72f), v3(1.00f, 0.56f, -2.60f), v3(0.12f, 0.12f, 0.13f), M_OPAQUE); /* rear step */
    boxv(v3(-0.015f, 0.56f, -2.665f), v3(0.015f, 2.28f, -2.64f), v3(0.12f, 0.12f, 0.12f), M_OPAQUE); /* rear door seam */
    /* black side rubbing strips & big van wing mirrors */
    for (int s = -1; s <= 1; s += 2) {
        boxv(v3(s * 0.98f - 0.02f, 0.52f, -2.55f), v3(s * 0.98f + 0.02f, 0.64f, 1.95f), v3(0.12f, 0.12f, 0.13f), M_OPAQUE);
        boxv(v3(s * 1.07f - 0.05f, 1.32f, 1.32f), v3(s * 1.07f + 0.05f, 1.62f, 1.44f), v3(0.08f, 0.08f, 0.09f), M_OPAQUE);
        lamp_quad(v3(s * 0.75f, 0.90f, 2.60f), 0.15f, 0.075f, v3(0, 0, 1), LAMP_HEAD, v3(1, 1, 1));
        lamp_quad(v3(s * 0.88f, 0.92f, -2.665f), 0.07f, 0.18f, v3(0, 0, -1), LAMP_TAIL, v3(1, 0.05f, 0.03f));
    }
    plate_quad(v3(0.0f, 0.48f,  2.675f), 0.25f, 0.054f, v3(0, 0,  1), 2);
    plate_quad(v3(0.0f, 0.76f, -2.675f), 0.25f, 0.054f, v3(0, 0, -1), 3);
    build_wheel(vm, vm->wheel_r, 0.23f, 1);
}
static void build_tractor(void) {
    vmodel *vm = &VM[VT_TRACTOR];
    vm->len = 4.4f; vm->wid = 2.3f; vm->hgt = 3.0f; vm->track = 1.9f; vm->wheel_r = 0.50f; vm->rear_wheel_r = 0.85f; vm->front_axle = 1.30f; vm->rear_axle = -0.95f;
    vm->paint = rgb(46, 110, 50);
    BR.m = &vm->body; br_reset();
    vec3 P = vm->paint, D = v3(0.10f, 0.10f, 0.11f);
    boxv(v3(-0.46f, 0.85f, -0.35f), v3(0.46f, 1.66f, 2.08f), P, M_PAINT);              /* engine bonnet */
    boxv(v3(-0.50f, 0.55f, -1.25f), v3(0.50f, 1.10f, 0.35f), D, M_OPAQUE);             /* chassis */
    boxv(v3(-0.42f, 0.94f, 2.08f), v3(0.42f, 1.56f, 2.18f), v3(0.08f, 0.08f, 0.08f), M_OPAQUE); /* grille */
    boxv(v3(-0.44f, 0.62f, 2.05f), v3(0.44f, 0.92f, 2.38f), v3(0.16f, 0.16f, 0.17f), M_OPAQUE); /* front ballast weights */
    /* vertical exhaust stack */
    BR.col = D; BR.mat = M_OPAQUE;
    tube(v3(0.50f, 1.10f, 0.72f), v3(0.54f, 2.82f, 0.68f), 0.055f, 0.048f, 8, 1);
    /* cab floor, curved rear mudguards over the huge rear tyres, pillars & roof */
    boxv(v3(-0.76f, 1.12f, -1.35f), v3(0.76f, 1.26f, 0.20f), P, M_PAINT);
    for (int s = -1; s <= 1; s += 2) {
        boxv(v3(s * 0.96f - 0.22f, 1.72f, -1.68f), v3(s * 0.96f + 0.22f, 1.84f, -0.22f), P, M_PAINT); /* rear mudguard top */
        boxv(v3(s * 0.96f - 0.22f, 1.15f, -1.78f), v3(s * 0.96f + 0.22f, 1.78f, -1.66f), D, M_OPAQUE); /* mudflap */
    }
    for (int s = -1; s <= 1; s += 2) for (int f = 0; f < 2; f++) {
        float z = f ? 0.15f : -1.30f;
        boxv(v3(s * 0.72f - 0.04f, 1.20f, z - 0.04f), v3(s * 0.72f + 0.04f, 2.85f, z + 0.04f), D, M_OPAQUE);
    }
    boxv(v3(-0.82f, 2.82f, -1.42f), v3(0.82f, 2.98f, 0.28f), P, M_PAINT);              /* cab roof */
    /* seat & steering column inside cab */
    boxv(v3(-0.24f, 1.26f, -0.95f), v3(0.24f, 1.92f, -0.68f), D, M_OPAQUE);
    BR.m = &vm->glass; BR.mat = M_GLASS; BR.col = v3(0.03f, 0.04f, 0.04f);
    quad_uv(v3(0.72f, 1.26f, 0.18f), v3(-0.72f, 1.26f, 0.18f), v3(-0.72f, 2.82f, 0.18f), v3(0.72f, 2.82f, 0.18f), 0, 0, 1, 1);
    quad_uv(v3(-0.72f, 1.26f, -1.33f), v3(0.72f, 1.26f, -1.33f), v3(0.72f, 2.82f, -1.33f), v3(-0.72f, 2.82f, -1.33f), 0, 0, 1, 1);
    for (int s = -1; s <= 1; s += 2) { float x = s * 0.73f;
        if (s > 0) quad_uv(v3(x, 1.26f, -1.30f), v3(x, 1.26f, 0.15f), v3(x, 2.82f, 0.15f), v3(x, 2.82f, -1.30f), 0, 0, 1, 1);
        else quad_uv(v3(x, 1.26f, 0.15f), v3(x, 1.26f, -1.30f), v3(x, 2.82f, -1.30f), v3(x, 2.82f, 0.15f), 0, 0, 1, 1); }
    BR.m = &vm->body;
    for (int s = -1; s <= 1; s += 2) {
        lamp_quad(v3(s * 0.30f, 1.24f, 2.19f), 0.08f, 0.08f, v3(0, 0, 1), LAMP_HEAD, v3(1, 0.96f, 0.85f));
        lamp_quad(v3(s * 0.92f, 1.78f, -1.70f), 0.08f, 0.06f, v3(0, 0, -1), LAMP_TAIL, v3(1, 0.05f, 0.03f));
    }
    lamp_quad(v3(0, 3.02f, -0.50f), 0.08f, 0.08f, v3(0, 1, 0), LAMP_IND, v3(1, 0.6f, 0.1f));   /* amber roof beacon */
    plate_quad(v3(0.0f, 2.90f, -1.435f), 0.22f, 0.050f, v3(0, 0, -1), 3);
    build_wheel(vm, vm->wheel_r, 0.34f, 2);
}
static void build_4x4(void) {
    vmodel *vm = &VM[VT_4X4];
    vm->len = 4.5f; vm->wid = 1.9f; vm->hgt = 2.0f; vm->track = 1.58f; vm->wheel_r = 0.40f; vm->front_axle = 1.35f; vm->rear_axle = -1.20f;
    vm->paint = rgb(40, 66, 50);
    BR.m = &vm->body; br_reset();
    vec3 P = vm->paint;
    boxv(v3(-0.92f, 0.50f, -2.10f), v3(0.92f, 1.25f, 2.15f), P, M_PAINT);
    boxv(v3(-0.88f, 1.25f, -2.05f), v3(0.88f, 1.95f, 0.65f), v3(0.92f, 0.92f, 0.88f), M_PAINT);   /* white Defender roof */
    BR.m = &vm->glass; BR.mat = M_GLASS; BR.col = v3(0.02f, 0.025f, 0.03f);
    quad_uv(v3(0.86f, 1.28f, 0.70f), v3(-0.86f, 1.28f, 0.70f), v3(-0.86f, 1.90f, 0.60f), v3(0.86f, 1.90f, 0.60f), 0, 0, 1, 1);
    for (int s = -1; s <= 1; s += 2) { float x = s * 0.89f;
        if (s > 0) quad_uv(v3(x, 1.32f, -1.90f), v3(x, 1.32f, 0.55f), v3(x, 1.85f, 0.55f), v3(x, 1.85f, -1.90f), 0, 0, 1, 1);
        else quad_uv(v3(x, 1.32f, 0.55f), v3(x, 1.32f, -1.90f), v3(x, 1.85f, -1.90f), v3(x, 1.85f, 0.55f), 0, 0, 1, 1); }
    BR.m = &vm->body;
    boxv(v3(-0.95f, 0.40f, 2.10f), v3(0.95f, 0.60f, 2.30f), v3(0.08f, 0.08f, 0.08f), M_OPAQUE);
    boxv(v3(-0.50f, 0.75f, 2.15f), v3(0.50f, 1.15f, 2.19f), v3(0.10f, 0.10f, 0.10f), M_OPAQUE);
    BR.col = v3(0.08f, 0.08f, 0.08f); BR.mat = M_OPAQUE; tube(v3(0, 0.90f, -2.10f), v3(0, 0.90f, -2.35f), 0.38f, 0.38f, 12, 1);   /* rear spare wheel */
    for (int s = -1; s <= 1; s += 2) {
        /* black Defender wheel-arch eyebrows & wing mirrors */
        boxv(v3(s * 0.95f - 0.04f, 0.88f, 0.92f), v3(s * 0.95f + 0.04f, 0.96f, 1.78f), v3(0.06f, 0.06f, 0.06f), M_OPAQUE);
        boxv(v3(s * 0.95f - 0.04f, 0.88f, -1.62f), v3(s * 0.95f + 0.04f, 0.96f, -0.78f), v3(0.06f, 0.06f, 0.06f), M_OPAQUE);
        boxv(v3(s * 0.98f - 0.04f, 1.32f, 0.62f), v3(s * 0.98f + 0.04f, 1.50f, 0.72f), v3(0.08f, 0.08f, 0.08f), M_OPAQUE);
        lamp_quad(v3(s * 0.70f, 0.95f, 2.19f), 0.095f, 0.095f, v3(0, 0, 1), LAMP_HEAD, v3(1, 0.98f, 0.92f));
        lamp_quad(v3(s * 0.84f, 0.95f, -2.11f), 0.05f, 0.12f, v3(0, 0, -1), LAMP_TAIL, v3(1, 0.05f, 0.03f));
    }
    plate_quad(v3(0.0f, 0.50f,  2.315f), 0.24f, 0.052f, v3(0, 0,  1), 2);
    plate_quad(v3(0.55f, 0.64f, -2.115f), 0.22f, 0.048f, v3(0, 0, -1), 3);
    build_wheel(vm, vm->wheel_r, 0.26f, 1);
}
static void build_models(void) {
    for (int t = 0; t < NTT; t++) build_tree(t);
    build_modelx(); build_hatch(); build_van(); build_tractor(); build_4x4();
}
