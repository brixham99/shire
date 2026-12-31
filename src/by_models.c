/* by_models.c - crafted meshes: six hedgerow / woodland trees (three LODs each), the red Model X (body, glass, lamps,
 * interior, wipers, wheels) and the lane traffic: a hatchback, a white van, a tractor and a Land Rover-ish 4x4.
 * Everything is built from the brush in by_core.h at start-up. Vehicle local space: +z forward, +x left, y up. */

/* ---------------------------------------------------------------- trees */
#define NTREELOD 4
typedef struct { mesh m[NTREELOD]; int cut[NTREELOD]; float h; } ttemplate;
static ttemplate TT[NTT];
static void canopy_cards(vec3 c, float rx, float ry, float rz, int n, int tile, float size, vec3 col, uint32_t seed) {
    int sl = BR.layer, sm = BR.mat; BR.layer = L_TREELEAF; BR.mat = M_CARD;
    for (int i = 0; i < n; i++) {
        uint32_t h = ihash(i, seed, 400);
        /* evenly distributed sprays avoid bare patches and dense knots */
        float u = TAU * (i * 0.618034f + (seed & 255) / 255.f);
        float yy = 1.0f - 1.65f * ((i + .5f) / n);
        float rr = sqrtf(fmaxf(0,1-yy*yy));
        vec3 d = v3(cosf(u)*rr, yy, sinf(u)*rr);
        float depth = .88f + .25f * ((h >> 10) & 1023) / 1023.f;
        vec3 p = v3(c.x + d.x * rx * depth, c.y + d.y * ry * depth, c.z + d.z * rz * depth);
        float s = size * (1.08f + ((h >> 20) & 255) / 255.f * .40f);
        vec3 tangent=v3_norm(v3_cross(d,fabsf(d.y)>.94f?v3(1,0,0):v3(0,1,0)));
        vec3 bit=v3_norm(v3_cross(d,tangent));
        float ang=TAU*(h&1023)/1023.f;
        vec3 t=v3_add(v3_scale(tangent,cosf(ang)),v3_scale(bit,sinf(ang)));
        vec3 q=v3_norm(v3_cross(d,t));
        /* mostly tangential leaf sprays, tilted slightly to give the crown depth */
        vec3 up=v3_scale(v3_norm(v3_add(t,v3_scale(d,.28f))),s);
        vec3 sd=v3_scale(q,s*1.12f);
        float k=.78f+.38f*(d.y*.5f+.5f);
        BR.col=v3_scale(col,k);
        BR.wind=.6f;
        card(v3_sub(p,v3_scale(up,.5f)),up,sd,tile,d);
    }
    BR.layer=sl;BR.mat=sm;BR.wind=0;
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
    for (int lod = 0; lod < NTREELOD; lod++) {
        mesh *m = &TT[type].m[lod]; BR.m = m; br_reset();
        uint32_t seed = 900 + type * 17;
        BR.layer = L_BARK; BR.mat = M_OPAQUE; BR.col = P.bark;
        int sides = lod == 0 ? 9 : lod == 1 ? 6 : 4;
        vec3 fork = v3(0.08f, P.trunk_h, 0.04f);
        tube(v3(0, -0.4f, 0), fork, P.trunk_r * 1.25f, P.trunk_r * 0.85f, sides, 0.3f);
        if (lod < 3) tube(fork, v3(0, lerpf(P.trunk_h, P.cy, lod == 2 ? 0.55f : 0.8f), 0), P.trunk_r * 0.85f, P.trunk_r * (lod == 2 ? 0.42f : 0.3f), sides, 0.3f);   /* the leader */
        if (lod == 0) for (int k = 0; k < 5; k++) {
            float a = TAU * k / 5.0f + type * .7f;
            float reach = P.trunk_r * (2.5f + .4f * (k % 3));
            tube(v3(cosf(a) * reach, -.22f, sinf(a) * reach),
                 v3(cosf(a) * P.trunk_r * .25f, .65f + .15f * (k % 2), sinf(a) * P.trunk_r * .25f),
                 P.trunk_r * .16f, P.trunk_r * .68f, 6, .3f);
        }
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
        if (lod == 3) {   /* very far & shadow: compact solid crown dome + 3 shoulder masses, no cards */
            BR.col = v3_scale(P.leaf, .68f);
            blob(v3(0, P.cy, 0), P.rx * .86f, P.ry * .88f, P.rx * .86f, 4, 6, .20f, seed);
            for (int k = 0; k < 3; k++) {
                int ci = (1 + k * 4) % P.clumps;
                if (ci == 0) ci = 1;
                BR.col = v3_scale(P.leaf, .72f + .06f * k);
                float r = cr[ci] * 1.28f;
                vec3 c = cc[ci];
                c.x *= 1.05f; c.z *= 1.05f;
                blob(c, r * 0.96f, r * (P.droop > 0 ? 1.22f : 0.78f), r * 0.88f, 3, 6, .28f, seed + ci + k);
            }
        } else if (lod == 2) {   /* far: overlapping crown masses with an uneven outline */
            BR.col = v3_scale(P.leaf, .62f);
            blob(v3(0, P.cy, 0), P.rx * .74f, P.ry * .80f, P.rx * .74f, 4, 6, .18f, seed);
            for (int k = 0; k < 4; k++) {
                int ci = (1 + k * 3) % P.clumps;
                if (ci == 0) ci = 1;
                BR.col = v3_scale(P.leaf, .68f + .06f * (k % 4));
                float r = cr[ci] * (1.14f + 0.16f * (k % 3));
                vec3 c = cc[ci];
                c.x *= 1.10f; c.z *= 1.10f;
                blob(c, r * (0.94f + 0.10f * (k % 2)), r * (P.droop > 0 ? 1.25f : 0.74f + 0.12f * (k % 3)), r * (0.82f + 0.10f * (k & 1)), 4, 6, .32f, seed + ci + k);
            }
        } else for (int k = 0; k < P.clumps; k++) {
            if (lod == 1 && k > 0 && (k % 3) == 2) continue;
            uint32_t h = ihash(k, seed, 402);
            float r = cr[k] * (lod == 1 ? 1.14f : 1.0f);
            /* self-shading: clumps low and inside the crown are darker */
            float up = clampf((cc[k].y - (P.cy - P.ry)) / (P.ry * 2.0f), 0, 1);
            float out = clampf(v3_len(v3_sub(cc[k], C)) / fmaxf(P.rx, P.ry), 0, 1);
            float sh = 0.5f + 0.35f * up + 0.2f * out;
            BR.col = v3_scale(P.leaf, sh * (0.9f + 0.2f * ((h >> 8) & 255) / 255.f));
            int la = lod == 0 ? 7 : 4, lo = lod == 0 ? 10 : 6;
            float ry = P.droop > 0 ? r * 1.2f : r * 0.85f;
            vec3 c = cc[k]; if (P.droop > 0) c.y -= r * 0.25f;
            float core = lod == 0 ? .94f : .92f;
            blob(c, r * core, ry * core, r * core, la, lo, 0.18f, seed + k);
            cc[k] = c;
        }
        /* smooth foliage normals toward outward crown shell so canopies read as soft leafy domes, not faceted polygons */
        for (int i = 0; i < m->n; i++) {
            V *v = &m->v[i]; if (v->m[1] != M_FOLIAGE) continue;
            vec3 rad = v3_norm(v3((v->p[0]) / P.rx, (v->p[1] - P.cy) / P.ry + 0.25f, (v->p[2]) / P.rx));
            vec3 fn = v3_norm(v3(v->n[0] * 0.52f + rad.x * 0.48f, v->n[1] * 0.52f + rad.y * 0.48f, v->n[2] * 0.52f + rad.z * 0.48f));
            v->n[0] = fn.x; v->n[1] = fn.y; v->n[2] = fn.z;
        }
        /* the solid part is drawn back-face culled; the leaf cards after it, two-sided */
        TT[type].cut[lod] = m->n;
        if (lod < 2) for (int k = 0; k < P.clumps; k++) {
            if (lod == 1 && (k % 2)) continue;
            float r = cr[k];
            float ry = P.droop > 0 ? r * 1.2f : r * 0.85f;
            if (lod == 0) canopy_cards(cc[k], r * 1.08f, ry * 1.08f, r * 1.08f, type == T_THORN ? 26 : 34, P.tile, ((type == T_THORN ? .95f : 1.16f) * (r / 2.2f + .45f) * .72f + .25f) * .56f, P.leaf, seed * 31 + k);
            else canopy_cards(cc[k], r * 1.06f, ry * 1.06f, r * 1.06f, 8, P.tile, r * .76f, P.leaf, seed * 31 + k);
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

/* Natural cubic spline: continuous curvature avoids the ribbed reflections caused
 * by easing to a zero tangent at every Model X profile point. */
static float mx_spline(const float *pts, int n, float u) {
    float m[32] = {0}, c[32] = {0};
    for (int i = 1; i < n - 1; i++) {
        float a = pts[i * 2] - pts[i * 2 - 2], b = pts[i * 2 + 2] - pts[i * 2];
        float da = (pts[i * 2 + 1] - pts[i * 2 - 1]) / a;
        float db = (pts[i * 2 + 3] - pts[i * 2 + 1]) / b;
        float den = 2.0f * (a + b) - a * c[i - 1];
        c[i] = b / den;
        m[i] = (6.0f * (db - da) - a * m[i - 1]) / den;
    }
    for (int i = n - 2; i > 0; i--) m[i] -= c[i] * m[i + 1];
    int i = 0;
    while (i < n - 2 && u > pts[(i + 1) * 2]) i++;
    float h = pts[i * 2 + 2] - pts[i * 2];
    float A = (pts[i * 2 + 2] - u) / h, B = 1.0f - A;
    return A * pts[i * 2 + 1] + B * pts[i * 2 + 3] +
           ((A * A * A - A) * m[i] + (B * B * B - B) * m[i + 1]) * h * h / 6.0f;
}
static float mx_curve(const float *pts, int n, float u) {
    if (u <= pts[0]) return pts[1];
    if (u >= pts[(n - 1) * 2]) return pts[(n - 1) * 2 + 1];
    /* Keep long, straight sills and flanks flat near their transitions. */
    for (int i = 0; i < n - 1; i++) {
        float h = pts[i * 2 + 2] - pts[i * 2];
        if (h > .25f && fabsf(pts[i * 2 + 3] - pts[i * 2 + 1]) < 1e-5f && n <= 25) {
            float q[64]; int m = 0;
            for (int j = 0; j < n; j++) {
                q[m * 2] = pts[j * 2]; q[m * 2 + 1] = pts[j * 2 + 1]; m++;
                if (j == i) {
                    const float off[6] = {.025f, .05f, .09f, h - .09f, h - .05f, h - .025f};
                    for (int k = 0; k < 6; k++) {
                        q[m * 2] = pts[j * 2] + off[k];
                        q[m * 2 + 1] = pts[j * 2 + 1]; m++;
                    }
                }
            }
            return mx_spline(q, m, u);
        }
    }
    return mx_spline(pts, n, u);
}
static float car_curve(const carprof *cp, const float *pts, int n, float u) {
    return cp->pano_roof ? mx_curve(pts, n, u) : pw_lerp(pts, n, u);
}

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
/* Fore/aft curvature of the Model X fascias, shared by the body and its mounted details. */
static float mx_front_bulge(float y) {
    /* rounded nose: fullest around the lamp line, falling back over the bonnet lip and under the bumper */
    float upper = smoothstepf(0.66f, 0.90f, y);
    float lower = 1.0f - smoothstepf(0.30f, 0.50f, y);
    return 0.070f - 0.160f * upper - 0.080f * lower;
}
static float mx_rear_bulge(float y) {
    /* tail curves in toward the glass and tucks under the bumper */
    float upper = smoothstepf(0.95f, 1.25f, y);
    float lower = 1.0f - smoothstepf(0.33f, 0.55f, y);
    return 0.065f - 0.065f * upper - 0.100f * lower;
}
static float mx_fascia_z(int front, float x, float y) {
    float f = fminf(1.0f, fabsf(x) / (front ? 0.79f : 0.77f));
    float bulge = front ? mx_front_bulge(y) : mx_rear_bulge(y);
    return (front ? 1.0f : -1.0f) * (2.52f + bulge * cosf(f * PI * 0.5f));
}

/* A shaped panel projected onto the front or rear fascia. */
static void mx_panel(int front, float x0, float x1, float cy0, float cy1,
                     float h0, float h1, float off, int mat, int group, vec3 col, int rounded) {
    br_reset();
    BR.mat = mat; BR.layer = 0; BR.col = col;
    BR.emis = mat == M_LAMP ? group / 255.0f : 0;
    int N = 24, M = 4;
    vec3 P[25][5], normals[25][5];
    float sign = front ? 1.0f : -1.0f;
    for (int i = 0; i <= N; i++) {
        float t = (float)i / N;
        float x = lerpf(x0, x1, t);
        float edge = 1.0f;
        if (rounded) {
            float e = fminf(t, 1.0f - t);
            edge = sqrtf(fminf(1.0f, e / 0.16f));
        }
        for (int j = 0; j <= M; j++) {
            float v = -1.0f + 2.0f * j / M;
            float y = lerpf(cy0, cy1, t) + v * lerpf(h0, h1, t) * edge;
            P[i][j] = v3(x, y, mx_fascia_z(front, x, y) + sign * off);
            float dx = (mx_fascia_z(front, x + .002f, y) - mx_fascia_z(front, x - .002f, y)) / .004f;
            float dy = (mx_fascia_z(front, x, y + .002f) - mx_fascia_z(front, x, y - .002f)) / .004f;
            normals[i][j] = v3_norm(v3(-dx * sign, -dy * sign, sign));
        }
    }
    for (int i = 0; i < N; i++) for (int j = 0; j < M; j++) {
        vec3 a=P[i][j], b=P[i+1][j], c=P[i+1][j+1], d=P[i][j+1];
        vec3 na=normals[i][j], nb=normals[i+1][j], nc=normals[i+1][j+1], nd=normals[i][j+1];
        int positive_x = (x1 > x0);
        if ((front != 0) == positive_x) {
            tri_n(a,b,c,na,nb,nc,0,0,1,0,1,1); tri_n(a,c,d,na,nc,nd,0,0,1,1,0,1);
        } else {
            tri_n(a,c,b,na,nc,nb,0,0,1,1,1,0); tri_n(a,d,c,na,nd,nc,0,0,0,1,1,1);
        }
    }
    BR.emis = 0; BR.mat = M_OPAQUE;
}

typedef struct { float u, l; } mx_uv;
typedef struct { mx_uv p[12]; int n; } mx_poly;
static mx_poly mx_clip(mx_poly in, float a, float b, float c) {
    mx_poly out; out.n=0;
    for(int i=0;i<in.n;i++) {
        mx_uv p=in.p[i], q=in.p[(i+1)%in.n];
        float dp=a*p.u+b*p.l+c, dq=a*q.u+b*q.l+c;
        if(dp>=0) out.p[out.n++]=p;
        if((dp>=0)!=(dq>=0)) {
            float t=dp/(dp-dq);
            out.p[out.n++]=(mx_uv){lerpf(p.u,q.u,t),lerpf(p.l,q.l,t)};
        }
    }
    return out;
}
static vec3 mx_patch(vec3 a,vec3 b,vec3 c,vec3 d,float fu,float fl) {
    vec3 lo=v3_add(v3_scale(a,1-fl),v3_scale(b,fl));
    vec3 hi=v3_add(v3_scale(d,1-fl),v3_scale(c,fl));
    return v3_add(v3_scale(lo,1-fu),v3_scale(hi,fu));
}
static float mx_window_rear(float l) {
    /* rear quarter window: a gently raked, slightly curved trailing edge with rounded corners,
     * rising from the belt line to the roof rail instead of meeting in a mid-height point */
    /* smooth raked trailing edge: no forward hook where the glass meets the roof rail */
    float u = .214f - .030f * l - .006f * sinf(l * PI);
    float low = smoothstepf(.18f, 0.0f, l);
    u += .006f * low * low;
    return u;
}

/* Spatial hashing makes coincident-vertex normal smoothing linear in mesh size. */
static uint32_t mx_hash(int x,int y,int z) {
    return (uint32_t)x*73856093u ^ (uint32_t)y*19349663u ^ (uint32_t)z*83492791u;
}
static void smooth_car_normals_mode(mesh *m,int glass,float threshold,int shared);
static void smooth_car_normals(mesh *m,int glass,float threshold) {
    smooth_car_normals_mode(m,glass,threshold,0);
}
static void smooth_car_normals_mode(mesh *m,int glass,float threshold,int shared) {
    if(m->n<=0)return;
    int size=1; while(size<m->n*2)size*=2;
    int *head=malloc(sizeof(int)*size), *next=malloc(sizeof(int)*m->n);
    for(int i=0;i<size;i++)head[i]=-1;
    const float cell=.002f;
    for(int i=0;i<m->n;i++) {
        V *v=&m->v[i]; next[i]=-1;
        if(!glass && v->m[1]!=M_PAINT)continue;
        uint32_t h=mx_hash((int)floorf(v->p[0]/cell),(int)floorf(v->p[1]/cell),(int)floorf(v->p[2]/cell))&(size-1);
        next[i]=head[h];head[h]=i;
    }
    /* Read original normals so every coincident Model X vertex gets the same result. */
    float (*orig)[3]=NULL;
    if(shared) {
        orig=malloc(sizeof(*orig)*m->n);
        for(int i=0;i<m->n;i++)memcpy(orig[i],m->v[i].n,sizeof orig[i]);
    }
    for(int i=0;i<m->n;i++) {
        V *v=&m->v[i];if(!glass && v->m[1]!=M_PAINT)continue;
        int x=(int)floorf(v->p[0]/cell),y=(int)floorf(v->p[1]/cell),z=(int)floorf(v->p[2]/cell);
        float nx=0,ny=0,nz=0;
        for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++)for(int dz=-1;dz<=1;dz++) {
            uint32_t h=mx_hash(x+dx,y+dy,z+dz)&(size-1);
            for(int j=head[h];j>=0;j=next[j]) {
                V *w=&m->v[j];
                if(fabsf(w->p[0]-v->p[0])<1e-4f && fabsf(w->p[1]-v->p[1])<1e-4f && fabsf(w->p[2]-v->p[2])<1e-4f) {
                    const float *vn=shared?orig[i]:v->n, *wn=shared?orig[j]:w->n;
                    float d=wn[0]*vn[0]+wn[1]*vn[1]+wn[2]*vn[2];
                    if(d>threshold){nx+=wn[0];ny+=wn[1];nz+=wn[2];}
                }
            }
        }
        float l=sqrtf(nx*nx+ny*ny+nz*nz);
        if(l>0){v->n[0]=nx/l;v->n[1]=ny/l;v->n[2]=nz/l;}
    }
    free(orig);free(head);free(next);
}

/* Mirror the last cross-section control point so both halves meet smoothly at the crown. */
static vec3 mx_sec(const vec3 *S, int k, float t, int np) {
    vec3 p[4];
    for (int j = 0; j < 4; j++) {
        int q = k - 1 + j;
        if (q >= np) { p[j] = S[np - 2]; p[j].x = -p[j].x; }
        else p[j] = S[q < 0 ? 0 : q];
    }
    return cr_eval(p[0], p[1], p[2], p[3], t);
}
static vec3 mx_sec_at(const vec3 *S, float k, int np) {
    if (k < 0) k = 0;
    if (k > np - 1) {
        vec3 p = mx_sec_at(S, 2 * (np - 1) - k, np);
        p.x = -p.x;
        return p;
    }
    int i = (int)k;
    if (i >= np - 1) return S[np - 1];
    return mx_sec(S, i, k - i, np);
}

/* Shared tangent normal across paint, glass and clipped window boundaries. */
static vec3 mx_loft_normal(const vec3 S[][12], const float *U, int ns, int i, float k, int side) {
    vec3 du;
    if (i == 0 || i == ns) {
        int dir = i == 0 ? 1 : -1;
        int i1 = i + dir, i2 = i + 2 * dir;
        float h1 = U[i1] - U[i], h2 = U[i2] - U[i];
        vec3 p0 = mx_sec_at(S[i], k, 12);
        vec3 d1 = v3_scale(v3_sub(mx_sec_at(S[i1], k, 12), p0), 1.0f / h1);
        vec3 d2 = v3_scale(v3_sub(mx_sec_at(S[i2], k, 12), p0), 1.0f / h2);
        du = v3_scale(v3_sub(v3_scale(d1, h2), v3_scale(d2, h1)), 1.0f / (h2 - h1));
    } else {
        float h0 = U[i] - U[i - 1], h1 = U[i + 1] - U[i];
        vec3 p1 = mx_sec_at(S[i], k, 12);
        vec3 d0 = v3_scale(v3_sub(p1, mx_sec_at(S[i - 1], k, 12)), 1.0f / h0);
        vec3 d1 = v3_scale(v3_sub(mx_sec_at(S[i + 1], k, 12), p1), 1.0f / h1);
        du = v3_scale(v3_add(v3_scale(d0, h1), v3_scale(d1, h0)), 1.0f / (h0 + h1));
    }
    vec3 dv = v3_sub(mx_sec_at(S[i], fminf(k + .06f, 11.06f), 12),
                     mx_sec_at(S[i], fmaxf(k - .06f, 0), 12));
    vec3 n = v3_norm(v3_cross(dv, du));
    n.x *= side;
    return n;
}

static void loft_body(vmodel *vm, const carprof *cp, vec3 paint) {
    enum { MAXNS = 96, NP = 12 };
    const int NS = cp->pano_roof ? MAXNS : 80;
    vec3 S[MAXNS + 1][NP]; float U[MAXNS + 1];
    for (int i = 0; i <= NS; i++) {
        float u = (float)i / NS;
        /* concentrate Model X sections near the curved nose and tail */
        if (cp->pano_roof) u -= .030f * sinf(TAU * u);
        U[i] = u;
        float z = (u - 0.5f) * cp->len;
        float yt = car_curve(cp, cp->top, cp->ntop, u), yb = car_curve(cp, cp->bot, cp->nbot, u), ys = fminf(car_curve(cp, cp->belt, cp->nbelt, u), yt - 0.02f);
        float w = car_curve(cp, cp->wid, cp->nwid, u), wr = car_curve(cp, cp->roofw, cp->nroofw, u);
        float g = smoothstepf(0.04f, 0.30f, yt - ys);
        if (cp->arch_r > 0) for (int a = 0; a < 2; a++) {   /* the sill rises cleanly over each wheel */
            float dz = z - (a ? cp->ax1 : cp->ax0);
            if (fabsf(dz) < cp->arch_r) yb = fmaxf(yb, cp->arch_y + sqrtf(cp->arch_r * cp->arch_r - dz * dz));
        }
        /* plan-view rounding: smooth aerodynamic nose and tail */
        float endr = fminf(u, 1 - u), pinch = 1.0f - (cp->pano_roof ? 0.08f : 0.12f) * (1.0f - smoothstepf(0.0f, cp->pano_roof ? 0.20f : 0.14f, endr));
        float lo = fminf(yb + 0.24f, ys - 0.10f); if (lo < yb + 0.04f) lo = yb + 0.04f;
        S[i][0] = v3(w * 0.84f, yb, z);
        S[i][1] = v3(w * 0.95f, fminf(yb + 0.07f, lerpf(yb, lo, 0.55f)), z);   /* over the arch tops the sill rises past the next ring, which folded the black cladding into dark slivers */
        S[i][2] = v3(w * 0.995f, lo, z);
        S[i][3] = v3(w * 1.015f, lerpf(lo, ys, 0.52f), z);
        S[i][4] = v3(w * 0.995f * pinch, ys - 0.06f, z);
        S[i][5] = v3(w * 0.955f * pinch, ys, z);
        S[i][6] = v3(lerpf(w * 0.94f, wr * 1.05f, g * 0.55f) * pinch, ys + (yt - ys) * 0.48f, z);
        S[i][7] = v3(lerpf(w * 0.89f, wr * 1.01f, g) * pinch, ys + (yt - ys) * 0.87f, z);
        S[i][8] = v3(lerpf(w * 0.82f, wr * 0.92f, g) * pinch, fmaxf(yt - 0.024f, lerpf(ys + (yt - ys) * 0.87f, yt - 0.010f, 0.45f)), z);
        S[i][9] = v3(lerpf(w * 0.54f, wr * 0.62f, g) * pinch, yt - 0.010f, z);
        S[i][10] = v3(lerpf(w * 0.26f, wr * 0.30f, g) * pinch, yt - 0.002f, z);
        S[i][11] = v3(0, yt + 0.003f, z);
        if (cp->pano_roof) {
            /* Spread the end taper down the lower flank to avoid a dented shoulder. */
            S[i][2].x *= lerpf(1.0f, pinch, .35f);
            S[i][3].x *= lerpf(1.0f, pinch, .72f);
        }
    }
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 0; i < NS; i++) for (int k = 0; k < NP - 1; k++) for (int sub = 0; sub < 3; sub++) {
            float t0 = sub / 3.0f, t1 = (sub + 1) / 3.0f;
            vec3 a = cp->pano_roof ? mx_sec(S[i], k, t0, NP) : sec_pt(S[i], k, t0, NP);
            vec3 b = cp->pano_roof ? mx_sec(S[i], k, t1, NP) : sec_pt(S[i], k, t1, NP);
            vec3 d = cp->pano_roof ? mx_sec(S[i + 1], k, t0, NP) : sec_pt(S[i + 1], k, t0, NP);
            vec3 c = cp->pano_roof ? mx_sec(S[i + 1], k, t1, NP) : sec_pt(S[i + 1], k, t1, NP);
            a.x *= side; b.x *= side; c.x *= side; d.x *= side;
            if (cp->pano_roof && (k==5 || k==6)) {
                /* Clip each side patch at the actual window outline, avoiding stair-stepped edges. */
                float l0=(k-5+t0)/2.f, l1=(k-5+t1)/2.f;
                float r0=mx_window_rear(l0), r1=mx_window_rear(l1);
                float rs=(r1-r0)/(l1-l0), rc=r0-rs*l0;
                float fs=-.105f, fc=.768f;
                vec3 n=v3_norm(v3_cross(v3_sub(b,a),v3_sub(d,a)));
                if(side<0)n=v3_scale(n,-1);
                vec3 normals[4];
                for(int q=0;q<4;q++) {
                    int ii=i+(q>=2?1:0);
                    float tt=(q&1)?t1:t0;
                    normals[q]=mx_loft_normal(S,U,NS,ii,k+tt,side);
                }
                mx_poly base={{{U[i],l0},{U[i],l1},{U[i+1],l1},{U[i+1],l0}},4};
                mx_poly rear=mx_clip(base,-1,rs,rc);
                mx_poly front=mx_clip(base,1,-fs,-fc);
                mx_poly win=mx_clip(mx_clip(base,1,-rs,-rc),-1,fs,fc);
                mx_poly parts[5];
                parts[0]=rear;parts[1]=front;
                parts[2]=mx_clip(win,-1,0,.449f);
                parts[3]=mx_clip(mx_clip(win,1,0,-.449f),-1,0,.461f);
                parts[4]=mx_clip(win,1,0,-.461f);
                for(int part=0;part<5;part++) {
                    int isglass=part==2||part==4;
                    BR.m=isglass?&vm->glass:&vm->body;BR.layer=0;
                    if(isglass){BR.mat=M_GLASS;BR.col=v3(.015f,.02f,.025f);}
                    else if(part==3){BR.mat=M_OPAQUE;BR.col=v3(.025f,.025f,.028f);}
                    else{BR.mat=M_PAINT;BR.col=paint;}
                    mx_poly poly=parts[part];
                    vec3 pp[12],nn[12];
                    for(int q=0;q<poly.n;q++) {
                        float fu=(poly.p[q].u-U[i])/(U[i+1]-U[i]);
                        float fl=(poly.p[q].l-l0)/(l1-l0);
                        pp[q]=mx_patch(a,b,c,d,fu,fl);
                        nn[q]=v3_norm(mx_patch(normals[0],normals[1],normals[3],normals[2],fu,fl));
                    }
                    for(int q=1;q+1<poly.n;q++) {
                        int i0=0,i1=q,i2=q+1;
                        vec3 cross=v3_cross(v3_sub(pp[i1],pp[i0]),v3_sub(pp[i2],pp[i0]));
                        float area=cross.x*cross.x+cross.y*cross.y+cross.z*cross.z;
                        if(area<1e-16f)continue;
                        float orient=cross.x*n.x+cross.y*n.y+cross.z*n.z;
                        if(orient<0){int tmp=i1;i1=i2;i2=tmp;}
                        tri_n(pp[i0],pp[i1],pp[i2],nn[i0],nn[i1],nn[i2],0,0,0,0,0,0);
                    }
                }
                continue;
            }
            float um = (U[i] + U[i + 1]) * 0.5f;
            int glass = 0, dark_trim = 0;
            if (cp->pano_roof) {
                /* Model X: tall side windows tapering to the rear quarter, panoramic windscreen
                 * flowing over the front seats, and a separate steep rear window. */
                float level = (k - 5 + (sub + 0.5f) / 3.0f) / 2.0f;
                if (k == 5 || k == 6) {
                    float rear = 0.19f - 0.085f * sinf(level * PI * 0.80f);
                    float front = 0.765f - 0.115f * level;
                    if (um > rear && um < front) glass = 1;
                }
                if (k >= 7 && um > cp->rw0 && um < cp->rw1) glass = 1;
                if (k >= 8 && um > cp->rw0 && um < cp->ws1) glass = 1;
                /* black B-pillar between the front door and the falcon-wing door */
                if ((k == 5 || k == 6) && glass && fabsf(um - 0.455f) < 0.0063f) { glass = 0; dark_trim = 1; }
            }
else {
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
            /* body-coloured A-pillars and roof rails frame the panoramic glass */
            vec3 n1 = v3_norm(v3_cross(v3_sub(b, a), v3_sub(d, a)));
            if (side < 0) n1 = v3_scale(n1, -1);
            if (cp->pano_roof && !dark_trim && k > 0) {
                vec3 na = mx_loft_normal(S, U, NS, i, k + t0, side);
                vec3 nb = mx_loft_normal(S, U, NS, i, k + t1, side);
                vec3 nc = mx_loft_normal(S, U, NS, i + 1, k + t1, side);
                vec3 nd = mx_loft_normal(S, U, NS, i + 1, k + t0, side);
                if (side > 0) { tri_n(a, b, c, na, nb, nc, 0, 0, 1, 0, 1, 1); tri_n(a, c, d, na, nc, nd, 0, 0, 1, 1, 0, 1); }
                else { tri_n(a, c, b, na, nc, nb, 0, 0, 1, 1, 1, 0); tri_n(a, d, c, na, nd, nc, 0, 0, 0, 1, 1, 1); }
            } else if (side > 0) { tri_n(a, b, c, n1, n1, n1, 0, 0, 1, 0, 1, 1); tri_n(a, c, d, n1, n1, n1, 0, 0, 1, 1, 0, 1); }
            else { tri_n(a, c, b, n1, n1, n1, 0, 0, 1, 1, 1, 0); tri_n(a, d, c, n1, n1, n1, 0, 0, 0, 1, 1, 1); }
        }
    }
    /* smooth paint AND glass normals for sleek automotive reflections */
    if (!cp->pano_roof) {
        smooth_car_normals(&vm->body, 0, -0.25f);
        smooth_car_normals(&vm->glass, 1, -0.25f);
    }

    /* smooth rounded end caps */
    for (int end = 0; end < 2; end++) {
        int i = end ? NS : 0; float sz = end ? 1.f : -1.f;
        BR.m = &vm->body; BR.mat = M_PAINT; BR.col = paint;
        for (int side = -1; side <= 1; side += 2) for (int k = 0; k < NP - 1; k++) for (int sub = 0; sub < (cp->pano_roof ? 3 : 1); sub++) {
            float t0 = cp->pano_roof ? sub / 3.0f : 0.0f, t1 = cp->pano_roof ? (sub + 1) / 3.0f : 1.0f;
            vec3 a = cp->pano_roof ? mx_sec(S[i], k, t0, NP) : S[i][k];
            vec3 b = cp->pano_roof ? mx_sec(S[i], k, t1, NP) : S[i][k + 1];
            a.x *= side; b.x *= side;
            float ba, bb;
            if (cp->pano_roof && end) {
                ba = mx_front_bulge(a.y); bb = mx_front_bulge(b.y);
            } else if (cp->pano_roof && !end) {
                ba = -mx_rear_bulge(a.y); bb = -mx_rear_bulge(b.y);
            } else {
                ba = sz * 0.03f; bb = sz * 0.03f;
            }
            if (k == 0) { BR.mat = M_OPAQUE; BR.col = v3(0.03f, 0.03f, 0.032f); } else { BR.mat = M_PAINT; BR.col = paint; }
            int nr = cp->pano_roof ? 10 : 1;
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
    smooth_car_normals_mode(&vm->body, 0, -0.15f, cp->pano_roof);

    /* tucked underside floor pan: well inside the wheel track so it NEVER slices through the tyres or protrudes past bumpers */
    BR.m = &vm->body; BR.mat = M_OPAQUE; BR.col = v3(0.025f, 0.025f, 0.025f);
    { float l = cp->len * 0.40f, w = car_curve(cp, cp->wid, cp->nwid, 0.5f) * 0.56f, y = car_curve(cp, cp->bot, cp->nbot, 0.5f) + 0.02f;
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
    float rim = r * (style == 0 ? 0.78f : 0.67f);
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
        BR.mat = M_OPAQUE; BR.col = v3(0.065f, 0.066f, 0.070f);
        disc(v3(0, w * 0.26f, 0), v3(0, 1, 0), rim * 0.60f, 20);
        BR.mat = M_PAINT; BR.col = v3(0.75f, 0.06f, 0.06f);
        box(v3(rim * 0.42f, w * 0.25f, -rim * 0.22f), v3(rim * 0.74f, w * 0.35f, rim * 0.22f));
    }
    /* outer alloy lip ring */
    float lip[] = { rim * 0.93f, w * 0.45f, rim * 1.01f, w * 0.45f, rim * 1.01f, w * 0.36f, rim * 0.93f, w * 0.36f };
    BR.mat = M_CHROME;
    BR.col = style == 0 ? v3(0.10f, 0.105f, 0.115f) : style == 1 ? v3(0.50f, 0.52f, 0.55f) : v3(0.75f, 0.62f, 0.14f);
    lathe(lip, 4, 24, 1);
    if (style == 0) {   /* Tesla Model X 22" 10-spoke gunmetal turbine wheel */
        BR.mat = M_OPAQUE; BR.col = v3(0.032f, 0.034f, 0.039f);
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
        BR.col = v3(0.07f, 0.072f, 0.078f); disc(v3(0, w * 0.43f, 0), v3(0, 1, 0), rim * 0.27f, 16);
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
        BR.mat = M_GLOSS; BR.col = rgb(215, 178, 32);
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

static void mx_double_quad(vec3 a,vec3 b,vec3 c,vec3 d) {
    vec3 n=v3_norm(v3_cross(v3_sub(b,a),v3_sub(d,a)));
    vec3 m=v3_scale(n,-1);
    tri_n(a,b,c,n,n,n,0,0,1,0,1,1);tri_n(a,c,d,n,n,n,0,0,1,1,0,1);
    tri_n(a,c,b,m,m,m,0,0,1,1,1,0);tri_n(a,d,c,m,m,m,0,0,0,1,1,1);
}

/* Interior trim positioned in the nominal driver's view. */
static vec3 mx_cabin(float sx,float sy,float depth) {
    float ty=tanf(34.0f*PI/180.0f),tx=ty*16.0f/9.0f;
    float right=(sx*2-1)*tx*depth,up=(1-sy*2)*ty*depth;
    float pitch=-.12f;
    return v3(-.36f-right,
              1.34f-sinf(pitch)*depth+cosf(pitch)*up,
             -.28f+cosf(pitch)*depth+sinf(pitch)*up);
}

/* Outer flank of the Model X, used for surface-mounted door trim. */
static float mx_side_x(const float *wid,const float *belt,float u,float y) {
    float w=mx_curve(wid,8,u),ys=mx_curve(belt,10,u);
    float lo=fminf(.51f,ys-.10f),mid=lerpf(lo,ys,.52f);
    float pts[]={.27f,w*.84f,.34f,w*.95f,lo,w*.995f,mid,w*1.015f,ys-.06f,w*.995f,ys,w*.955f};
    return pw_lerp(pts,6,y);
}

/* Find the outermost body surface along a coordinate ray. */
static float mx_surface(const mesh *m,int axis,float sign,float a,float b,float fallback) {
    int i1=axis==0?1:0,i2=axis==0?2:1;
    float best=fallback;int found=0;
    for(int i=0;i+2<m->n;i+=3) {
        const V *v=&m->v[i];
        if(v[0].m[1]!=M_PAINT)continue;
        if(sign*v[0].p[axis]<0 && sign*v[1].p[axis]<0 && sign*v[2].p[axis]<0)continue;
        float x0=v[0].p[i1],y0=v[0].p[i2],x1=v[1].p[i1],y1=v[1].p[i2],x2=v[2].p[i1],y2=v[2].p[i2];
        if(a<fminf(x0,fminf(x1,x2))-.00001f || a>fmaxf(x0,fmaxf(x1,x2))+.00001f)continue;
        if(b<fminf(y0,fminf(y1,y2))-.00001f || b>fmaxf(y0,fmaxf(y1,y2))+.00001f)continue;
        float den=(y1-y2)*(x0-x2)+(x2-x1)*(y0-y2);
        if(fabsf(den)<1e-10f)continue;
        float l0=((y1-y2)*(a-x2)+(x2-x1)*(b-y2))/den;
        float l1=((y2-y0)*(a-x2)+(x0-x2)*(b-y2))/den;
        float l2=1-l0-l1;
        if(l0<-.0001f||l1<-.0001f||l2<-.0001f)continue;
        float h=l0*v[0].p[axis]+l1*v[1].p[axis]+l2*v[2].p[axis];
        if(!found || sign*h>sign*best){best=h;found=1;}
    }
    return best;
}
static float mx_top_y(const mesh *m,float x,float z) {
    float best=-100;
    for(int i=0;i+2<m->n;i+=3) {
        const V *v=&m->v[i];
        if(v[0].m[1]!=M_PAINT)continue;
        float x0=v[0].p[0],z0=v[0].p[2],x1=v[1].p[0],z1=v[1].p[2],x2=v[2].p[0],z2=v[2].p[2];
        if(x<fminf(x0,fminf(x1,x2))||x>fmaxf(x0,fmaxf(x1,x2)))continue;
        if(z<fminf(z0,fminf(z1,z2))||z>fmaxf(z0,fmaxf(z1,z2)))continue;
        float den=(z1-z2)*(x0-x2)+(x2-x1)*(z0-z2);
        if(fabsf(den)<1e-10f)continue;
        float l0=((z1-z2)*(x-x2)+(x2-x1)*(z-z2))/den;
        float l1=((z2-z0)*(x-x2)+(x0-x2)*(z-z2))/den;
        float l2=1-l0-l1;
        if(l0<-.0001f||l1<-.0001f||l2<-.0001f)continue;
        best=fmaxf(best,l0*v[0].p[1]+l1*v[1].p[1]+l2*v[2].p[1]);
    }
    return best;
}

/* Flat cabin graphics in the nominal driver's view. */
static void mx_cabin_rect(float x0,float y0,float x1,float y1,float depth,vec3 col,int screen) {
    BR.layer=0;BR.mat=screen?M_LAMP:M_OPAQUE;BR.emis=screen?LAMP_SCREEN/255.f:0;BR.col=col;
    mx_double_quad(mx_cabin(x0,y0,depth),mx_cabin(x1,y0,depth),mx_cabin(x1,y1,depth),mx_cabin(x0,y1,depth));
}
static vec3 mx_round_pt(float cx,float cy,float hw,float hh,float rad,float depth,int k,int n) {
    float a=TAU*k/n,c=cosf(a),s=sinf(a);
    /* rounded rectangle: corners use circular arcs */
    int corner=(int)floorf(a/(PI*.5f))%4;
    float ca[4]={1,-1,-1,1},sa[4]={1,1,-1,-1};
    float x=cx+ca[corner]*(hw-rad*.5625f)+c*rad*.5625f;
    float y=cy+sa[corner]*(hh-rad)+s*rad;
    return mx_cabin(x,y,depth);
}
static void mx_cabin_round(float cx,float cy,float hw,float hh,float rad,float depth,vec3 col,int screen) {
    BR.layer=0;BR.mat=screen?M_LAMP:M_OPAQUE;BR.emis=screen?LAMP_SCREEN/255.f:0;BR.col=col;
    const int N=48;
    vec3 center=mx_cabin(cx,cy,depth);
    for(int k=0;k<N;k++) {
        vec3 a=mx_round_pt(cx,cy,hw,hh,rad,depth,k,N);
        vec3 b=mx_round_pt(cx,cy,hw,hh,rad,depth,k+1,N);
        vec3 n=v3(0,0,-1),m=v3(0,0,1);
        tri_n(center,a,b,n,n,n,0,0,0,0,0,0);
        tri_n(center,b,a,m,m,m,0,0,0,0,0,0);
    }
}
static void mx_cabin_line(float x0,float y0,float x1,float y1,float width,float depth,vec3 col,int screen) {
    float dx=(x1-x0)*1.777f,dy=y1-y0,l=sqrtf(dx*dx+dy*dy)+1e-6f;
    float ox=-dy/l*width/1.777f,oy=dx/l*width;
    BR.layer=0;BR.mat=screen?M_LAMP:M_OPAQUE;BR.emis=screen?LAMP_SCREEN/255.f:0;BR.col=col;
    mx_double_quad(mx_cabin(x0-ox,y0-oy,depth),mx_cabin(x1-ox,y1-oy,depth),
                   mx_cabin(x1+ox,y1+oy,depth),mx_cabin(x0+ox,y0+oy,depth));
}

static void build_modelx(void) {
    vmodel *vm = &VM[VT_MODELX];
    vm->len = 5.04f; vm->wid = 2.00f; vm->hgt = 1.80f; vm->wheelbase = 2.965f; vm->track = 1.76f; vm->wheel_r = 0.448f;
    vm->front_axle = 1.38f; vm->rear_axle = -1.585f; vm->paint = rgb(166, 14, 20);   /* Tesla Multi-Coat Red */
    /* True tall bulbous Tesla Model X crossover SUV silhouette (5.04m L x 2.00m W x 1.70m H):
     * - High, short, rounded tail (1.24m at u=0.05) sweeping smoothly up the fastback hatch
     * - Full high dome roof peaking at 1.70m (u=0.40..0.52) over both front & falcon-wing rows
     * - Long steeply-raked panoramic windscreen (u=0.56..0.78)
     * - Short, high, chunky rounded bonnet & nose (1.06m at u=0.84 -> 0.88m at u=0.95 -> 0.64m at u=0.99) */
    static const float top[] = {
        0.00f, 1.070f,  0.035f, 1.150f,  0.07f, 1.270f,  0.11f, 1.420f,  0.16f, 1.570f,
        0.22f, 1.700f,  0.29f, 1.790f,  0.37f, 1.800f,  0.46f, 1.760f,  0.54f, 1.690f,
        0.61f, 1.580f,  0.67f, 1.450f,  0.73f, 1.320f,  0.79f, 1.200f,  0.85f, 1.115f,
        0.91f, 1.045f,  0.96f, 0.970f,  0.985f, 0.890f,  1.00f, 0.800f
    };
    /* Rising SUV beltline: high chunky doors (1.06m front rising to 1.18m rear haunch!) */
    static const float belt[] = {
        0.00f, 1.040f,  0.06f, 1.055f,  0.18f, 1.045f,  0.36f, 1.030f,  0.54f, 1.010f,
        0.70f, 0.990f,  0.82f, 0.970f,  0.91f, 0.940f,  0.97f, 0.900f,  1.00f, 0.850f
    };
    /* High SUV ground clearance (~0.24m rocker, 0.36m front/rear bumper aprons) */
    static const float bot[] = {
        0.00f, 0.390f,  0.06f, 0.340f,  0.93f, 0.340f,  0.98f, 0.350f,  1.00f, 0.380f
    };
    static const float wid[] = {
        0.00f, 0.840f,  0.03f, 0.930f,  0.10f, 0.985f,  0.20f, 1.000f,  0.82f, 1.000f,
        0.92f, 0.980f,  0.97f, 0.935f,  1.00f, 0.855f
    };
    static const float roofw[] = {
        0.00f, 0.66f,  0.10f, 0.76f,  0.28f, 0.81f,  0.50f, 0.83f,
        0.68f, 0.84f,  0.79f, 0.81f,  1.00f, 0.60f
    };
    carprof cp = { top, belt, bot, wid, roofw, 19, 10, 5, 8, 7, vm->len,
                   0.08f, 0.775f, 0.46f, 0.775f, 0.015f, 0.17f, 1,
                   vm->rear_axle, vm->front_axle, vm->wheel_r + 0.038f, vm->wheel_r, 1 };
    loft_body(vm, &cp, vm->paint);

    /* wheel-well housings: dark inner arches behind each 22" wheel */
    BR.m = &vm->body; BR.mat = M_OPAQUE; BR.layer = 0; BR.col = v3(0.02f, 0.02f, 0.022f);
    for (int ax = 0; ax < 2; ax++) {
        float zc = ax ? vm->front_axle : vm->rear_axle, yc = vm->wheel_r, R0 = cp.arch_r - 0.028f;   /* inside the lip: the old radius poked through as dark dashes */
        float xw = mx_curve(wid, 8, zc / vm->len + 0.5f) * 0.90f;
        for (int k = 0; k < 16; k++) {
            float a0 = PI * k / 16, a1 = PI * (k + 1) / 16;
            vec3 p0 = v3(-xw, yc + sinf(a0) * R0, zc + cosf(a0) * R0), p1 = v3(xw, yc + sinf(a0) * R0, zc + cosf(a0) * R0);
            vec3 p2 = v3(xw, yc + sinf(a1) * R0, zc + cosf(a1) * R0), p3 = v3(-xw, yc + sinf(a1) * R0, zc + cosf(a1) * R0);
            vec3 n0 = v3(0, -sinf(a0), -cosf(a0)), n1 = v3(0, -sinf(a1), -cosf(a1));
            tri_n(p0, p1, p2, n0, n0, n1, 0, 0, 1, 0, 1, 1); tri_n(p0, p2, p3, n0, n1, n1, 0, 0, 1, 1, 0, 1);
            tri_n(p0, p2, p1, n0, n1, n0, 0, 0, 1, 1, 1, 0); tri_n(p0, p3, p2, n0, n1, n1, 0, 0, 0, 1, 1, 1);
        }
    }
    /* dark backing just inside each outer arch, so gaps at the bumper ends do not show the road */
    BR.mat = M_OPAQUE; BR.layer = 0; BR.col = v3(0.018f, 0.018f, 0.020f);
    for (int ax = 0; ax < 2; ax++) for (int s = -1; s <= 1; s += 2) {
        float zc = ax ? vm->front_axle : vm->rear_axle, yc = vm->wheel_r;
        float R = cp.arch_r - 0.006f;   /* kept inside the arch opening so the disc cannot poke through the lip */
        float xw = mx_curve(wid, 8, zc / vm->len + 0.5f) * 0.86f;
        vec3 c = v3(s * xw, yc, zc);
        vec3 n = v3((float)s, 0, 0);
        for (int k = 0; k < 28; k++) {
            float a0 = TAU * k / 28, a1 = TAU * (k + 1) / 28;
            vec3 p0 = v3(s * xw, yc + sinf(a0) * R, zc + cosf(a0) * R);
            vec3 p1 = v3(s * xw, yc + sinf(a1) * R, zc + cosf(a1) * R);
            if (s > 0) tri_n(c, p0, p1, n, n, n, 0, 0, 1, 0, 1, 1);
            else tri_n(c, p1, p0, n, n, n, 0, 0, 1, 1, 0, 1);
            vec3 m = v3_scale(n, -1);
            if (s > 0) tri_n(c, p1, p0, m, m, m, 0, 0, 1, 1, 0, 1);
            else tri_n(c, p0, p1, m, m, m, 0, 0, 1, 0, 1, 1);
        }
    }
    /* close the pale opening where the front bumper meets the wheel arch */
    BR.mat = M_OPAQUE; BR.layer = 0; BR.col = v3(0.015f, 0.015f, 0.017f);
    for (int s = -1; s <= 1; s += 2) {
        float x = s * 0.62f;
        float z0 = vm->front_axle + vm->wheel_r * 0.55f;
        float z1 = vm->len * 0.5f - 0.02f;
        vec3 a0 = v3(x, 0.30f, z0), b0 = v3(x, 0.30f, z1);
        vec3 c0 = v3(x, 0.46f, z1), d0 = v3(x, 0.42f, z0);
        mx_double_quad(a0, b0, c0, d0);
    }
    for (int s = -1; s <= 1; s += 2) {
        float x = s * 0.62f;
        float z1 = vm->rear_axle - vm->wheel_r * 0.55f;
        float z0 = -vm->len * 0.5f + 0.02f;
        vec3 a0 = v3(x, 0.30f, z0), b0 = v3(x, 0.30f, z1);
        vec3 c0 = v3(x, 0.42f, z1), d0 = v3(x, 0.46f, z0);
        mx_double_quad(a0, b0, c0, d0);
    }
    BR.m = &vm->body; br_reset();

    /* signature Model X matte-black SUV wheel-arch flares */
    BR.mat = M_OPAQUE; BR.layer = 0; BR.col = v3(0.028f, 0.028f, 0.030f);
    for (int ax = 0; ax < 2; ax++) for (int s = -1; s <= 1; s += 2) {
        float zc = ax ? vm->front_axle : vm->rear_axle, yc = vm->wheel_r;
        float R0 = cp.arch_r, R1 = cp.arch_r + 0.056f;
        float xw = mx_curve(wid, 8, zc / vm->len + 0.5f) * 1.005f;
        for (int k = 0; k < 32; k++) {
            float a0 = lerpf(0.14f, PI - 0.14f, k / 32.f), a1 = lerpf(0.14f, PI - 0.14f, (k + 1) / 32.f);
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
        for (int k = 0; k < 24; k++) {
            float u0 = lerpf(0.19f, 0.765f, k / 24.f), u1 = lerpf(0.19f, 0.765f, (k + 1) / 24.f);
            float x0 = mx_curve(wid, 8, u0) * 0.968f, x1 = mx_curve(wid, 8, u1) * 0.968f;
            float y0 = mx_curve(belt, 9, u0), y1 = mx_curve(belt, 9, u1);
            float z0 = (u0 - 0.5f) * vm->len, z1 = (u1 - 0.5f) * vm->len;
            vec3 a = v3(s * x0, y0 - 0.015f, z0), b = v3(s * x0, y0 + 0.014f, z0), c = v3(s * x1, y1 + 0.014f, z1), d = v3(s * x1, y1 - 0.015f, z1);
            vec3 n = v3((float)s, 0.1f, 0);
            if (s > 0) { tri_n(a, c, b, n, n, n, 0, 0, 1, 1, 1, 0); tri_n(a, d, c, n, n, n, 0, 0, 0, 1, 1, 1); }
            else { tri_n(a, b, c, n, n, n, 0, 0, 1, 0, 1, 1); tri_n(a, c, d, n, n, n, 0, 0, 1, 1, 0, 1); }
        }
        /* signature Model X flush chrome door handles side-by-side at B-pillar */
        float hx = s * 1.008f;
        box(v3(hx - 0.012f, 1.015f, -0.50f), v3(hx + 0.012f, 1.034f, -0.34f));
        box(v3(hx - 0.012f, 1.015f, -0.16f), v3(hx + 0.012f, 1.034f, 0.00f));
    }

    /* Fascia details follow the curvature of the body. */
    float fz = vm->len * 0.5f;
    BR.m = &vm->body;
    mesh *body = &vm->body;
    #define PANEL(...) do { BR.m = body; mx_panel(__VA_ARGS__); } while (0)
    PANEL(1,-.29f,.29f,.575f,.575f,.068f,.068f,.010f,M_OPAQUE,0,v3(.025f,.025f,.028f),0);
    PANEL(1,-.62f,.62f,.400f,.400f,.070f,.070f,.009f,M_OPAQUE,0,v3(.022f,.022f,.025f),1);
    PANEL(1,-.40f,.40f,.318f,.318f,.028f,.028f,.010f,M_OPAQUE,0,v3(.018f,.018f,.020f),1);
    PANEL(1,-.043f,.043f,.705f,.705f,.007f,.007f,.016f,M_CHROME,0,v3(.78f,.80f,.83f),0);
    PANEL(1,-.010f,.010f,.682f,.682f,.035f,.035f,.016f,M_CHROME,0,v3(.78f,.80f,.83f),0);
    PANEL(1,-.40f,.40f,.335f,.335f,.015f,.015f,.009f,M_OPAQUE,0,v3(.03f,.03f,.03f),1);
    for(int side=-1;side<=1;side+=2) {
        /* slim swept headlamps: narrow by the nose, rising and widening toward the outer corners */
        PANEL(1,side*.17f,side*.78f,.704f,.752f,.023f,.046f,.010f,M_OPAQUE,0,v3(.025f,.028f,.033f),1);
        PANEL(1,side*.19f,side*.765f,.724f,.777f,.005f,.010f,.023f,M_LAMP,LAMP_HEAD,v3(.86f,.91f,.97f),1);
        PANEL(1,side*.48f,side*.72f,.735f,.752f,.014f,.020f,.018f,M_LAMP,LAMP_HEAD,v3(.42f,.47f,.53f),1);
        PANEL(1,side*.20f,side*.75f,.690f,.724f,.006f,.010f,.023f,M_LAMP,LAMP_DRL,v3(.95f,.97f,1),1);
        PANEL(1,side*.65f,side*.775f,.455f,.520f,.072f,.092f,.010f,M_OPAQUE,0,v3(.025f,.025f,.028f),1);
        PANEL(1,side*.66f,side*.765f,.445f,.490f,.008f,.008f,.018f,M_CHROME,0,v3(.25f,.26f,.27f),1);

        /* Swept, divided tail lamps: inner red strip, outer lamp and clear reversing section. */
        PANEL(0,side*.31f,side*.795f,.955f,1.035f,.022f,.064f,.010f,M_OPAQUE,0,v3(.035f,.008f,.008f),1);
        PANEL(0,side*.33f,side*.78f,.965f,1.065f,.009f,.015f,.023f,M_LAMP,LAMP_TAIL,v3(.90f,.035f,.018f),1);
        PANEL(0,side*.46f,side*.775f,.957f,1.012f,.013f,.031f,.018f,M_LAMP,LAMP_TAIL,v3(.36f,.012f,.009f),1);
        PANEL(0,side*.34f,side*.55f,.947f,.965f,.007f,.012f,.023f,M_LAMP,LAMP_TAIL,v3(.75f,.025f,.014f),1);
        PANEL(0,side*.56f,side*.69f,.970f,1.005f,.010f,.014f,.025f,M_LAMP,LAMP_REV,v3(.50f,.51f,.50f),1);
        PANEL(0,side*.71f,side*.78f,1.005f,1.025f,.012f,.014f,.025f,M_LAMP,LAMP_TAIL,v3(.90f,.035f,.018f),1);
        PANEL(0,side*.46f,side*.72f,.465f,.480f,.022f,.020f,.010f,M_OPAQUE,0,v3(.025f,.023f,.024f),1);
        PANEL(0,side*.48f,side*.70f,.465f,.480f,.009f,.009f,.018f,M_LAMP,LAMP_TAIL,v3(.55f,.025f,.015f),1);
    }
    PANEL(0,-.30f,.30f,.82f,.82f,.078f,.078f,.009f,M_OPAQUE,0,v3(.08f,.018f,.018f),0);
    PANEL(0,-.045f,.045f,1.105f,1.105f,.007f,.007f,.012f,M_CHROME,0,v3(.75f,.76f,.78f),0);
    PANEL(0,-.010f,.010f,1.070f,1.070f,.035f,.035f,.012f,M_CHROME,0,v3(.75f,.76f,.78f),0);
    PANEL(0,-.64f,.64f,.385f,.385f,.055f,.055f,.010f,M_OPAQUE,0,v3(.03f,.03f,.032f),1);
    PANEL(0,-.38f,.38f,.350f,.350f,.016f,.016f,.018f,M_CHROME,0,v3(.38f,.39f,.40f),1);
    PANEL(0,-.42f,.42f,.425f,.425f,.006f,.006f,.018f,M_OPAQUE,0,v3(.09f,.09f,.095f),1);
    PANEL(1,-.40f,.40f,.400f,.400f,.007f,.007f,.018f,M_OPAQUE,0,v3(.10f,.10f,.105f),1);
    PANEL(1,-.36f,.36f,.362f,.362f,.009f,.009f,.020f,M_CHROME,0,v3(.32f,.33f,.34f),1);
    #undef PANEL
    BR.m=body; br_reset();

    plate_quad(v3(0,.575f,mx_fascia_z(1,0,.575f)+.020f),.26f,.056f,v3(0,0,1),0);
    plate_quad(v3(0,.82f,mx_fascia_z(0,0,.82f)-.020f),.26f,.056f,v3(0,0,-1),1);
    lamp_quad(v3(0,1.156f,-2.558f),.19f,.010f,v3(0,0,-1),LAMP_BRAKE,v3(1,.03f,.02f));

    /* aerodynamic wing mirrors on slim black stalks */
    BR.m = &vm->body;
    for (int s = -1; s <= 1; s += 2) {
        /* body-coloured mirror at the base of the A-pillar, on the front door */
        br_place(s * 0.98f, 1.15f, 1.13f, 0, 1);
        BR.mat = M_OPAQUE; BR.col = v3(0.025f, 0.025f, 0.028f);
        box(v3(-0.03f, -0.02f, -0.02f), v3(0.05f, 0.015f, 0.02f));
        BR.mat = M_OPAQUE; BR.col = v3_scale(vm->paint, 0.55f);
        blob(v3(s * 0.10f, 0.02f, 0.01f), 0.11f, 0.055f, 0.075f, 8, 12, 0, 3);
        BR.mat = M_OPAQUE; BR.col = v3(0.012f, 0.014f, 0.016f);
        box(v3(s * 0.10f - 0.055f, 0.000f, -0.055f), v3(s * 0.10f + 0.055f, 0.032f, -0.048f));
        br_reset();
    }

    /* interior: one continuous curved dashboard, with padded upper surface and walnut veneer */
    BR.m=&vm->inner;br_reset();BR.layer=0;BR.mat=M_OPAQUE;
    for(int k=0;k<48;k++) {
        float x0=-.6f+2.2f*k/48.f,x1=-.6f+2.2f*(k+1)/48.f;
        float c0=.012f*cosf((x0-.5f)*PI*1.5f),c1=.012f*cosf((x1-.5f)*PI*1.5f);
        const float rows[][2]={{.700f,.98f},{.718f,.93f},{.744f,.90f},{.755f,.90f},
                               {.790f,.90f},{.875f,.90f},{.925f,.90f},{.935f,.90f},{1.30f,.90f}};
        const vec3 colours[]={
            {.105f,.106f,.112f},{.090f,.091f,.097f},{.018f,.019f,.021f},
            {.040f,.041f,.045f},{.075f,.076f,.081f},{.29f,.175f,.095f},
            {.032f,.033f,.036f},{.060f,.061f,.066f}
        };
        for(int r=0;r<8;r++) {
            BR.col=colours[r];
            float y0=rows[r][0],y1=rows[r+1][0];
            float f0=fminf(1,(1.3f-y0)/.3f),f1=fminf(1,(1.3f-y1)/.3f);
            mx_double_quad(mx_cabin(x0,y0+c0*f0,rows[r][1]),mx_cabin(x1,y0+c1*f0,rows[r][1]),
                           mx_cabin(x1,y1+c1*f1,rows[r+1][1]),mx_cabin(x0,y1+c0*f1,rows[r+1][1]));
        }
    }
    BR.emis=0;
    for(int k=0;k<64;k++) {
        float x0=-.6f+2.2f*k/64.f,x1=-.6f+2.2f*(k+1)/64.f;
        float c0=.012f*cosf((x0-.5f)*PI*1.5f),c1=.012f*cosf((x1-.5f)*PI*1.5f);
        mx_cabin_line(x0,.867f+c0,x1,.867f+c1,.0018f,.895f,v3(.025f,.026f,.028f),0);
        for(int j=0;j<3;j++) {
            float g0=.884f+j*.014f+.002f*sinf(x0*17.f+j*2.f);
            float g1=.884f+j*.014f+.002f*sinf(x1*17.f+j*2.f);
            mx_cabin_line(x0,g0+c0,x1,g1+c1,.0011f,.896f,v3(.24f+.025f*j,.143f+.014f*j,.078f),0);
        }
        mx_cabin_line(x0,.939f+c0,x1,.939f+c1,.0018f,.895f,v3(.12f,.115f,.11f),0);
    }
    /* slim panoramic roof header and rear-view mirror mount */
    BR.col=v3(.055f,.056f,.060f);
    mx_double_quad(mx_cabin(-.6f,-.3f,.75f),mx_cabin(1.6f,-.3f,.75f),
                   mx_cabin(1.6f,.018f,.75f),mx_cabin(-.6f,.018f,.75f));
    for(int s=-1;s<=1;s+=2) {
        /* Padded A-pillar trim and door panels at the outer edges of the driver's view. */
        for(int k=0;k<16;k++) {
            float t0=k/16.f,t1=(k+1)/16.f;
            float v0=lerpf(-.12f,.76f,t0),v1=lerpf(-.12f,.76f,t1);
            float h0=lerpf(.010f,.070f,t0);
            float h1=lerpf(.010f,.070f,t1);
            if(s>0){h0=1-h0;h1=1-h1;}
            float outer=s<0?-.6f:1.6f;
            BR.col=v3(.085f,.087f,.092f);
            mx_double_quad(mx_cabin(h0,v0,.85f),mx_cabin(h1,v1,.85f),mx_cabin(outer,v1,.85f),mx_cabin(outer,v0,.85f));
            BR.col=v3(.12f,.12f,.125f);
            mx_double_quad(mx_cabin(h0,v0,.848f),mx_cabin(h1,v1,.848f),
                           mx_cabin(h1+s*.012f,v1,.848f),mx_cabin(h0+s*.012f,v0,.848f));
        }
        /* small speaker grilles and door armrests at both lower corners */
        float l=s<0?-.10f:.88f,r=s<0?.12f:1.10f;
        BR.col=v3(.085f,.080f,.075f);
        mx_double_quad(mx_cabin(l,.965f,.88f),mx_cabin(r,.955f,.88f),
                       mx_cabin(r,1.02f,.88f),mx_cabin(l,1.02f,.88f));
    }
    {   /* 17" Tesla centre touchscreen */
        vec3 n = v3_norm(v3(0, 0.22f, -1)), c = v3(0.04f, 1.125f, 0.405f);
        vec3 ux = v3(1, 0, 0), uy = v3_norm(v3_cross(n, ux)); if (uy.y < 0) uy = v3_scale(uy, -1);
        lamp_quad(c, 0.175f, 0.098f, n, 0, v3(0.015f, 0.015f, 0.018f));
        lamp_quad(v3_add(c, v3_scale(n, 0.004f)), 0.162f, 0.086f, n, LAMP_SCREEN, v3(0.16f, 0.28f, 0.22f));
        for (int k = 0; k < 6; k++) {
            uint32_t h = ihash(k, 77, 3);
            float fx = ((h & 255) / 255.f - 0.5f) * 0.22f, fy = (((h >> 8) & 255) / 255.f - 0.5f) * 0.10f;
            vec3 col = (k & 1) ? v3(0.20f, 0.32f, 0.16f) : v3(0.32f, 0.35f, 0.19f);
            lamp_quad(v3_add(v3_add(c, v3_scale(n, 0.007f)), v3_add(v3_scale(ux, fx), v3_scale(uy, fy))), 0.022f, 0.014f, n, LAMP_SCREEN, col);
        }
        BR.mat=M_LAMP;BR.layer=0;BR.emis=LAMP_SCREEN/255.f;BR.col=v3(.92f,.90f,.84f);
        for(int k=0;k<24;k++) {
            float t0=k/24.f-.5f,t1=(k+1)/24.f-.5f;
            vec3 p0=v3_add(c,v3_add(v3_scale(n,.010f),v3_add(v3_scale(ux,t0*.26f),v3_scale(uy,sinf(t0*5)*.028f))));
            vec3 p1=v3_add(c,v3_add(v3_scale(n,.010f),v3_add(v3_scale(ux,t1*.26f),v3_scale(uy,sinf(t1*5)*.028f))));
            vec3 off=v3_scale(uy,.004f);
            mx_double_quad(v3_sub(p0,off),v3_sub(p1,off),v3_add(p1,off),v3_add(p0,off));
        }
        BR.emis=0;
        lamp_quad(v3_add(c, v3_scale(n, 0.013f)), 0.009f, 0.009f, n, LAMP_SCREEN, v3(0.18f, 0.55f, 1.0f));
        lamp_quad(v3_add(v3_add(c, v3_scale(n, 0.010f)), v3_scale(uy, 0.068f)), 0.150f, 0.010f, n, LAMP_SCREEN, v3(0.06f, 0.06f, 0.07f));
        /* instrument display rises into view through the upper steering wheel */
        mx_cabin_round(.507f,.790f,.073f,.043f,.012f,.82f,v3(.018f,.019f,.022f),0);
        mx_cabin_round(.507f,.790f,.069f,.037f,.009f,.816f,v3(.035f,.052f,.065f),1);
        for(int k=0;k<14;k++) {
            float a0=PI*(1.10f+.80f*k/14.f),a1=PI*(1.10f+.80f*(k+.65f)/14.f);
            mx_cabin_line(.481f+cosf(a0)*.030f,.802f+sinf(a0)*.043f,
                          .481f+cosf(a1)*.030f,.802f+sinf(a1)*.043f,.0035f,.812f,
                          k<8?v3(.32f,.65f,.77f):v3(.20f,.27f,.31f),1);
        }
        mx_cabin_line(.548f,.758f,.530f,.823f,.003f,.812f,v3(.55f,.61f,.64f),1);
        mx_cabin_line(.526f,.758f,.514f,.823f,.003f,.812f,v3(.55f,.61f,.64f),1);
        mx_cabin_round(.531f,.793f,.0045f,.010f,.003f,.810f,v3(.80f,.20f,.15f),1);
        mx_cabin_rect(.474f,.798f,.488f,.802f,.811f,v3(.75f,.79f,.80f),1);
        BR.emis=0;BR.mat=M_OPAQUE;

        /* compact rounded-rectangular rear-view mirror near the top of the view */
        BR.mat=M_OPAQUE;BR.col=v3(.025f,.026f,.029f);
        mx_double_quad(mx_cabin(.260f,-.1f,.68f),mx_cabin(.294f,-.1f,.68f),
                       mx_cabin(.287f,.075f,.65f),mx_cabin(.267f,.075f,.65f));
        for(int layer=0;layer<2;layer++) {
            float depth=.645f-layer*.003f;
            float hw=layer?.061f:.067f,hh=layer?.026f:.034f;
            BR.col=layer?v3(.045f,.055f,.060f):v3(.022f,.023f,.026f);
            vec3 center=mx_cabin(.277f,.095f,depth);
            for(int k=0;k<32;k++) {
                float pts[2][2];
                for(int j=0;j<2;j++) {
                    float ang=TAU*(k+j)/32.f,ca=cosf(ang),sa=sinf(ang);
                    pts[j][0]=.277f+copysignf(powf(fabsf(ca),.4f),ca)*hw;
                    pts[j][1]=.095f+copysignf(powf(fabsf(sa),.4f),sa)*hh;
                }
                vec3 p0=mx_cabin(pts[0][0],pts[0][1],depth),p1=mx_cabin(pts[1][0],pts[1][1],depth);
                vec3 normal=v3(0,0,-1),back=v3(0,0,1);
                tri_n(center,p0,p1,normal,normal,normal,0,0,0,0,0,0);
                tri_n(center,p1,p0,back,back,back,0,0,0,0,0,0);
            }
        }
        for(int k=0;k<24;k++) {
            float y0=.073f+k*.044f/24.f,y1=.073f+(k+1)*.044f/24.f;
            float mid=(y0+y1)*.5f;
            float edge=fabsf((mid-.095f)/.022f);
            float inset=.057f*(1.f-powf(fmaxf(0,1.f-powf(edge,5.f)),.2f));
            vec3 col;
            if(mid<.093f)col=v3_lerp(v3(.16f,.20f,.23f),v3(.24f,.27f,.26f),(mid-.073f)/.020f);
            else if(mid<.100f)col=v3(.075f,.11f,.07f);
            else col=v3_lerp(v3(.13f,.15f,.10f),v3(.075f,.085f,.07f),(mid-.100f)/.017f);
            mx_cabin_rect(.277f-.057f+inset,y0,.277f+.057f-inset,y1,.637f,col,1);
        }
        mx_cabin_line(.274f,.099f,.282f,.116f,.004f,.635f,v3(.20f,.20f,.18f),1);
        BR.emis=0;BR.mat=M_OPAQUE;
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
    for (int s = -1; s <= 1; s += 2) box(v3(s * 0.88f - 0.02f, 0.55f, -1.00f), v3(s * 0.88f + 0.02f, 0.86f, 0.96f));
    /* steering wheel on the right (-x, RHD UK spec) */
    BR.col = v3(0.06f, 0.06f, 0.065f);
    { vec3 sw = v3(-0.38f, 1.08f, 0.46f);
      /* continuous leather rim without gaps between segments */
      for(int k=0;k<64;k++)for(int j=0;j<12;j++) {
          vec3 pt[4],nn[4];
          for(int q=0;q<4;q++) {
              int kk=k+(q==1||q==2),jj=j+(q>=2);
              float an=TAU*kk/64.f,be=TAU*jj/12.f;
              vec3 center=v3(sw.x+cosf(an)*.17f,sw.y+sinf(an)*.17f*.9f,sw.z+sinf(an)*.17f*.35f);
              vec3 radial=v3_norm(v3(cosf(an),sinf(an)*.9f,0));
              vec3 normal=v3_add(v3_scale(radial,cosf(be)),v3(0,0,sinf(be)));
              nn[q]=v3_norm(normal);
              pt[q]=v3_add(center,v3_scale(nn[q],.017f));
          }
          int order[2][3]={{0,1,2},{0,2,3}};
          for(int tr=0;tr<2;tr++) {
              int i0=order[tr][0],i1=order[tr][1],i2=order[tr][2];
              vec3 cr=v3_cross(v3_sub(pt[i1],pt[i0]),v3_sub(pt[i2],pt[i0]));
              if(cr.x*nn[i0].x+cr.y*nn[i0].y+cr.z*nn[i0].z<0){int t=i1;i1=i2;i2=t;}
              tri_n(pt[i0],pt[i1],pt[i2],nn[i0],nn[i1],nn[i2],0,0,0,0,0,0);
          }
      }
      /* broad horizontal spokes and lower spoke with leather padding */
      BR.layer=0;BR.mat=M_OPAQUE;BR.col=v3(.075f,.075f,.080f);
      for(int side=-1;side<=1;side+=2) {
          mx_double_quad(v3(sw.x+side*.035f,sw.y+.026f,sw.z-.012f),
                         v3(sw.x+side*.158f,sw.y+.022f,sw.z-.012f),
                         v3(sw.x+side*.158f,sw.y-.025f,sw.z-.012f),
                         v3(sw.x+side*.035f,sw.y-.036f,sw.z-.012f));
          BR.col=v3(.32f,.32f,.33f);
          blob(v3(sw.x+side*.090f,sw.y+.006f,sw.z-.020f),.014f,.014f,.006f,4,8,0,1);
          BR.col=v3(.075f,.075f,.080f);
      }
      mx_double_quad(v3(sw.x-.030f,sw.y-.025f,sw.z-.012f),v3(sw.x+.030f,sw.y-.025f,sw.z-.012f),
                     v3(sw.x+.024f,sw.y-.145f,sw.z-.052f),v3(sw.x-.024f,sw.y-.145f,sw.z-.052f));
      blob(v3(sw.x,sw.y,sw.z-.012f),.072f,.055f,.030f,8,16,0,1);
      BR.col=v3(.55f,.55f,.56f);
      mx_double_quad(v3(sw.x-.014f,sw.y+.012f,sw.z-.043f),v3(sw.x+.014f,sw.y+.012f,sw.z-.043f),
                     v3(sw.x+.014f,sw.y+.008f,sw.z-.043f),v3(sw.x-.014f,sw.y+.008f,sw.z-.043f));
      mx_double_quad(v3(sw.x-.002f,sw.y+.009f,sw.z-.0435f),v3(sw.x+.002f,sw.y+.009f,sw.z-.0435f),
                     v3(sw.x+.002f,sw.y-.014f,sw.z-.0435f),v3(sw.x-.002f,sw.y-.014f,sw.z-.0435f));
    }

    /* sleek flat wiper blade */
    BR.m = &vm->wiper; br_reset(); BR.layer = 0; BR.mat = M_OPAQUE; BR.col = v3(0.03f, 0.03f, 0.035f);
    box(v3(0.0f, -0.004f, -0.003f), v3(0.58f, 0.004f, 0.003f));
    box(v3(0.30f, -0.005f, -0.004f), v3(0.60f, 0.005f, 0.004f));

    /* low body-coloured lip at the trailing edge of the roof */
    BR.m = &vm->body; br_reset();
    BR.mat = M_PAINT; BR.col = vm->paint;
    {
        const int N = 12;
        for (int i = 0; i < N; i++) {
            float t0 = -1.f + 2.f * i / N, t1 = -1.f + 2.f * (i + 1) / N;
            float x0 = t0 * 0.62f, x1 = t1 * 0.62f;
            float y0 = 1.165f + 0.018f * (1.f - t0 * t0), y1 = 1.165f + 0.018f * (1.f - t1 * t1);
            vec3 a = v3(x0, y0 + 0.025f, -2.33f), b = v3(x1, y1 + 0.025f, -2.33f);
            vec3 c = v3(x1, y1 - 0.012f, -2.55f + .07f*t1*t1), d = v3(x0, y0 - 0.012f, -2.55f + .07f*t0*t0);
            vec3 n = v3(0, 1, 0.15f);
            tri_n(a, d, c, n, n, n, 0,0,0,1,1,1);
            tri_n(a, c, b, n, n, n, 0,0,1,1,1,0);
            vec3 e = v3(x0, y0 - 0.045f, -2.54f + .07f*t0*t0), f = v3(x1, y1 - 0.045f, -2.54f + .07f*t1*t1);
            vec3 nb = v3(0, 0, -1);
            tri_n(d, e, f, nb, nb, nb, 0,0,0,1,1,1);
            tri_n(d, f, c, nb, nb, nb, 0,0,1,1,1,0);
        }
    }

    /* Fine door shut lines following the curved flanks. */
    BR.m=&vm->body;br_reset();BR.layer=0;BR.mat=M_OPAQUE;
    BR.col=v3_scale(vm->paint,.30f);
    for(int side=-1;side<=1;side+=2) for(int seam=0;seam<3;seam++) {
        vec3 prev0={0},prev1={0};
        const int N=20;
        for(int i=0;i<=N;i++) {
            float t=(float)i/N;
            float u=seam==0?.313f:seam==1?.455f:.698f;
            float z=(u-.5f)*vm->len;
            float y=lerpf(.34f,mx_curve(belt,10,u)-.018f,t);
            float x=mx_surface(&vm->body,0,(float)side,y,z,side*mx_side_x(wid,belt,u,y))+side*.012f;
            vec3 a=v3(x,y,z-.009f),b=v3(x,y,z+.009f);
            if(i)mx_double_quad(prev0,prev1,b,a);
            prev0=a;prev1=b;
        }
    }
    /* Bonnet shut lines omitted: the thin strips rasterised as dark speckles across the bonnet. */
    /* Fine tailgate outline around the rear number plate and lamps. */
    {
        const float pts[][2]={{.69f,1.105f},{.70f,.91f},{.62f,.65f},{.48f,.56f},{-.48f,.56f},{-.62f,.65f},{-.70f,.91f},{-.69f,1.105f}};
        for(int k=0;k<7;k++)for(int j=0;j<8;j++) {
            float t0=j/8.f,t1=(j+1)/8.f;
            vec3 q[4];
            float dx=pts[k+1][0]-pts[k][0],dy=pts[k+1][1]-pts[k][1];
            float l=sqrtf(dx*dx+dy*dy);
            for(int e=0;e<4;e++) {
                float t=(e==1||e==2)?t1:t0,sg=e<2?-1.f:1.f;
                float x=lerpf(pts[k][0],pts[k+1][0],t)-dy/l*.004f*sg;
                float y=lerpf(pts[k][1],pts[k+1][1],t)+dx/l*.004f*sg;
                q[e]=v3(x,y,mx_fascia_z(0,x,y)-.005f);
            }
            mx_double_quad(q[0],q[1],q[2],q[3]);
        }
    }

    /* Model X glazing coordinates: longitudinal position, side or roof surface. */
    for(int i=0;i<vm->glass.n;i++) {
        V *v=&vm->glass.v[i];
        v->uv[0]=v->p[2]/vm->len+.5f;
        v->uv[1]=2.0f+(fabsf(v->n[0])<.72f?1.0f:0.0f);
    }
    br_reset();

    build_wheel(vm, vm->wheel_r, 0.275f, 0);
}
static void tv_tri(vec3 a,vec3 b,vec3 c,vec3 out) {
    vec3 n=v3_cross(v3_sub(b,a),v3_sub(c,a));
    if(v3_len(n)<1e-8f)return;
    n=v3_norm(n);
    if(n.x*out.x+n.y*out.y+n.z*out.z<0){vec3 t=b;b=c;c=t;n=v3_scale(n,-1);}
    tri_n(a,b,c,n,n,n,0,0,1,0,1,1);
}
static void tv_quad(vec3 a,vec3 b,vec3 c,vec3 d,vec3 out) {
    tv_tri(a,b,c,out);tv_tri(a,c,d,out);
}
static void tv_disc(vec3 c,vec3 u,vec3 v,vec3 n,float r,int sides) {
    for(int k=0;k<sides;k++) {
        float a=TAU*k/sides,b=TAU*(k+1)/sides;
        vec3 p=v3_add(c,v3_add(v3_scale(u,cosf(a)*r),v3_scale(v,sinf(a)*r)));
        vec3 q=v3_add(c,v3_add(v3_scale(u,cosf(b)*r),v3_scale(v,sinf(b)*r)));
        tv_tri(c,p,q,n);
    }
}
static void tv_round_lamp(vec3 c,float r,int front,int group,vec3 col) {
    float f=front?1.f:-1.f;
    vec3 n=v3(0,0,f),u=v3(1,0,0),v=v3(0,1,0);
    int sm=BR.mat,sl=BR.layer;float se=BR.emis;vec3 sc=BR.col;
    BR.layer=0;BR.mat=M_CHROME;BR.col=v3(.32f,.33f,.32f);
    tv_disc(c,u,v,n,r*1.16f,16);
    BR.mat=M_LAMP;BR.emis=group/255.f;BR.col=col;
    tv_disc(v3_add(c,v3_scale(n,.008f)),u,v,n,r,16);
    BR.mat=sm;BR.layer=sl;BR.emis=se;BR.col=sc;
}
typedef struct {float z,w,lo,hi,bevel;} tv_sec;
static float tv_arch(const vmodel *vm,float z) {
    float y=-10;
    if(!vm)return y;
    for(int a=0;a<2;a++) {
        float r=vm->wheel_r, R=r+.065f;
        float dz=z-(a?vm->rear_axle:vm->front_axle);
        if(fabsf(dz)<R)y=fmaxf(y,r+sqrtf(R*R-dz*dz));
    }
    return y;
}
static void traffic_shell(const tv_sec *sec,int n,const vmodel *vm,vec3 paint) {
    float zs[180];int nz=0;
    for(int i=0;i<n;i++)zs[nz++]=sec[i].z;
    if(vm)for(int a=0;a<2;a++) {
        float R=vm->wheel_r+.065f,c=a?vm->rear_axle:vm->front_axle;
        for(int k=0;k<=12;k++) {
            float z=c-R*cosf(PI*k/12);
            if(z>sec[0].z&&z<sec[n-1].z)zs[nz++]=z;
        }
        for(int e=-1;e<=1;e+=2){float z=c+e*(R+.002f);if(z>sec[0].z&&z<sec[n-1].z)zs[nz++]=z;}
    }
    for(int i=1;i<nz;i++){float z=zs[i];int j=i;while(j>0&&zs[j-1]>z){zs[j]=zs[j-1];j--;}zs[j]=z;}
    enum{K=12};
    vec3 prev[K],cur[K];tv_sec pc=sec[0];int saved=0;
    BR.layer=0;BR.mat=M_PAINT;BR.col=paint;
    for(int i=0;i<nz;i++) {
        if(i&&zs[i]-zs[i-1]<.0001f)continue;
        float z=zs[i];int j=0;while(j<n-2&&z>sec[j+1].z)j++;
        float t=clampf((z-sec[j].z)/(sec[j+1].z-sec[j].z),0,1);
        tv_sec c={z,lerpf(sec[j].w,sec[j+1].w,t),lerpf(sec[j].lo,sec[j+1].lo,t),
                  lerpf(sec[j].hi,sec[j+1].hi,t),lerpf(sec[j].bevel,sec[j+1].bevel,t)};
        float w=c.w,lo=fmaxf(c.lo,tv_arch(vm,z)),hi=c.hi,b=c.bevel;
        float top=hi-b*1.5f;
        float l1=fminf(lo+fminf(b*.5f,.025f),top-.01f);
        float mid=clampf(lerpf(c.lo,hi,.62f),l1,top);
        float xy[K][2]={
            {-w+b*.5f,lo},{w-b*.5f,lo},{w,l1},
            {w,mid},{w,top},{w-b*.3f,hi-b*.45f},{w-b,hi},
            {-w+b,hi},{-w+b*.3f,hi-b*.45f},{-w,top},
            {-w,mid},{-w,l1}
        };
        for(int k=0;k<K;k++)cur[k]=v3(xy[k][0],xy[k][1],z);
        vec3 cap=v3(0,(lo+hi)*.5f,z);
        if(!saved)for(int k=0;k<K;k++)tv_tri(cap,cur[k],cur[(k+1)%K],v3(0,0,-1));
        else {
            vec3 center=v3(0,(pc.lo+pc.hi+c.lo+c.hi)*.25f,(pc.z+c.z)*.5f);
            for(int k=0;k<K;k++) {
                int q=(k+1)%K;
                vec3 m=v3_scale(v3_add(v3_add(prev[k],prev[q]),v3_add(cur[q],cur[k])),.25f);
                tv_quad(prev[k],prev[q],cur[q],cur[k],v3(m.x,m.y-center.y,0));
            }
        }
        if(i==nz-1)for(int k=0;k<K;k++)tv_tri(cap,cur[k],cur[(k+1)%K],v3(0,0,1));
        memcpy(prev,cur,sizeof prev);pc=c;saved=1;
    }
    if(vm) {
        float w=0;for(int j=0;j<n;j++)w=fmaxf(w,sec[j].w);
        for(int a=0;a<2;a++)for(int side=-1;side<=1;side+=2) {
            float zc=a?vm->rear_axle:vm->front_axle,R=vm->wheel_r+.065f;
            for(int k=0;k<12;k++) {
                float a0=PI*k/12,a1=PI*(k+1)/12;
                vec3 p0=v3(0,vm->wheel_r+sinf(a0)*R,zc+cosf(a0)*R);
                vec3 p1=v3(0,vm->wheel_r+sinf(a1)*R,zc+cosf(a1)*R);
                BR.layer=0;BR.mat=M_OPAQUE;BR.col=v3(.025f,.026f,.028f);
                tv_tri(v3(side*.58f,vm->wheel_r-.12f,zc),v3(side*.58f,p0.y,p0.z),v3(side*.58f,p1.y,p1.z),v3(side,0,0));
                mx_double_quad(v3(side*.58f,p0.y,p0.z),v3(side*.58f,p1.y,p1.z),v3(side*w,p1.y,p1.z),v3(side*w,p0.y,p0.z));
                BR.col=v3(.10f,.10f,.105f);
                float x=side*(w+.006f);
                tv_quad(v3(x,p0.y,p0.z),v3(x,p1.y,p1.z),
                    v3(x,vm->wheel_r+sinf(a1)*(R+.04f),zc+cosf(a1)*(R+.04f)),
                    v3(x,vm->wheel_r+sinf(a0)*(R+.04f),zc+cosf(a0)*(R+.04f)),v3(side,0,0));
            }
        }
    }
}
static void tv_orient_glass(mesh *m,vec3 c) {
    for(int i=0;i+2<m->n;i+=3) {
        V *v=&m->v[i];
        float d=0;
        for(int k=0;k<3;k++) {
            float cc=k==0?c.x:k==1?c.y:c.z;
            float mid=(v[0].p[k]+v[1].p[k]+v[2].p[k])/3.f;
            d+=v[0].n[k]*(mid-cc);
        }
        if(d<0) {
            V t=v[1];v[1]=v[2];v[2]=t;
            for(int j=0;j<3;j++)for(int k=0;k<3;k++)v[j].n[k]*=-1;
        }
    }
}

static void build_hatch(void) {
    vmodel *vm = &VM[VT_HATCH];
    vm->len = 4.15f; vm->wid = 1.78f; vm->hgt = 1.48f; vm->track = 1.52f; vm->wheel_r = 0.31f; vm->front_axle = 1.30f; vm->rear_axle = -1.25f;
    vm->paint = v3(0.5f, 0.5f, 0.5f);
    static const float top[] = { 0.0f, 1.0f, 0.04f, 1.30f, 0.12f, 1.44f, 0.50f, 1.48f, 0.60f, 1.38f, 0.72f, 1.00f, 0.85f, 0.92f, 1.0f, 0.77f };
    static const float belt[] = { 0.0f, 0.95f, 0.20f, 0.98f, 0.70f, 0.94f, 0.85f, 0.87f, 1.0f, 0.73f };
    static const float bot[] = { 0.0f, 0.36f, 0.08f, 0.22f, 0.92f, 0.22f, 1.0f, 0.32f };
    static const float wid[] = { 0.0f, 0.78f, 0.06f, 0.87f, 0.85f, 0.88f, 1.0f, 0.80f };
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
    BR.col=v3(.055f,.055f,.06f);
    box(v3(-0.32f, 0.55f, fz - 0.05f), v3(0.32f, 0.65f, fz + 0.034f));
    box(v3(-0.62f, 0.33f, fz - 0.04f), v3(0.62f, 0.37f, fz + 0.038f));
    box(v3(-0.56f, 0.28f, -fz - 0.01f), v3(0.56f, 0.40f, -fz + 0.08f));
    for (int s = -1; s <= 1; s += 2) {
        BR.layer=0;BR.mat=M_OPAQUE;BR.col=v3(.07f,.07f,.075f);
        tube(v3(s*.82f,.98f,.51f),v3(s*.94f,1.00f,.51f),.025f,.025f,6,1);
        blob(v3(s*.96f,1.02f,.51f),.09f,.055f,.065f,4,8,0,1);
        tv_quad(v3(s*.35f,.525f,fz+.036f),v3(s*.68f,.545f,fz+.036f),v3(s*.68f,.675f,fz+.036f),v3(s*.35f,.655f,fz+.036f),v3(0,0,1));
        lamp_quad(v3(s*.515f,.60f,fz+.042f),.145f,.048f,v3(0,0,1),LAMP_HEAD,v3(1,1,1));
        lamp_quad(v3(s*.53f,.83f,-fz-.035f),.12f,.065f,v3(0,0,-1),LAMP_TAIL,v3(1,.05f,.03f));
        lamp_quad(v3(s*.52f,.46f,fz+.025f),.07f,.022f,v3(0,0,1),LAMP_IND,v3(.95f,.43f,.04f));
        for(int k=0;k<2;k++) {
            float z=-.65f+k*.85f;
            BR.layer=0;BR.mat=M_OPAQUE;BR.col=v3(.10f,.10f,.11f);
            box(v3(s*.895f-.012f,.88f,z),v3(s*.895f+.012f,.905f,z+.12f));
        }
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
    static const tv_sec van[] = {
        {-2.65f,.89f,.46f,2.12f,.08f}, {-2.60f,.97f,.38f,2.26f,.12f},
        {-2.45f,.99f,.36f,2.30f,.14f}, {  .96f,.99f,.36f,2.30f,.14f},
        { 1.10f,.98f,.36f,2.24f,.12f}, { 1.98f,.97f,.36f,1.17f,.07f},
        { 2.12f,.97f,.36f,1.12f,.07f}, { 2.49f,.95f,.38f, .99f,.08f},
        { 2.59f,.88f,.46f, .91f,.07f}
    };
    traffic_shell(van,sizeof van/sizeof van[0],vm,P);
    /* raked cab: windscreen + side windows + twin rear door windows */
    BR.m=&vm->glass;BR.mat=M_GLASS;BR.col=v3(.02f,.025f,.03f);
    tv_quad(v3(.86f,1.27f,1.915f),v3(-.86f,1.27f,1.915f),
            v3(-.84f,2.14f,1.205f),v3(.84f,2.14f,1.205f),v3(0,1,1));
    for(int side=-1;side<=1;side+=2) {
        float x=side*.997f;
        tv_quad(v3(x,1.24f,.28f),v3(x,1.24f,1.86f),v3(x,1.99f,1.25f),v3(x,1.99f,.28f),v3(side,0,0));
        tv_quad(v3(side*.10f,1.38f,-2.658f),v3(side*.75f,1.38f,-2.658f),
                v3(side*.75f,2.04f,-2.658f),v3(side*.10f,2.04f,-2.658f),v3(0,0,-1));
    }
    BR.m=&vm->body;
    boxv(v3(-1.00f, 0.30f, 2.48f), v3(1.00f, 0.62f, 2.66f), v3(0.12f, 0.12f, 0.13f), M_OPAQUE);   /* bumper */
    boxv(v3(-0.53f, 0.66f, 2.56f), v3(0.53f, 0.87f, 2.62f), v3(0.07f, 0.07f, 0.08f), M_OPAQUE);
    for(int k=0;k<3;k++)boxv(v3(-.51f,.69f+k*.065f,2.62f),v3(.51f,.705f+k*.065f,2.63f),v3(.35f,.35f,.35f),M_CHROME);   /* grille */
    boxv(v3(-1.00f, 0.30f, -2.72f), v3(1.00f, 0.56f, -2.60f), v3(0.12f, 0.12f, 0.13f), M_OPAQUE); /* rear step */
    boxv(v3(-0.015f, 0.56f, -2.665f), v3(0.015f, 2.28f, -2.64f), v3(0.12f, 0.12f, 0.12f), M_OPAQUE); /* rear door seam */
    /* black side rubbing strips & big van wing mirrors */
    for (int s = -1; s <= 1; s += 2) {
        boxv(v3(s * 0.99f - 0.015f, 0.86f, -2.40f), v3(s * 0.99f + 0.015f, 0.92f, 2.25f), v3(0.12f, 0.12f, 0.13f), M_OPAQUE);
        BR.layer=0;BR.mat=M_OPAQUE;BR.col=v3(.08f,.08f,.09f);
        tube(v3(s*.96f,1.32f,1.65f),v3(s*1.10f,1.40f,1.65f),.025f,.025f,6,1);
        blob(v3(s*1.11f,1.48f,1.65f),.055f,.15f,.075f,4,8,0,1);
        tv_round_lamp(v3(s*.72f,.77f,2.602f),.105f,1,LAMP_HEAD,v3(1,1,1));
        /* sliding-door seams, handles and indicators */
        BR.layer=0;BR.mat=M_OPAQUE;BR.col=v3(.30f,.31f,.30f);
        for(int k=0;k<3;k++) {
            float z=k==0?-.85f:k==1?.18f:.26f;
            if(k==2)continue;
            tube(v3(s*.994f,.80f,z),v3(s*.994f,2.04f,z),.007f,.007f,4,1);
        }
        boxv(v3(s*1.005f-.012f,1.12f,.06f),v3(s*1.005f+.012f,1.15f,.22f),v3(.08f,.08f,.08f),M_OPAQUE);
        lamp_quad(v3(s*.65f,.54f,2.665f),.09f,.035f,v3(0,0,1),LAMP_IND,v3(.95f,.43f,.04f));
        boxv(v3(s*.35f-.10f,1.16f,-2.68f),v3(s*.35f+.10f,1.20f,-2.65f),v3(.08f,.08f,.08f),M_OPAQUE);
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
    static const tv_sec bonnet[] = {
        {-.35f,.44f,.85f,1.66f,.10f}, {-.20f,.48f,.85f,1.72f,.14f},
        { 1.65f,.43f,.85f,1.60f,.14f}, { 2.00f,.40f,.88f,1.53f,.12f},
        { 2.08f,.36f,.91f,1.48f,.10f}
    };
    traffic_shell(bonnet,5,NULL,P);
    for(int side=-1;side<=1;side+=2) {
        for(int k=0;k<7;k++) {
            float z=.92f+k*.105f;
            boxv(v3(side*.455f-.008f,1.12f,z),v3(side*.455f+.008f,1.37f,z+.045f),D,M_OPAQUE);
        }
        /* entry steps and cab mirrors */
        boxv(v3(side*.76f-.18f,.65f,-.02f),v3(side*.76f+.18f,.70f,.34f),D,M_OPAQUE);
        boxv(v3(side*.73f-.16f,.94f,-.02f),v3(side*.73f+.16f,.99f,.28f),D,M_OPAQUE);
        BR.layer=0;BR.mat=M_OPAQUE;BR.col=D;
        tube(v3(side*.70f,2.27f,.12f),v3(side*1.02f,2.30f,.19f),.022f,.022f,6,1);
        blob(v3(side*1.03f,2.25f,.19f),.065f,.13f,.035f,4,8,0,1);
    }
    for(int k=0;k<5;k++)boxv(v3(-.36f,1.00f+k*.105f,2.18f),v3(.36f,1.025f+k*.105f,2.20f),v3(.42f,.43f,.39f),M_CHROME);

    boxv(v3(-0.50f, 0.55f, -1.25f), v3(0.50f, 1.10f, 0.35f), D, M_OPAQUE);             /* chassis */
    boxv(v3(-0.42f, 0.94f, 2.08f), v3(0.42f, 1.56f, 2.18f), v3(0.08f, 0.08f, 0.08f), M_OPAQUE); /* grille */
    boxv(v3(-0.44f, 0.62f, 2.05f), v3(0.44f, 0.92f, 2.38f), v3(0.16f, 0.16f, 0.17f), M_OPAQUE); /* front ballast weights */
    /* vertical exhaust stack */
    BR.col = D; BR.mat = M_OPAQUE;
    tube(v3(0.50f, 1.10f, 0.72f), v3(0.54f, 2.82f, 0.68f), 0.055f, 0.048f, 8, 1);
    /* cab floor, curved rear mudguards over the huge rear tyres, pillars & roof */
    boxv(v3(-0.76f, 1.12f, -1.35f), v3(0.76f, 1.26f, 0.20f), P, M_PAINT);
    for (int s = -1; s <= 1; s += 2) {
        for(int k=0;k<12;k++) {
            float a0=-.30f+(PI+.60f)*k/12,a1=-.30f+(PI+.60f)*(k+1)/12;
            float x0=s*.96f-.23f,x1=s*.96f+.23f;
            vec3 out=v3(0,sinf((a0+a1)*.5f),cosf((a0+a1)*.5f));
            BR.layer=0;BR.mat=M_PAINT;BR.col=P;
            tv_quad(v3(x0,.85f+sinf(a0)*.94f,-.95f+cosf(a0)*.94f),
                    v3(x1,.85f+sinf(a0)*.94f,-.95f+cosf(a0)*.94f),
                    v3(x1,.85f+sinf(a1)*.94f,-.95f+cosf(a1)*.94f),
                    v3(x0,.85f+sinf(a1)*.94f,-.95f+cosf(a1)*.94f),out);
            float xo=s*1.19f;
            tv_quad(v3(xo,.85f+sinf(a0)*.88f,-.95f+cosf(a0)*.88f),
                    v3(xo,.85f+sinf(a0)*.94f,-.95f+cosf(a0)*.94f),
                    v3(xo,.85f+sinf(a1)*.94f,-.95f+cosf(a1)*.94f),
                    v3(xo,.85f+sinf(a1)*.88f,-.95f+cosf(a1)*.88f),v3(s,0,0));
        }
        for(int k=0;k<6;k++) {
            float a0=.15f+(PI-.30f)*k/6,a1=.15f+(PI-.30f)*(k+1)/6;
            BR.layer=0;BR.mat=M_PAINT;BR.col=P;
            tv_quad(v3(s*.73f,.50f+sinf(a0)*.56f,1.30f+cosf(a0)*.56f),
                    v3(s*1.15f,.50f+sinf(a0)*.56f,1.30f+cosf(a0)*.56f),
                    v3(s*1.15f,.50f+sinf(a1)*.56f,1.30f+cosf(a1)*.56f),
                    v3(s*.73f,.50f+sinf(a1)*.56f,1.30f+cosf(a1)*.56f),
                    v3(0,sinf((a0+a1)*.5f),cosf((a0+a1)*.5f)));
        }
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
    BR.layer=0;BR.mat=M_OPAQUE;BR.col=D;
    tube(v3(0,2.98f,-.50f),v3(0,3.02f,-.50f),.085f,.085f,10,1);
    BR.col=v3(.95f,.48f,.04f);BR.mat=M_GLOSS;
    blob(v3(0,3.07f,-.50f),.07f,.075f,.07f,4,10,0,1);
    BR.col=D;BR.mat=M_OPAQUE;
    tube(v3(.54f,2.82f,.68f),v3(.54f,2.88f,.56f),.048f,.048f,8,1);
    plate_quad(v3(0.0f, 2.90f, -1.435f), 0.22f, 0.050f, v3(0, 0, -1), 3);
    build_wheel(vm, vm->wheel_r, 0.34f, 2);
}
static void build_4x4(void) {
    vmodel *vm = &VM[VT_4X4];
    vm->len = 4.5f; vm->wid = 1.9f; vm->hgt = 2.0f; vm->track = 1.58f; vm->wheel_r = 0.40f; vm->front_axle = 1.35f; vm->rear_axle = -1.20f;
    vm->paint = rgb(40, 66, 50);
    BR.m = &vm->body; br_reset();
    vec3 P = vm->paint;
    static const tv_sec lower[] = {
        {-2.10f,.86f,.54f,1.20f,.05f}, {-2.04f,.92f,.50f,1.25f,.06f},
        {  .70f,.92f,.50f,1.25f,.06f}, { 2.03f,.92f,.50f,1.20f,.07f},
        { 2.15f,.86f,.55f,1.14f,.06f}
    };
    static const tv_sec upper[] = {
        {-2.05f,.84f,1.23f,1.88f,.08f}, {-1.99f,.88f,1.23f,1.95f,.09f},
        {  .58f,.88f,1.23f,1.95f,.09f}, {  .65f,.84f,1.23f,1.90f,.07f}
    };
    traffic_shell(lower,5,vm,P);
    traffic_shell(upper,4,NULL,v3(.92f,.92f,.88f));
    BR.m = &vm->glass; BR.mat = M_GLASS; BR.col = v3(0.02f, 0.025f, 0.03f);
    for(int side=-1;side<=1;side+=2) {
        tv_quad(v3(side*.025f,1.29f,.675f),v3(side*.80f,1.29f,.675f),
                v3(side*.78f,1.85f,.667f),v3(side*.025f,1.85f,.667f),v3(0,0,1));
    }
    tv_quad(v3(-.72f,1.32f,-2.057f),v3(.72f,1.32f,-2.057f),
            v3(.72f,1.84f,-2.057f),v3(-.72f,1.84f,-2.057f),v3(0,0,-1));
    for (int s = -1; s <= 1; s += 2) { float x = s * 0.89f;
        if (s > 0) quad_uv(v3(x, 1.32f, -1.90f), v3(x, 1.32f, 0.55f), v3(x, 1.85f, 0.55f), v3(x, 1.85f, -1.90f), 0, 0, 1, 1);
        else quad_uv(v3(x, 1.32f, 0.55f), v3(x, 1.32f, -1.90f), v3(x, 1.85f, -1.90f), v3(x, 1.85f, 0.55f), 0, 0, 1, 1); }
    BR.m = &vm->body;
    boxv(v3(-0.95f, 0.40f, 2.10f), v3(0.95f, 0.60f, 2.30f), v3(0.08f, 0.08f, 0.08f), M_OPAQUE);
    boxv(v3(-0.50f, 0.75f, 2.15f), v3(0.50f, 1.15f, 2.19f), v3(0.10f, 0.10f, 0.10f), M_OPAQUE);
    BR.col = v3(0.08f, 0.08f, 0.08f); BR.mat = M_OPAQUE; tube(v3(0, 0.90f, -2.10f), v3(0, 0.90f, -2.35f), 0.38f, 0.38f, 12, 1);   /* rear spare wheel */
    for (int s = -1; s <= 1; s += 2) {
        /* Defender window pillars, step rails and wing mirrors */
        for(int k=0;k<3;k++) {
            float z=-1.15f+k*.78f;
            boxv(v3(s*.90f-.018f,1.29f,z-.035f),v3(s*.90f+.018f,1.88f,z+.035f),P,M_PAINT);
        }
        boxv(v3(s*.96f-.08f,.43f,-.67f),v3(s*.96f+.08f,.49f,.82f),v3(.08f,.08f,.08f),M_OPAQUE);
        for(int k=0;k<2;k++) {
            float z=-.62f+k*.80f;
            boxv(v3(s*.926f-.012f,1.10f,z),v3(s*.926f+.012f,1.13f,z+.13f),v3(.06f,.06f,.06f),M_OPAQUE);
        }
        BR.layer=0;BR.mat=M_OPAQUE;BR.col=v3(.08f,.08f,.08f);
        tube(v3(s*.88f,1.34f,.62f),v3(s*1.04f,1.37f,.62f),.025f,.025f,6,1);
        blob(v3(s*1.05f,1.43f,.62f),.055f,.11f,.045f,4,8,0,1);
        tv_round_lamp(v3(s*.69f,.96f,2.166f),.105f,1,LAMP_HEAD,v3(1,.98f,.92f));
        lamp_quad(v3(s*.69f,.70f,2.165f),.075f,.035f,v3(0,0,1),LAMP_IND,v3(.95f,.43f,.04f));
        lamp_quad(v3(s * 0.84f, 0.95f, -2.11f), 0.05f, 0.12f, v3(0, 0, -1), LAMP_TAIL, v3(1, 0.05f, 0.03f));
    }
    BR.layer=0;BR.mat=M_OPAQUE;BR.col=P;
    tv_disc(v3(0,.90f,-2.357f),v3(1,0,0),v3(0,1,0),v3(0,0,-1),.27f,20);
    boxv(v3(-.95f,.40f,-2.20f),v3(.95f,.56f,-2.06f),v3(.08f,.08f,.08f),M_OPAQUE);
    for(int k=0;k<5;k++)boxv(v3(-.46f,.80f+k*.065f,2.19f),v3(.46f,.815f+k*.065f,2.20f),v3(.30f,.31f,.29f),M_CHROME);
    plate_quad(v3(0.0f, 0.50f,  2.315f), 0.24f, 0.052f, v3(0, 0,  1), 2);
    BR.layer=0;BR.mat=M_OPAQUE;
    plate_quad(v3(0.55f, 0.64f, -2.115f), 0.22f, 0.048f, v3(0, 0, -1), 3);
    build_wheel(vm, vm->wheel_r, 0.26f, 1);
}
static void build_models(void) {
    for (int t = 0; t < NTT; t++) build_tree(t);
    build_modelx(); build_hatch(); build_van(); build_tractor(); build_4x4();
    /* Outward-facing glazing restores windows previously removed by back-face culling. */
    tv_orient_glass(&VM[VT_HATCH].glass,v3(0,.85f,0));
    tv_orient_glass(&VM[VT_VAN].glass,v3(0,1.5f,0));
    tv_orient_glass(&VM[VT_TRACTOR].glass,v3(0,2.0f,-.57f));
    tv_orient_glass(&VM[VT_4X4].glass,v3(0,1.5f,-.7f));
}
