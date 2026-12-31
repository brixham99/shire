/* by_chunk.c - builds one 64 m chunk of countryside (terrain grid, road surface, junction aprons, hedges, walls,
 * fences, gates, humpback bridges, brooks and lakes, telegraph poles, cottages, trees) on a worker thread.
 * lod 0: full detail (2 m terrain, leafy hedge fringe); lod 1: the distance version (4 m terrain, plain hedges). */

typedef struct { float p[3]; int8_t n[4]; uint8_t a[4]; } TV;   /* a: road-edge dist*10, water, yard, roadside hedge ao */
typedef struct { float x, y, z, s, yaw; uint8_t type, hue, pad[2]; } tinst;
enum { T_OAK, T_OAK2, T_ASH, T_BEECH, T_WILLOW, T_THORN, NTT };
typedef struct { double x, z; float y, w, d, yaw; int kind; uint32_t h; } house;

typedef struct chunk {
    int cx, cz, lod;
    volatile int state;            /* 0 free 1 queued 2 building 3 built 4 on gpu */
    int want; unsigned used;
    TV *tv; int ntv; int tn;       /* terrain grid (tn+1)^2 */
    mesh wm, rm, wa, cm;           /* world, road, water, alpha cards */
    tinst *tr; int ntr, ctr;
    float lo[3], hi[3];
    int nsign; struct { float x, y, z; char text[96]; } sign[4];
    /* gpu */
    unsigned vbo[5], vao[5]; int n[5];
} chunk;

static __thread double CX0, CZ0;   /* corner of the chunk being built */
static inline vec3 LP(double x, float y, double z) { return v3((float)(x - CX0), y, (float)(z - CZ0)); }

static void tree_add(chunk *c, double x, float y, double z, float s, int type, uint32_t h) {
    if (c->ntr == c->ctr) { c->ctr = c->ctr ? c->ctr * 2 : 64; c->tr = realloc(c->tr, sizeof(tinst) * c->ctr); }
    tinst *t = &c->tr[c->ntr++];
    t->x = (float)(x - CX0); t->y = y; t->z = (float)(z - CZ0); t->s = s; t->yaw = (h & 1023) / 1023.0f * TAU; t->type = (uint8_t)type; t->hue = (uint8_t)(h >> 12);
}

/* ---------------------------------------------------------------- junctions */
static float edge_trim0(const redge *e) { return junction_r(e->i, e->j); }
static float edge_trim1(const redge *e) { return e->dir == 0 ? junction_r(e->i + 1, e->j) : junction_r(e->i, e->j + 1); }

/* ---------------------------------------------------------------- roadside boundaries */
enum { B_NONE, B_HEDGE, B_WALL, B_FENCE, B_LOWWALL };
typedef struct { int kind; float verge; } rside;
static int near_village(const hood *H, double x, double z, float r) {
    for (int k = 0; k < H->nnode; k++) if (H->node[k].village) { double dx = x - H->node[k].x, dz = z - H->node[k].z; if (dx * dx + dz * dz < r * r) return 1; }
    return 0;
}
static rside roadside(const redge *e, int side, float s) {
    rside r; int sg = (int)floorf(s / 95.0f);
    float f = ihf(e->i * 4 + e->dir * 2 + (side > 0), e->j * 977 + sg, 120);
    float v = ihf(e->i * 4 + e->dir * 2 + (side > 0), e->j, 121);
    if (e->type == 1) { r.kind = f < 0.84f ? B_HEDGE : f < 0.95f ? B_WALL : B_FENCE; r.verge = 0.45f + 0.6f * v; }
    else { r.kind = f < 0.56f ? B_HEDGE : f < 0.72f ? B_WALL : f < 0.88f ? B_FENCE : B_NONE; r.verge = 1.4f + 1.6f * v; }
    return r;
}

/* ---------------------------------------------------------------- villages */
#define MAXH 40
static int village_houses(const hood *H, const rnode *n, int ni, int nj, house *out) {
    int cnt = 0;
    int ei[4], ej[4], ed[4], ae[4]; int ne = node_roads(ni, nj, ei, ej, ed, ae);
    for (int k = 0; k < ne; k++) {
        redge *e = 0; for (int q = 0; q < H->nroad; q++) if (H->road[q]->i == ei[k] && H->road[q]->j == ej[k] && H->road[q]->dir == ed[k]) e = H->road[q];
        if (!e) continue;
        uint32_t base = ihash(ei[k] * 2 + ed[k], ej[k], 140);
        float smax = 70 + (base & 63);
        for (int side = -1; side <= 1; side += 2) {
            float d = junction_r(ni, nj) + 8 + ((base >> 8) & 7);
            int q = 0;
            while (d < smax && cnt < MAXH) {
                uint32_t h = ihash(ei[k] * 8 + ed[k] * 4 + (side > 0) * 2, ej[k] * 131 + q, 141); q++;
                float w = 7.5f + (h & 7) * 0.5f, dep = 5.2f + ((h >> 3) & 3) * 0.5f;
                if (((h >> 6) & 7) < 6) {
                    float s = ae[k] ? e->len - d - w * 0.5f : d + w * 0.5f;
                    float x, z, y, tx, tz; edge_at(e, s, &x, &z, &y, &tx, &tz);
                    float set = e->hw + 3.5f + ((h >> 9) & 3) * 1.2f + dep * 0.5f;
                    double hx = e->ox + x - tz * side * set, hz = e->oz + z + tx * side * set;
                    /* stay clear of every road and other houses */
                    rhit rr; int ok = 1;
                    if (road_near(H, hx, hz, 30, &rr) && rr.d < rr.hw + 2.5f + dep * 0.5f + 0.5f && rr.e != e) ok = 0;
                    for (int o = 0; o < cnt && ok; o++) { double dx = out[o].x - hx, dz = out[o].z - hz; if (dx * dx + dz * dz < 81) ok = 0; }
                    for (int l = 0; l < H->nlake && ok; l++) if (lake_rn(H, l, hx, hz) < 1.5f) ok = 0;
                    float sd = stream_near(H, hx, hz, 14, 0, 0); if (sd < 12) ok = 0;
                    if (ok) {
                        house *o = &out[cnt++]; o->x = hx; o->z = hz; o->w = w; o->d = dep; o->h = h;
                        o->yaw = atan2f(-tz * side, tx * side) ; o->y = y; o->kind = (h >> 12) % 6;
                        /* yaw: house local +z faces the road */
                        o->yaw = atan2f(tz * side, -tx * side);
                        o->yaw = atan2f(-(-tz * side), -(tx * side));
                    }
                }
                d += w + 1.5f + ((h >> 14) & 7) * 1.4f;
            }
        }
    }
    return cnt;
}
static int house_block(const house *hs, int n, double x, double z, float pad) {
    for (int k = 0; k < n; k++) { double dx = x - hs[k].x, dz = z - hs[k].z; float r = fmaxf(hs[k].w, hs[k].d) * 0.6f + pad; if (dx * dx + dz * dz < r * r) return 1; }
    return 0;
}

/* ---------------------------------------------------------------- crafted pieces (brush in chunk-local space) */
static vec3 hedge_col(uint32_t h, float n) {
    static const int P[6][3] = { { 62, 92, 40 }, { 54, 84, 36 }, { 74, 100, 42 }, { 44, 70, 34 }, { 82, 104, 50 }, { 58, 80, 46 } };
    const int *c = P[h % 6]; float k = 0.82f + 0.36f * n;
    return v3(c[0] / 255.f * k, c[1] / 255.f * k, c[2] / 255.f * k);
}
/* a run of hedge along local points (x, ground y, z): dense solid superellipse, outward CCW, rounded solid end caps */
static void hedge_cap(const vec3 *R, const vec3 *N, const float *Varc, int NS, vec3 base, vec3 dir, float hh, float ww, float u, vec3 col, int flip) {
    /* 2-ring rounded dome cap reaching all the way into the ground (-0.38m) so you can never see inside from any angle */
    vec3 mid[11], midN[11];
    vec3 ctr = v3_add(base, v3(0, hh * 0.36f, 0));
    vec3 tip = v3_add(ctr, v3_scale(dir, ww * 0.80f));
    vec3 tipBot = v3_add(base, v3_add(v3_scale(dir, ww * 0.52f), v3(0, -0.38f, 0)));
    for (int k = 0; k < NS; k++) {
        vec3 off = v3_sub(R[k], ctr);
        mid[k] = v3_add(ctr, v3_add(v3_scale(off, 0.58f), v3_scale(dir, ww * 0.46f)));
        if (k == 0 || k == NS - 1) mid[k].y = base.y - 0.38f;
        midN[k] = v3_norm(v3_add(v3_scale(N[k], 0.60f), v3_scale(dir, 0.80f)));
    }
    vec3 tipN = dir;
    float du = flip ? 0.28f : -0.28f;
    for (int k = 0; k < NS - 1; k++) {
        float v0 = Varc[k], v1 = Varc[k + 1];
        float hfrac = sinf(PI * ((k + 0.5f) / (NS - 1)));
        vec3 c0 = v3_scale(col, 0.72f + 0.30f * hfrac);
        if (!flip) {
            vert(R[k], N[k], u, v0, c0); vert(mid[k], midN[k], u + du, v0, c0); vert(mid[k + 1], midN[k + 1], u + du, v1, c0);
            vert(R[k], N[k], u, v0, c0); vert(mid[k + 1], midN[k + 1], u + du, v1, c0); vert(R[k + 1], N[k + 1], u, v1, c0);
            vert(mid[k], midN[k], u + du, v0, c0); vert(tip, tipN, u + du * 2, Varc[NS / 2], c0); vert(mid[k + 1], midN[k + 1], u + du, v1, c0);
        } else {
            vert(R[k], N[k], u, v0, c0); vert(R[k + 1], N[k + 1], u, v1, c0); vert(mid[k + 1], midN[k + 1], u + du, v1, c0);
            vert(R[k], N[k], u, v0, c0); vert(mid[k + 1], midN[k + 1], u + du, v1, c0); vert(mid[k], midN[k], u + du, v0, c0);
            vert(mid[k], midN[k], u + du, v0, c0); vert(mid[k + 1], midN[k + 1], u + du, v1, c0); vert(tip, tipN, u + du * 2, Varc[NS / 2], c0);
        }
    }
    /* lower front skirt from mid[0] and mid[NS-1] to tipBot and tip so there is zero gap at ground level */
    vec3 cBot = v3_scale(col, 0.70f);
    if (!flip) {
        vert(mid[0], midN[0], u + du, 0.0f, cBot); vert(tipBot, dir, u + du * 1.5f, 0.0f, cBot); vert(tip, tipN, u + du * 2, 0.5f, cBot);
        vert(tipBot, dir, u + du * 1.5f, 0.0f, cBot); vert(mid[NS - 1], midN[NS - 1], u + du, 0.0f, cBot); vert(tip, tipN, u + du * 2, 0.5f, cBot);
    } else {
        vert(mid[0], midN[0], u + du, 0.0f, cBot); vert(tip, tipN, u + du * 2, 0.5f, cBot); vert(tipBot, dir, u + du * 1.5f, 0.0f, cBot);
        vert(tipBot, dir, u + du * 1.5f, 0.0f, cBot); vert(tip, tipN, u + du * 2, 0.5f, cBot); vert(mid[NS - 1], midN[NS - 1], u + du, 0.0f, cBot);
    }
}
static void hedge_bank(const vec3 *P, int n, uint32_t seed) {
    /* low, rounded grass bank: tucked into the hedge and buried at its outer edge */
    if(n<2)return;
    int sl=BR.layer,sm=BR.mat;vec3 sc=BR.col;
    BR.layer=L_WHEAT;BR.mat=M_OPAQUE;
    enum { NB=4 };
    for(int side=-1;side<=1;side+=2) {
        vec3 prev[NB],prevC[NB],prevN[NB];int have=0;float prevU=0;
        for(int i=0;i<n;i++) {
            vec3 a=P[i>0?i-1:0],b=P[i<n-1?i+1:n-1];
            float tx=b.x-a.x,tz=b.z-a.z,tl=sqrtf(tx*tx+tz*tz)+1e-6f;tx/=tl;tz/=tl;
            vec3 sd=v3(-tz*side,0,tx*side);
            double gx=P[i].x+CX0,gz=P[i].z+CZ0;
            float lump=(float)vnd(gx/4.5,gz/4.5,331+seed%17);
            float h=.17f+.10f*lump;
            float w=1.05f+.40f*lump;
            float ends=1;
            if(i==0||i==n-1)ends=.35f;
            h*=ends;
            float u=(float)(gx*.707+gz*.707)/2.0f;
            (void)u;
            u=i?prevU+v3_len(v3_sub(P[i],P[i-1]))/2.0f:(float)(fmod(fabs(gx+gz),200.0)/2.0);
            vec3 q[NB],c[NB],nn[NB];
            for(int k=0;k<NB;k++) {
                float t=(float)k/(NB-1);
                float y=h*(1-smoothstepf(0,1,t))-.10f*smoothstepf(.65f,1,t);
                float slope=-h*6*t*(1-t)/w;
                q[k]=v3_add(P[i],v3_add(v3_scale(sd,.30f+w*t),v3(0,y,0)));
                nn[k]=v3_norm(v3(-sd.x*slope,1,-sd.z*slope));
                float broad=(float)vnd(gx/7.0,gz/7.0,340);
                float shade=lerpf(.65f,.95f,smoothstepf(0,.65f,t));
                c[k]=v3_scale(v3_lerp(v3(.29f,.52f,.20f),v3(.37f,.55f,.23f),broad),shade);
            }
            if(have)for(int k=0;k<NB-1;k++) {
                float v0=(float)k/(NB-1)*.7f,v1=(float)(k+1)/(NB-1)*.7f;
                vec3 pts[4]={prev[k],prev[k+1],q[k+1],q[k]};
                vec3 ns[4]={prevN[k],prevN[k+1],nn[k+1],nn[k]};
                vec3 cs[4]={prevC[k],prevC[k+1],c[k+1],c[k]};
                float uv[4][2]={{prevU,v0},{prevU,v1},{u,v1},{u,v0}};
                int porder[6]={0,1,2,0,2,3},norder[6]={0,2,1,0,3,2};
                int *order=side>0?porder:norder;
                for(int j=0;j<6;j++){int z=order[j];vert(pts[z],ns[z],uv[z][0],uv[z][1],cs[z]);}
            }
            memcpy(prev,q,sizeof q);memcpy(prevC,c,sizeof c);memcpy(prevN,nn,sizeof nn);
            prevU=u;have=1;
        }
    }
    BR.layer=sl;BR.mat=sm;BR.col=sc;
}

static void hedge_run(chunk *c, const vec3 *P, int n, float H, float W, uint32_t seed, int lod, int cards) {
    (void)c; (void)cards;
    if (n < 2) return;
    int NS = lod ? 5 : 11;
    float len = 0;
    vec3 prevR[11], prevN[11]; float prevV[11]; float prevU = 0;
    for (int i = 0; i < n; i++) {
        vec3 a = P[i > 0 ? i - 1 : 0], b = P[i < n - 1 ? i + 1 : n - 1];
        float tx = b.x - a.x, tz = b.z - a.z, tl = sqrtf(tx * tx + tz * tz) + 1e-6f; tx /= tl; tz /= tl;
        vec3 side = v3(-tz, 0, tx);
        if (i) len += sqrtf((P[i].x - P[i - 1].x) * (P[i].x - P[i - 1].x) + (P[i].z - P[i - 1].z) * (P[i].z - P[i - 1].z));
        vec3 R[11], N[11]; float Varc[11];
        double gx = P[i].x + CX0, gz = P[i].z + CZ0;
        /* organic English hedgerow: varied run personality + lumpy hawthorn/hazel shoulders */
        float runH = 0.84f + 0.34f * ((ihash(seed, 19, 307) & 255) / 255.f);
        float lump = (float)vnd(gx / 2.9, gz / 2.9, seed % 89 + 300);
        float bush = (float)vnd(gx / 8.5, gz / 8.5, 301);
        float crown = ((float)vnd(gx / 1.7, gz / 1.7, 309) - 0.5f) * 0.55f + fmaxf(0.0f, (float)vnd(gx / 3.4, gz / 3.4, 311) - 0.55f) * 0.7f;
        float hh = H * runH * (0.78f + 0.28f * bush + crown);
        if (hh > 1.85f) hh = 1.85f + .30f * (1.0f - expf(-(hh - 1.85f) / .30f));
        float ww = W * (0.84f + 0.34f * lump + crown * 0.35f);
        float end_scale = (i == 0 || i == n - 1) ? 0.88f : 1.0f;
        hh *= end_scale; ww *= end_scale;
        for (int k = 0; k < NS; k++) {
            float th = PI * ((float)k / (NS - 1) - 0.5f), sn = sinf(th), cs = cosf(th);
            float lx = (sn < 0 ? -1 : 1) * powf(fabsf(sn), 0.62f) * ww;
            float ly = powf(fabsf(cs), 0.72f) * hh;
            float nz1 = (float)vnd(gx / 1.6 + k * 0.65, gz / 1.6 + ly * 0.9, 302) - 0.5f;
            float nz2 = (float)vnd(gx / 0.75 + k * 1.1, gz / 0.75 + ly * 1.5, 305) - 0.5f;
            float disp = (nz1 * 0.46f + nz2 * 0.24f) * (k > 0 && k < NS - 1);
            vec3 nn = v3_norm(v3_add(v3_scale(side, sn * 1.12f), v3(0, cs + nz2 * 0.32f, 0)));
            R[k] = v3_add(P[i], v3_add(v3_scale(side, lx), v3(0, ly - (k == 0 || k == NS - 1 ? 0.38f : 0), 0)));
            R[k] = v3_add(R[k], v3_scale(nn, disp));
            N[k] = nn;
            Varc[k] = k == 0 ? 0.0f : Varc[k - 1] + v3_len(v3_sub(R[k], R[k - 1])) / 1.75f;
        }
        float u = len / 1.75f;
        float sp = (float)vnd(gx / 6.2, gz / 6.2, 313);   /* species patch: holly -> hawthorn -> field maple */
        vec3 baseCol=v3_lerp(v3(.62f,.76f,.55f),v3(.80f,.91f,.67f),smoothstepf(.23f,.43f,sp));
        baseCol=v3_lerp(baseCol,v3(.96f,.96f,.65f),smoothstepf(.65f,.85f,sp));
        if (i == 0) hedge_cap(R, N, Varc, NS, P[0], v3(-tx, 0, -tz), hh, ww, u, baseCol, 0);
        if (i) for (int k = 0; k < NS - 1; k++) {
            float nk = (float)vnd(gx / 3.8, gz / 3.8 + k * 0.7, 303);
            float hfrac = sinf(PI * ((k + 0.5f) / (NS - 1)));
            float ao = 0.64f + 0.44f * hfrac;
            vec3 spCol = v3_lerp(baseCol, hedge_col(seed + (int)(len / 7), nk), 0.5f);
            if (hfrac > 0.72f) spCol = v3_lerp(spCol, v3(1.05f, 1.08f, 0.70f), (hfrac - 0.72f) * 0.9f);   /* sunlit new growth */
            BR.col = v3_scale(spCol, ao);
            vert(prevR[k], prevN[k], prevU, prevV[k], BR.col); vert(prevR[k + 1], prevN[k + 1], prevU, prevV[k + 1], BR.col); vert(R[k + 1], N[k + 1], u, Varc[k + 1], BR.col);
            vert(prevR[k], prevN[k], prevU, prevV[k], BR.col); vert(R[k + 1], N[k + 1], u, Varc[k + 1], BR.col); vert(R[k], N[k], u, Varc[k], BR.col);
        }
        if (i == n - 1) hedge_cap(R, N, Varc, NS, P[n - 1], v3(tx, 0, tz), hh, ww, u, baseCol, 1);
        memcpy(prevR, R, sizeof R); memcpy(prevN, N, sizeof N); memcpy(prevV, Varc, sizeof Varc); prevU = u;
    }
}
static void wall_run(const vec3 *P, int n, float H, int lod, uint32_t seed, float wb, float wt) {
    if (n < 2) return;
    BR.layer = L_DRYSTONE; BR.mat = M_OPAQUE; BR.uvs = 2.0f;
    float len = 0; vec3 pa[4], pn[4]; float pu = 0;
    for (int i = 0; i < n; i++) {
        vec3 a = P[i > 0 ? i - 1 : 0], b = P[i < n - 1 ? i + 1 : n - 1];
        float tx = b.x - a.x, tz = b.z - a.z, tl = sqrtf(tx * tx + tz * tz) + 1e-6f; tx /= tl; tz /= tl;
        vec3 sd = v3(-tz, 0, tx);
        if (i) len += sqrtf((P[i].x - P[i - 1].x) * (P[i].x - P[i - 1].x) + (P[i].z - P[i - 1].z) * (P[i].z - P[i - 1].z));
        float hh = H * (0.94f + 0.10f * (float)vnd((P[i].x + CX0) / 2.3, (P[i].z + CZ0) / 2.3, seed % 77 + 310));
        vec3 Q[4] = { v3_add(P[i], v3_add(v3_scale(sd, -wb), v3(0, -0.45f, 0))), v3_add(P[i], v3_add(v3_scale(sd, -wt), v3(0, hh, 0))),
                      v3_add(P[i], v3_add(v3_scale(sd, wt), v3(0, hh, 0))), v3_add(P[i], v3_add(v3_scale(sd, wb), v3(0, -0.45f, 0))) };
        vec3 Nn[4] = { v3_norm(v3_add(v3_scale(sd, -1), v3(0, 0.15f, 0))), v3(0, 1, 0), v3(0, 1, 0), v3_norm(v3_add(sd, v3(0, 0.15f, 0))) };
        float u = len / 2.0f;
        /* solid outward-facing end cap at start (-T) */
        if (i == 0) {
            vec3 en = v3(-tx, 0, -tz); BR.col = v3(0.76f, 0.73f, 0.68f);
            vert(Q[0], en, 0, hh / 2, BR.col); vert(Q[3], en, 0.5f, hh / 2, BR.col); vert(Q[2], en, 0.4f, 0, BR.col);
            vert(Q[0], en, 0, hh / 2, BR.col); vert(Q[2], en, 0.4f, 0, BR.col); vert(Q[1], en, 0.1f, 0, BR.col);
            br_place(P[0].x, P[0].y, P[0].z, atan2f(tx, tz), 1);
            BR.col = v3(0.74f, 0.71f, 0.65f);
            box(v3(-wb * 1.04f, -0.45f, -0.18f), v3(wb * 1.04f, hh + 0.14f, 0.18f));
            br_reset();
        }
        if (i) {
            BR.col = v3(0.80f, 0.77f, 0.72f);
            vert(pa[0], pn[0], pu, hh / 2, BR.col); vert(pa[1], pn[0], pu, 0, BR.col); vert(Q[1], Nn[0], u, 0, BR.col);
            vert(pa[0], pn[0], pu, hh / 2, BR.col); vert(Q[1], Nn[0], u, 0, BR.col); vert(Q[0], Nn[0], u, hh / 2, BR.col);
            vert(pa[3], pn[3], pu, hh / 2, BR.col); vert(Q[2], Nn[3], u, 0, BR.col); vert(pa[2], pn[3], pu, 0, BR.col);
            vert(pa[3], pn[3], pu, hh / 2, BR.col); vert(Q[3], Nn[3], u, hh / 2, BR.col); vert(Q[2], Nn[3], u, 0, BR.col);
            BR.col = v3(0.72f, 0.70f, 0.65f);
            vert(pa[1], v3(0, 1, 0), pu, 0.1f, BR.col); vert(pa[2], v3(0, 1, 0), pu, 0.4f, BR.col); vert(Q[2], v3(0, 1, 0), u, 0.4f, BR.col);
            vert(pa[1], v3(0, 1, 0), pu, 0.1f, BR.col); vert(Q[2], v3(0, 1, 0), u, 0.4f, BR.col); vert(Q[1], v3(0, 1, 0), u, 0.1f, BR.col);
            if (!lod) {
                float seg = sqrtf((Q[1].x - pa[1].x) * (Q[1].x - pa[1].x) + (Q[1].z - pa[1].z) * (Q[1].z - pa[1].z));
                int ns = (int)(seg / 0.20f);
                if (ns < 1 && seg > 0.12f) ns = 1;
                for (int k = 0; k < ns; k++) {
                    float t = (k + 0.5f) / ns; uint32_t hk = ihash(i, k, seed);
                    vec3 c0 = v3_lerp(v3_scale(v3_add(pa[1], pa[2]), 0.5f), v3_scale(v3_add(Q[1], Q[2]), 0.5f), t);
                    float sh = 0.12f + (hk & 255) / 255.f * 0.065f, sw = seg / (ns * 2.0f) * 0.96f;
                    float lean = (((hk >> 16) & 255) / 255.f - 0.5f) * 0.18f;
                    float shade = 0.68f + (((hk >> 8) & 255) / 255.f) * 0.14f;
                    br_place(c0.x, c0.y - 0.02f, c0.z, atan2f(tx, tz) + lean, 1);
                    BR.col = v3(shade * 1.03f, shade * 1.0f, shade * 0.93f);
                    box(v3(-wt * 0.98f, 0, -sw), v3(wt * 0.98f, sh, sw));
                    br_reset();
                }
            }
        }
        /* solid outward-facing end cap at end (+T) */
        if (i == n - 1) {
            vec3 en = v3(tx, 0, tz); BR.col = v3(0.76f, 0.73f, 0.68f);
            vert(Q[3], en, 0, hh / 2, BR.col); vert(Q[0], en, 0.5f, hh / 2, BR.col); vert(Q[1], en, 0.4f, 0, BR.col);
            vert(Q[3], en, 0, hh / 2, BR.col); vert(Q[1], en, 0.4f, 0, BR.col); vert(Q[2], en, 0.1f, 0, BR.col);
            br_place(P[n - 1].x, P[n - 1].y, P[n - 1].z, atan2f(tx, tz), 1);
            BR.col = v3(0.74f, 0.71f, 0.65f);
            box(v3(-wb * 1.04f, -0.45f, -0.18f), v3(wb * 1.04f, hh + 0.14f, 0.18f));
            br_reset();
        }
        memcpy(pa, Q, sizeof Q); memcpy(pn, Nn, sizeof Nn); pu = u;
    }
}
static void fence_run(const vec3 *P, int n, int lod) {
    BR.layer = L_PLANK; BR.mat = M_OPAQUE; BR.uvs = 1.5f;
    float acc = 0;
    for (int i = 1; i < n; i++) {
        vec3 a = P[i - 1], b = P[i]; float dx = b.x - a.x, dz = b.z - a.z, L = sqrtf(dx * dx + dz * dz);
        acc += L;
        if (acc < 2.6f && i < n - 1) continue;
        acc = 0;
        float yaw = atan2f(dx, dz);
        BR.col = v3(0.52f, 0.46f, 0.38f);
        br_place(b.x, b.y, b.z, yaw, 1); box(v3(-0.06f, -0.3f, -0.06f), v3(0.06f, 1.15f, 0.06f));
        br_reset();
    }
    /* rails follow the ground */
    for (int i = 1; i < n; i++) {
        vec3 a = P[i - 1], b = P[i];
        float dx = b.x - a.x, dz = b.z - a.z, L = sqrtf(dx * dx + dz * dz) + 1e-6f;
        vec3 sd = v3(-dz / L * 0.025f, 0, dx / L * 0.025f);
        BR.col = v3(0.6f, 0.54f, 0.45f);
        for (int r = 0; r < 2; r++) {
            float y0 = r ? 0.95f : 0.55f;
            vec3 a0 = v3_add(a, v3(0, y0, 0)), b0 = v3_add(b, v3(0, y0, 0));
            quad_uv(v3_add(a0, sd), v3_add(b0, sd), v3_add(b0, v3(sd.x, 0.12f, sd.z)), v3_add(a0, v3(sd.x, 0.12f, sd.z)), 0, 0, L, 0.1f);
            quad_uv(v3_sub(b0, sd), v3_sub(a0, sd), v3_add(v3_sub(a0, sd), v3(0, 0.12f, 0)), v3_add(v3_sub(b0, sd), v3(0, 0.12f, 0)), 0, 0, L, 0.1f);
            quad_uv(v3_add(a0, v3(sd.x, 0.12f, sd.z)), v3_add(b0, v3(sd.x, 0.12f, sd.z)), v3_add(v3_sub(b0, sd), v3(0, 0.12f, 0)), v3_add(v3_sub(a0, sd), v3(0, 0.12f, 0)), 0, 0, L, 0.1f);
        }
    }
}
static void gate_at(vec3 p, float yaw, int metal) {
    BR.layer = metal ? L_STONE : L_PLANK; BR.mat = M_OPAQUE; BR.uvs = 1.0f;
    br_place(p.x, p.y, p.z, yaw, 1);
    BR.col = v3(0.45f, 0.4f, 0.33f);
    box(v3(-1.95f, -0.4f, -0.1f), v3(-1.75f, 1.35f, 0.1f)); box(v3(1.75f, -0.4f, -0.1f), v3(1.95f, 1.35f, 0.1f));
    BR.col = metal ? v3(0.62f, 0.64f, 0.66f) : v3(0.72f, 0.66f, 0.56f);
    for (int r = 0; r < 5; r++) { float y = 0.25f + r * 0.24f; box(v3(-1.72f, y, -0.03f), v3(1.72f, y + 0.08f, 0.03f)); }
    box(v3(-1.72f, 0.2f, -0.04f), v3(-1.6f, 1.25f, 0.04f)); box(v3(1.1f, 0.2f, -0.04f), v3(1.2f, 1.25f, 0.04f));
    /* the diagonal brace */
    { vec3 a = v3(-1.6f, 0.25f, 0.035f), b = v3(1.1f, 1.2f, 0.035f); BR.col = v3_scale(BR.col, 0.95f); tube(a, b, 0.04f, 0.04f, 4, 1); }
    br_reset();
}
static void sign_post(vec3 p, float yaw, int diamond) {
    BR.layer = L_PLANK; BR.mat = M_OPAQUE; BR.uvs = 1;
    br_place(p.x, p.y, p.z, yaw, 1);
    BR.col = v3(0.55f, 0.56f, 0.58f); tube(v3(0, -0.3f, 0), v3(0, 2.1f, 0), 0.035f, 0.035f, 6, 1);
    if (diamond) {   /* white diamond "Passing Place" plate */
        BR.col = v3(0.95f, 0.95f, 0.93f); BR.mat = M_EMISSIVE; BR.emis = 0.0f; BR.mat = M_OPAQUE;
        vec3 c = v3(0, 2.05f, 0.04f);
        quad_uv(v3(c.x - 0.32f, c.y, c.z), v3(c.x, c.y - 0.32f, c.z), v3(c.x + 0.32f, c.y, c.z), v3(c.x, c.y + 0.32f, c.z), 0, 0, 1, 1);
        quad_uv(v3(c.x, c.y - 0.32f, c.z - 0.02f), v3(c.x - 0.32f, c.y, c.z - 0.02f), v3(c.x, c.y + 0.32f, c.z - 0.02f), v3(c.x + 0.32f, c.y, c.z - 0.02f), 0, 0, 1, 1);
    }
    br_reset();
}
/* a white fingerpost at a junction, arms pointing down each road */
static void finger_post(vec3 p, const float *ang, int na) {
    BR.layer = L_PLANK; BR.mat = M_OPAQUE; BR.uvs = 1;
    br_place(p.x, p.y, p.z, 0, 1);
    BR.col = v3(0.93f, 0.93f, 0.9f);
    box(v3(-0.06f, -0.3f, -0.06f), v3(0.06f, 2.6f, 0.06f));
    BR.col = v3(0.1f, 0.1f, 0.1f); tube(v3(0, 2.6f, 0), v3(0, 2.72f, 0), 0.07f, 0.02f, 8, 1);
    br_reset();
    for (int k = 0; k < na && k < 4; k++) {
        br_place(p.x, p.y + 2.25f - k * 0.2f, p.z, ang[k] - PI * 0.5f, 1);
        BR.col = v3(0.95f, 0.95f, 0.92f);
        box(v3(0.07f, -0.08f, -0.025f), v3(0.95f, 0.08f, 0.025f));
        BR.col = v3(0.12f, 0.12f, 0.12f);   /* lettering suggestion: a dark band */
        box(v3(0.18f, -0.03f, -0.028f), v3(0.8f, 0.03f, 0.028f));
        br_reset();
    }
}

/* cottage, facing local +z, centred on its footprint */
static void cottage(const house *h, int lod) {
    uint32_t q = h->h;
    float W = h->w * 0.5f, D = h->d * 0.5f, E = (q >> 20) % 3 == 0 ? 3.0f : 5.2f, pitch = 0.75f + ((q >> 22) & 3) * 0.08f;
    int wall = (q >> 24) % 4, roof = (q >> 26) % 4;
    vec3 wc; int wl;
    switch (wall) { case 0: wl = L_BRICK; wc = v3(0.95f, 0.92f, 0.90f); break; case 1: wl = L_STONE; wc = v3(0.98f, 0.91f, 0.78f); break; case 2: wl = L_RENDER; wc = v3(0.92f, 0.90f, 0.85f); break; default: wl = L_RENDER; wc = v3(0.95f, 0.88f, 0.76f); }
    int rl = roof == 0 ? L_SLATE : roof == 1 ? L_ROOF : roof == 2 ? L_THATCH : L_SLATE;
    if (roof == 2) { E = 3.4f; pitch = 1.0f; }
    br_place((float)(h->x - CX0), h->y, (float)(h->z - CZ0), h->yaw, 1);
    BR.uvs = 2.5f; BR.layer = wl; BR.mat = M_OPAQUE; BR.col = wc;
    /* walls with a darker stone foundation plinth sunk into the ground */
    box_skip(v3(-W, -1.6f, -D), v3(W, E, D), 8);
    BR.layer = L_DRYSTONE; BR.col = v3(0.56f, 0.54f, 0.50f);
    box_skip(v3(-W - 0.05f, -1.6f, -D - 0.05f), v3(W + 0.05f, 0.34f, D + 0.05f), 8);
    BR.layer = wl; BR.col = wc;
    float rh = D * pitch + 0.2f, ov = 0.35f;
    /* gable triangles */
    for (int s = -1; s <= 1; s += 2) {
        vec3 a = v3(s * W, E, -D), b = v3(s * W, E, D), c = v3(s * W, E + rh, 0);
        if (s > 0) { vec3 n = v3(1, 0, 0); tri_n(a, c, b, n, n, n, -D / 2.5f, -E / 2.5f, 0, -(E + rh) / 2.5f, D / 2.5f, -E / 2.5f); }
        else { vec3 n = v3(-1, 0, 0); tri_n(a, b, c, n, n, n, -D / 2.5f, -E / 2.5f, D / 2.5f, -E / 2.5f, 0, -(E + rh) / 2.5f); }
    }
    /* roof */
    BR.layer = rl; BR.col = roof == 2 ? v3(1, 1, 1) : v3(1, 1, 1); BR.uvs = 2.0f;
    float th = roof == 2 ? 0.35f : 0.08f;
    for (int s = -1; s <= 1; s += 2) {
        vec3 e0 = v3(-W - ov, E - ov * pitch, s * (D + ov)), e1 = v3(W + ov, E - ov * pitch, s * (D + ov)), r1 = v3(W + ov, E + rh, 0), r0 = v3(-W - ov, E + rh, 0);
        vec3 n = v3_norm(v3(0, 1, s * pitch));
        float sl = sqrtf((D + ov) * (D + ov) + (rh + ov * pitch) * (rh + ov * pitch));
        if (s > 0) quad_uv(e0, e1, r1, r0, 0, 0, (2 * W + 2 * ov) / 2, sl / 2);
        else quad_uv(e1, e0, r0, r1, 0, 0, (2 * W + 2 * ov) / 2, sl / 2);
        /* eaves thickness */
        vec3 d = v3(0, -th, 0);
        if (s > 0) quad_uv(v3_add(e0, d), v3_add(e1, d), e1, e0, 0, 0, 4, 0.1f); else quad_uv(v3_add(e1, d), v3_add(e0, d), e0, e1, 0, 0, 4, 0.1f);
        /* underside */
        if (s > 0) quad_uv(v3_add(e1, d), v3_add(e0, d), v3_add(r0, d), v3_add(r1, d), 0, 0, 1, 1); else quad_uv(v3_add(e0, d), v3_add(e1, d), v3_add(r1, d), v3_add(r0, d), 0, 0, 1, 1);
    }
    /* verge boards over the gables */
    BR.layer = L_PLANK; BR.col = v3(0.9f, 0.9f, 0.88f);
    /* chimneys */
    BR.layer = wall == 0 ? L_BRICK : L_STONE; BR.col = wall == 0 ? v3(1, 1, 1) : v3(1, 0.95f, 0.85f); BR.uvs = 2.5f;
    int nch = 1 + ((q >> 28) & 1);
    for (int k = 0; k < nch; k++) {
        float cx = k ? -W + 0.4f : W - 0.4f;
        box(v3(cx - 0.4f, E + rh - 0.8f, -0.35f), v3(cx + 0.4f, E + rh + 1.0f, 0.35f));
        BR.layer = L_ROOF; BR.col = v3(0.8f, 0.5f, 0.4f);
        tube(v3(cx - 0.15f, E + rh + 1.0f, 0), v3(cx - 0.15f, E + rh + 1.35f, 0), 0.1f, 0.09f, 6, 1);
        BR.layer = wall == 0 ? L_BRICK : L_STONE; BR.col = wall == 0 ? v3(1, 1, 1) : v3(1, 0.95f, 0.85f);
    }
    /* windows and door on the front (+z) and back */
    int nw = W > 4.4f ? 3 : 2;
    for (int fb = -1; fb <= 1; fb += 2) {
        for (int fl = 0; fl < (E > 4 ? 2 : 1); fl++) for (int k = 0; k < nw; k++) {
            float x = -W + (2 * W) * (k + 0.5f) / nw, y = fl ? E - 1.55f : 0.9f;
            int door = fb > 0 && fl == 0 && k == nw / 2;
            float ww = door ? 0.5f : 0.55f, hh = door ? 1.0f : 0.62f; if (door) y = 1.0f;
            float z = fb * (D + 0.02f);
            BR.layer = L_PLANK; BR.mat = M_OPAQUE; BR.col = door ? (((q >> 5) & 3) == 0 ? v3(0.2f, 0.3f, 0.22f) : ((q >> 5) & 3) == 1 ? v3(0.5f, 0.12f, 0.1f) : v3(0.15f, 0.2f, 0.32f)) : v3(0.95f, 0.95f, 0.93f);
            vec3 n = v3(0, 0, (float)fb);
            float fz = z + fb * 0.01f;
            if (fb > 0) quad_uv(v3(x - ww - 0.08f, y - hh - 0.08f, fz), v3(x + ww + 0.08f, y - hh - 0.08f, fz), v3(x + ww + 0.08f, y + hh + 0.08f, fz), v3(x - ww - 0.08f, y + hh + 0.08f, fz), 0, 0, 1, 1);
            else quad_uv(v3(x + ww + 0.08f, y - hh - 0.08f, fz), v3(x - ww - 0.08f, y - hh - 0.08f, fz), v3(x - ww - 0.08f, y + hh + 0.08f, fz), v3(x + ww + 0.08f, y + hh + 0.08f, fz), 0, 0, 1, 1);
            if (!door) {
                BR.mat = M_WINDOW; BR.layer = 0; BR.col = v3(0.05f, 0.06f, 0.07f);
                BR.emis = (ihash(q, fl * 8 + k + fb * 20, 150) & 3) == 0 ? 1.0f : 0.0f;
                float gz = z + fb * 0.025f;
                if (fb > 0) quad_uv(v3(x - ww, y - hh, gz), v3(x + ww, y - hh, gz), v3(x + ww, y + hh, gz), v3(x - ww, y + hh, gz), 0, 0, 1, 1);
                else quad_uv(v3(x + ww, y - hh, gz), v3(x - ww, y - hh, gz), v3(x - ww, y + hh, gz), v3(x + ww, y + hh, gz), 0, 0, 1, 1);
                BR.emis = 0; BR.mat = M_OPAQUE;
                /* glazing bars + 3D protruding stone sill & lintel */
                BR.layer = L_PLANK; BR.col = v3(0.92f, 0.92f, 0.89f); float bz = z + fb * 0.035f;
                if (fb > 0) { quad_uv(v3(x - 0.03f, y - hh, bz), v3(x + 0.03f, y - hh, bz), v3(x + 0.03f, y + hh, bz), v3(x - 0.03f, y + hh, bz), 0, 0, 1, 1);
                              quad_uv(v3(x - ww, y - 0.03f, bz), v3(x + ww, y - 0.03f, bz), v3(x + ww, y + 0.03f, bz), v3(x - ww, y + 0.03f, bz), 0, 0, 1, 1); }
                BR.layer = L_STONE; BR.col = v3(0.76f, 0.74f, 0.69f);
                float sz0 = fb > 0 ? D - 0.02f : -D - 0.11f, sz1 = fb > 0 ? D + 0.11f : -D + 0.02f;
                box(v3(x - ww - 0.12f, y - hh - 0.14f, sz0), v3(x + ww + 0.12f, y - hh - 0.04f, sz1));   /* stone sill */
                box(v3(x - ww - 0.12f, y + hh + 0.04f, sz0), v3(x + ww + 0.12f, y + hh + 0.15f, sz1));   /* stone lintel */
            } else {
                /* simple stone porch hood over the front door */
                BR.layer = L_SLATE; BR.col = v3(0.45f, 0.47f, 0.50f);
                box(v3(x - ww - 0.24f, y + hh + 0.06f, D), v3(x + ww + 0.24f, y + hh + 0.18f, D + 0.58f));
            }
            (void)n;
        }
    }
    /* ridge tiles, gutters and gable bargeboards define the roofline */
    BR.mat=M_OPAQUE;BR.layer=rl;BR.col=roof==2?v3(.72f,.68f,.58f):v3(.65f,.64f,.61f);
    tube(v3(-W-ov,E+rh+.025f,0),v3(W+ov,E+rh+.025f,0),roof==2?.22f:.12f,roof==2?.22f:.12f,6,.4f);
    if(!lod) {
        for(int side=-1;side<=1;side+=2) {
            BR.layer=0;BR.col=v3(.12f,.13f,.12f);
            tube(v3(-W-ov,E-ov*pitch-.12f,side*(D+ov)),v3(W+ov,E-ov*pitch-.12f,side*(D+ov)),.065f,.065f,6,1);
            BR.layer=L_PLANK;BR.col=v3(.78f,.75f,.66f);
            vec3 x0=v3(side*(W+ov+.01f),E-ov*pitch,0);
            for(int face=-1;face<=1;face+=2) {
                vec3 p0=v3(x0.x,E+rh+.02f,0),p1=v3(x0.x,E-ov*pitch+.02f,face*(D+ov));
                tube(p0,p1,.065f,.065f,4,1);
            }
        }
        BR.layer=0;BR.col=v3(.13f,.14f,.13f);
        float dx=W-.12f;
        tube(v3(dx,.0f,D+.10f),v3(dx,E-.25f,D+.10f),.045f,.045f,6,1);
        tube(v3(dx,E-.25f,D+.10f),v3(dx,E-.12f-ov*pitch,D+ov),.045f,.045f,6,1);

        /* cottage front garden: shrubs and flower beds flanking a short stone path */
        int doorK=nw/2;
        for(int k=0;k<nw;k++) {
            float x=-W+(2*W)*(k+.5f)/nw;
            if(k==doorK) {
                BR.layer=L_STONE;BR.col=v3(.65f,.62f,.55f);
                box(v3(x-.65f,-.20f,D+.02f),v3(x+.65f,.08f,D+.65f));
                for(int j=0;j<3;j++) {
                    float z=D+.85f+j*.48f;
                    box(v3(x-.43f,-.15f,z-.19f),v3(x+.43f,.015f,z+.19f));
                }
                continue;
            }
            for(int j=0;j<2;j++) {
                uint32_t hhsh=ihash(q,k*17+j,151);
                float xx=x+(j-.5f)*.60f,zz=D+.52f+((hhsh&255)/255.f)*.18f;
                BR.layer=L_HEDGE;BR.mat=M_FOLIAGE;BR.col=v3(1.0f,1.0f,.85f);
                blob(v3(xx,.25f,zz),.44f,.43f,.36f,4,7,.10f,hhsh%97);
                BR.mat=M_OPAQUE;
                BR.layer=0;
                BR.col=((q>>3)&1)?v3(.65f,.19f,.20f):v3(.72f,.64f,.39f);
                for(int f=0;f<2;f++) {
                    float ang=TAU*f/3.f+(hhsh%7);
                    BR.col=((q>>3)&1)?v3(.65f,.19f,.20f):v3(.72f,.64f,.39f);
                float fx=xx+cosf(ang)*.19f,fy=.58f+(f%2)*.04f,fz=zz+sinf(ang)*.15f;
                vec3 n=v3(0,.7f,.714f);
                vec3 p0=v3(fx-.08f,fy,fz+.08f),p1=v3(fx+.08f,fy,fz+.08f),p2=v3(fx+.08f,fy+.04f,fz-.08f),p3=v3(fx-.08f,fy+.04f,fz-.08f);
                tri_n(p0,p1,p2,n,n,n,0,0,1,0,1,1);tri_n(p0,p2,p3,n,n,n,0,0,1,1,0,1);
                }
            }
        }
    }
    if(!lod) {
        /* side and attic windows break up the plain gable walls */
        for(int side=-1;side<=1;side+=2) {
            int floors=E>4?2:1;
            for(int fl=0;fl<=floors;fl++) {
                int attic=fl==floors;
                float cy=attic?E+rh*.36f:(fl?E-1.55f:1.45f);
                float hw=attic?.25f:.38f,hh=attic?.28f:.48f;
                for(int layer=0;layer<4;layer++) {
                    float x=side*(W+.018f+layer*.009f);
                    float z0=-hw,z1=hw,y0=cy-hh,y1=cy+hh;
                    BR.layer=0;BR.mat=M_OPAQUE;BR.col=v3(.85f,.83f,.75f);
                    if(layer==1) {
                        z0+=.075f;z1-=.075f;y0+=.075f;y1-=.075f;
                        BR.col=v3(.045f,.055f,.06f);BR.mat=M_WINDOW;
                        BR.emis=((q>>(side+3))&3)==0?1.f:0.f;
                    } else if(layer==2) {z0=-.025f;z1=.025f;y0+=.07f;y1-=.07f;}
                    else if(layer==3) {y0=cy-.025f;y1=cy+.025f;x+=side*.004f;}
                    vec3 a=v3(x,y0,z0),b=v3(x,y0,z1),c=v3(x,y1,z1),d=v3(x,y1,z0);
                    vec3 n=v3((float)side,0,0);
                    if(side<0){tri_n(a,b,c,n,n,n,0,0,1,0,1,1);tri_n(a,c,d,n,n,n,0,0,1,1,0,1);}
                    else{tri_n(a,c,b,n,n,n,0,0,1,1,1,0);tri_n(a,d,c,n,n,n,0,0,0,1,1,1);}
                    BR.emis=0;
                }
                if(!attic) {
                    BR.layer=L_STONE;BR.mat=M_OPAQUE;BR.col=v3(.76f,.73f,.65f);
                    float xa=side>0?W: -W-.14f,xb=side>0?W+.14f:-W;
                    box(v3(xa,cy-hh-.09f,-hw-.10f),v3(xb,cy-hh,hw+.10f));
                }
            }
        }
    }
    br_reset();
}

/* stone humpback bridge carrying road e over a brook at arc length s */
static void double_quad_chunk(vec3 a,vec3 b,vec3 c,vec3 d,vec3 n) {
    vec3 m=v3_scale(n,-1);
    tri_n(a,b,c,n,n,n,0,0,1,0,1,.2f);tri_n(a,c,d,n,n,n,0,0,1,.2f,0,.2f);
    tri_n(a,c,b,m,m,m,0,0,1,.2f,1,0);tri_n(a,d,c,m,m,m,0,0,0,.2f,1,.2f);
}
static void humpback(const redge *e, const bridge *b) {
    BR.layer = L_DRYSTONE; BR.mat = M_OPAQUE; BR.uvs = 1.6f; BR.col = v3(.86f,.80f,.68f);
    float half = 9.2f, wall = e->hw + 0.36f;
    enum { N = 28 };
    float bed = b->sh - 0.55f;
    vec3 pl[N + 1][2], pr[N + 1][2]; float hh[N + 1];
    for (int k = 0; k <= N; k++) {
        float s = b->s - half + 2 * half * k / N;
        float x, z, h, tx, tz; edge_at(e, s, &x, &z, &h, &tx, &tz);
        hh[k] = h;
        for (int side = 0; side < 2; side++) {
            float sg = side ? 1 : -1;
            float flare = 1 + 0.22f * powf(fabsf((float)k / N * 2 - 1), 3);
            vec3 base = LP(e->ox + x - tz * sg * wall * flare, 0, e->oz + z + tx * sg * wall * flare);
            vec3 *P = side ? pr[k] : pl[k];
            P[0] = v3(base.x, h + 0.96f, base.z);      /* parapet top */
            P[1] = v3(base.x, bed, base.z);             /* foot of the spandrel */
        }
    }
    float ac = b->s, ar = 2.15f, spring = bed + 0.95f;
    for (int side = 0; side < 2; side++) {
        vec3 (*P)[2] = side ? pr : pl;
        float sg = side ? 1.f : -1.f;
        for (int k = 0; k < N; k++) {
            float s0 = b->s - half + 2 * half * k / N, s1 = b->s - half + 2 * half * (k + 1) / N;
            float bot0 = bed, bot1 = bed;
            float d0 = fabsf(s0 - ac), d1 = fabsf(s1 - ac);
            if (d0 < ar) bot0 = spring + sqrtf(fmaxf(0.0f, ar * ar - d0 * d0));
            if (d1 < ar) bot1 = spring + sqrtf(fmaxf(0.0f, ar * ar - d1 * d1));
            vec3 a = P[k][0], bq = P[k + 1][0], c = v3(P[k + 1][1].x, bot1, P[k + 1][1].z), d = v3(P[k][1].x, bot0, P[k][1].z);
            float u0 = s0 / 1.6f, u1 = s1 / 1.6f;
            float vtop0 = -a.y / 1.6f, vtop1 = -bq.y / 1.6f, vbot0 = -d.y / 1.6f, vbot1 = -c.y / 1.6f;
            vec3 nout = v3_norm(v3_cross(v3_sub(bq, a), v3_sub(d, a)));
            if (!side) nout = v3_scale(nout, -1);
            float weather = .91f + .12f * (float)vnd((e->ox+P[k][0].x)/3.0, (e->oz+P[k][0].z)/3.0, 615);
            BR.col = v3(.88f*weather,.81f*weather,.68f*weather);
            if (side) {
                vert(d, nout, u0, vbot0, BR.col); vert(c, nout, u1, vbot1, BR.col); vert(bq, nout, u1, vtop1, BR.col);
                vert(d, nout, u0, vbot0, BR.col); vert(bq, nout, u1, vtop1, BR.col); vert(a, nout, u0, vtop0, BR.col);
            } else {
                vert(c, nout, u1, vbot1, BR.col); vert(d, nout, u0, vbot0, BR.col); vert(a, nout, u0, vtop0, BR.col);
                vert(c, nout, u1, vbot1, BR.col); vert(a, nout, u0, vtop0, BR.col); vert(bq, nout, u1, vtop1, BR.col);
            }
            /* parapet inner face & wide stone coping top */
            float x0, z0, x1, z1, t0x, t0z, t1x, t1z;
            edge_at(e, s0, &x0, &z0, 0, &t0x, &t0z); edge_at(e, s1, &x1, &z1, 0, &t1x, &t1z);
            vec3 inA = LP(e->ox + x0 - t0z * sg * (wall - 0.44f), a.y, e->oz + z0 + t0x * sg * (wall - 0.44f));
            vec3 inB = LP(e->ox + x1 - t1z * sg * (wall - 0.44f), bq.y, e->oz + z1 + t1x * sg * (wall - 0.44f));
            vec3 inAd = v3(inA.x, hh[k] - 0.12f, inA.z), inBd = v3(inB.x, hh[k + 1] - 0.12f, inB.z);
            if (side) quad_uv(inBd, inAd, inA, inB, u1, -inB.y / 1.6f, u0, -inAd.y / 1.6f);
            else quad_uv(inAd, inBd, inB, inA, u0, -inA.y / 1.6f, u1, -inAd.y / 1.6f);
            float cap = .66f + .14f * (ihash(k, side, 616) & 255) / 255.f;
            BR.col = v3(cap, cap * .96f, cap * .86f);
            if (side) quad_uv(inA, a, bq, inB, u0, 0, u1, 0.35f); else quad_uv(inB, bq, a, inA, u1, 0, u0, 0.35f);
        }
        /* grounded stone end piers */
        for (int en = 0; en < 2; en++) {
            int k = en ? N : 0; vec3 t = P[k][0];
            br_place(t.x, t.y - 0.1f, t.z, 0, 1); BR.col = v3(0.78f, 0.75f, 0.68f);
            box(v3(-0.34f, -1.6f, -0.34f), v3(0.34f, 0.34f, 0.34f)); br_reset();
        }
    }
    /* arch barrel under the road */
    int NA = 14;
    for (int k = 0; k < NA; k++) {
        float a0 = PI * k / NA, a1 = PI * (k + 1) / NA;
        float s0 = ac - cosf(a0) * ar, s1 = ac - cosf(a1) * ar, y0 = spring + sinf(a0) * ar, y1 = spring + sinf(a1) * ar;
        float px0, pz0, px1, pz1, q0x, q0z, q1x, q1z;
        edge_at(e, s0, &px0, &pz0, 0, &q0x, &q0z); edge_at(e, s1, &px1, &pz1, 0, &q1x, &q1z);
        vec3 A0 = LP(e->ox + px0 + q0z * wall, y0, e->oz + pz0 - q0x * wall), A1 = LP(e->ox + px0 - q0z * wall, y0, e->oz + pz0 + q0x * wall);
        vec3 B0 = LP(e->ox + px1 + q1z * wall, y1, e->oz + pz1 - q1x * wall), B1 = LP(e->ox + px1 - q1z * wall, y1, e->oz + pz1 + q1x * wall);
        BR.col = v3(0.60f, 0.58f, 0.52f);
        quad_uv(A0, A1, B1, B0, 0, k * 0.35f, 2 * wall / 1.6f, (k + 1) * 0.35f);
        quad_uv(B0, B1, A1, A0, 0, k * 0.35f, 2 * wall / 1.6f, (k + 1) * 0.35f);
        if (k == 0 || k == NA - 1) {
            float yy = k == 0 ? y0 : y1; float qx = k == 0 ? q0x : q1x, qz = k == 0 ? q0z : q1z, ppx = k == 0 ? px0 : px1, ppz = k == 0 ? pz0 : pz1;
            vec3 T0 = LP(e->ox + ppx + qz * wall, yy, e->oz + ppz - qx * wall), T1 = LP(e->ox + ppx - qz * wall, yy, e->oz + ppz + qx * wall);
            vec3 D0 = v3(T0.x, bed, T0.z), D1 = v3(T1.x, bed, T1.z);
            quad_uv(D0, D1, T1, T0, 0, 0, 2, 1); quad_uv(T0, T1, D1, D0, 0, 0, 2, 1);
        }
    }
    /* continuous ring of wedge-shaped dressed stones around the arch */
    BR.layer=L_STONE;
    for(int side=0;side<2;side++) {
        float sg=side?1.f:-1.f;
        for(int k=0;k<15;k++) {
            float a0=PI*k/15.f+.008f,a1=PI*(k+1)/15.f-.008f;
            vec3 q[4];
            for(int j=0;j<4;j++) {
                float ang=(j==0||j==3)?a0:a1;
                float rad=(j<2)?ar:(ar+(k==7?.48f:.38f));
                float ss=ac-cosf(ang)*rad;
                float yy=spring+sinf(ang)*rad;
                float px,pz,qx,qz;edge_at(e,ss,&px,&pz,0,&qx,&qz);
                float fr=fabsf((ss-ac)/half);
                float flare=1+.22f*fr*fr*fr;
                float off=wall*flare+.055f;
                q[j]=LP(e->ox+px-qz*sg*off,yy,e->oz+pz+qx*sg*off);
            }
            float tone=.82f+.18f*(ihash(k,side,611)&255)/255.f;
            BR.col=v3(.91f*tone,.85f*tone,.72f*tone);
            float x,z,qx,qz;edge_at(e,ac,&x,&z,0,&qx,&qz);
            vec3 n=v3(-qz*sg,0,qx*sg);
            double_quad_chunk(q[0],q[1],q[2],q[3],n);
        }

        /* stone course marking the base of the parapet */
        vec3 (*P)[2]=side?pr:pl;
        BR.layer=L_STONE;
        for(int k=0;k<N;k++) {
            float x,z,qx,qz;
            float ss=b->s-half+2*half*(k+.5f)/N;
            edge_at(e,ss,&x,&z,0,&qx,&qz);
            vec3 n=v3(-qz*sg,0,qx*sg);
            vec3 a=v3_add(P[k][0],v3_scale(n,.06f));
            vec3 c=v3_add(P[k+1][0],v3_scale(n,.06f));
            a.y-=.88f;c.y-=.88f;
            vec3 d=v3_add(a,v3(0,-.14f,0)),f=v3_add(c,v3(0,-.14f,0));
            BR.col=v3(.83f,.77f,.64f);
            double_quad_chunk(d,f,c,a,n);
            double_quad_chunk(a,c,v3_sub(c,v3_scale(n,.06f)),v3_sub(a,v3_scale(n,.06f)),v3(0,1,0));
        }
    }
}

/* telegraph pole with cross-arm */
static void tpole(vec3 p, float yaw) {
    BR.layer = L_BARK; BR.mat = M_OPAQUE; BR.col = v3(0.62f, 0.5f, 0.4f);
    br_place(p.x, p.y, p.z, yaw, 1);
    tube(v3(0, -0.5f, 0), v3(0, 8.2f, 0), 0.14f, 0.11f, 7, 0.5f);
    BR.layer = L_PLANK; BR.col = v3(0.4f, 0.34f, 0.28f);
    box(v3(-0.7f, 7.7f, -0.05f), v3(0.7f, 7.85f, 0.05f));
    BR.layer = 0; BR.mat = M_GLOSS; BR.col = v3(0.75f, 0.75f, 0.7f);
    for (int k = -1; k <= 1; k += 2) tube(v3(k * 0.55f, 7.85f, 0), v3(k * 0.55f, 8.05f, 0), 0.04f, 0.03f, 5, 1);
    BR.mat = M_OPAQUE;
    br_reset();
}
static void wire(vec3 a, vec3 b, float sag) {
    BR.layer = 0; BR.mat = M_OPAQUE; BR.col = v3(0.06f, 0.06f, 0.06f);
    int N = 10; vec3 prev = a;
    for (int k = 1; k <= N; k++) {
        float t = (float)k / N; vec3 p = v3_lerp(a, b, t); p.y -= sag * 4 * t * (1 - t);
        vec3 d = v3_norm(v3_sub(p, prev)); vec3 sd = v3_scale(v3_norm(v3_cross(d, v3(0, 1, 0))), 0.018f), up = v3(0, 0.018f, 0);
        quad_uv(v3_sub(prev, sd), v3_add(prev, sd), v3_add(p, sd), v3_sub(p, sd), 0, 0, 1, 1);
        quad_uv(v3_sub(prev, up), v3_add(prev, up), v3_add(p, up), v3_sub(p, up), 0, 0, 1, 1);
        prev = p;
    }
}

/* ---------------------------------------------------------------- place names */
static const char *PN_PRE[] = { "", "", "", "", "Little ", "Great ", "Upper ", "Lower ", "Nether ", "Long ", "Kings ", "Bishops ", "Chipping ", "East ", "West ", "Church ", "Steeple " };
static const char *PN_ROOT[] = { "Haddon", "Wychcombe", "Ashby", "Thornbury", "Coldharbour", "Hinton", "Oakley", "Stoke", "Sutton", "Burford", "Elmstead",
    "Kingsley", "Marston", "Bourton", "Woolley", "Fenny", "Ludwell", "Amberley", "Swinbrook", "Cherrington", "Hartwell", "Brightwell", "Ashwell", "Lydiard",
    "Pensford", "Winterbourne", "Ditchling", "Rodmell", "Frampton", "Owlpen", "Upton", "Netherby", "Hambleden", "Turville", "Fingest", "Ewelme", "Shilton",
    "Coln", "Barnsley", "Bibury", "Ablington", "Quenington", "Kencot", "Broadwell", "Filkins", "Langford", "Hatherop", "Eastleach", "Southrop", "Aldsworth",
    "Sherston", "Luckington", "Didmarton", "Leighterton", "Ozleworth", "Hawkesbury", "Badminton", "Nettleton", "Grittleton", "Yatton", "Castle Combe", "Biddestone" };
static const char *PN_SUF[] = { "", "", "", "", "", " Magna", " Parva", " St Mary", "-under-Edge", " Green", "-on-the-Hill", " Abbots" };
static const char *PN_SPOT[] = { " Cross", " Corner", " Bottom", " Farm", " Barn", " Hill", " Cross", " End" };
static void node_name(int i, int j, char *out, int n) {
    rnode nd = node_at(i, j); uint32_t h = ihash(i, j, 170);
    const char *root = PN_ROOT[h % (sizeof PN_ROOT / sizeof *PN_ROOT)];
    if (nd.village) snprintf(out, n, "%s%s%s", PN_PRE[(h >> 8) % (sizeof PN_PRE / sizeof *PN_PRE)], root, PN_SUF[(h >> 14) % (sizeof PN_SUF / sizeof *PN_SUF)]);
    else snprintf(out, n, "%s%s", root, PN_SPOT[(h >> 20) % (sizeof PN_SPOT / sizeof *PN_SPOT)]);
}
static void miles(float m, char *out, int n) {
    float mi = m / 1609.f; int q = (int)(mi * 4 + 0.5f); if (q < 1) q = 1;
    int w = q / 4, f = q % 4; const char *fr[4] = { "", "\xbc", "\xbd", "\xbe" };
    if (w) snprintf(out, n, "%d%s", w, fr[f]); else snprintf(out, n, "%s", fr[f]);
}

/* ---------------------------------------------------------------- Voronoi field boundaries */
typedef struct { float x, z; int lab; } pv2;
static int clip_poly(pv2 *P, int n, float nx, float nz, float d, int lab, pv2 *out) {   /* keep nx*x + nz*z <= d */
    int m = 0;
    for (int i = 0; i < n; i++) {
        pv2 a = P[i], b = P[(i + 1) % n];
        float da = nx * a.x + nz * a.z - d, db = nx * b.x + nz * b.z - d;
        if (da <= 0) out[m++] = a;
        if ((da <= 0) != (db <= 0)) {
            float t = da / (da - db); pv2 q = { a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t, da <= 0 ? lab : a.lab };
            out[m++] = q;
        }
    }
    return m;
}
enum { FB_NONE, FB_HEDGE, FB_WALL, FB_FENCE };
static int fb_kind(const fseed *a, const fseed *b) {
    if (a->type == F_WOOD || b->type == F_WOOD) return FB_NONE;
    int lo = a->a < b->a || (a->a == b->a && a->b < b->b);
    const fseed *p = lo ? a : b, *q = lo ? b : a;
    float f = ihf(p->a * 1000 + q->a, p->b * 1000 + q->b, 180);
    return f < 0.62f ? FB_HEDGE : f < 0.78f ? FB_WALL : f < 0.9f ? FB_FENCE : FB_NONE;
}

/* ---------------------------------------------------------------- run collection */
typedef struct { vec3 *p; int n, cap; } prun;
static void prun_add(prun *r, vec3 p) { if (r->n == r->cap) { r->cap = r->cap ? r->cap * 2 : 64; r->p = realloc(r->p, sizeof(vec3) * r->cap); } r->p[r->n++] = p; }
static void emit_run(chunk *c, prun *r, int kind, float H, uint32_t seed, int lod) {
    if (r->n >= 2) {
        if (kind == B_HEDGE) { BR.layer = L_HEDGE; BR.mat = M_HEDGE; hedge_run(c, r->p, r->n, H, 0.95f, seed, lod, !lod); hedge_bank(r->p, r->n, seed); }
        else if (kind == B_WALL) wall_run(r->p, r->n, 1.25f, lod, seed, 0.38f, 0.24f);
        else if (kind == B_LOWWALL) wall_run(r->p, r->n, 0.85f, lod, seed, 0.3f, 0.22f);
        else if (kind == B_FENCE) fence_run(r->p, r->n, lod);
    }
    r->n = 0;
}
static int in_chunk(double x, double z) { return x >= CX0 && x < CX0 + CHUNK && z >= CZ0 && z < CZ0 + CHUNK; }

/* hedge, field-edge and verge obstructions shared by roadside and field boundaries */
static int blocked(const hood *H, const house *hs, int nh, double x, double z, int vill) {
    for (int l = 0; l < H->nlake; l++) if (lake_rn(H, l, x, z) < 1.3f) return 1;
    float shw; if (stream_near(H, x, z, 8, 0, &shw) < shw + 2.5f) return 1;
    if (house_block(hs, nh, x, z, 1.5f)) return 1;
    for (int k = 0; k < H->nnode; k++) { double dx = x - H->node[k].x, dz = z - H->node[k].z; float r = 4 + 0 * vill; (void)r; }
    return 0;
}


/* ---------------------------------------------------------------- parish churches and country pubs */
typedef struct { double x, z; float y, yaw; uint32_t h; int kind; } landmark;   /* kind 0 square-tower church, 1 spire church, 2 village pub, 3 roadside pub */

static int lm_clear(const hood *H, const house *hs, int nh, double x, double z, float rad, const redge *own) {
    rhit rr;
    if (road_near(H, x, z, 40, &rr) && rr.d < rr.hw + rad * 0.55f && rr.e != own) return 0;
    if (road_near(H, x, z, 40, &rr) && rr.d < rr.hw + 4.0f) return 0;
    for (int o = 0; o < nh; o++) { double dx = hs[o].x - x, dz = hs[o].z - z; float r = rad * 0.62f + fmaxf(hs[o].w, hs[o].d) * 0.45f; if (dx * dx + dz * dz < r * r) return 0; }
    for (int l = 0; l < H->nlake; l++) if (lake_rn(H, l, x, z) < 1.6f) return 0;
    if (stream_near(H, x, z, 16, 0, 0) < 14) return 0;
    return 1;
}
static redge *lm_edge(const hood *H, int ei, int ej, int ed) {
    for (int q = 0; q < H->nroad; q++) if (H->road[q]->i == ei && H->road[q]->j == ej && H->road[q]->dir == ed) return H->road[q];
    return 0;
}
static int lm_try(const hood *H, const house *hs, int nh, redge *e, int ae, float d, int side, float setback, float rad, landmark *o, uint32_t h, int kind) {
    float s = ae ? e->len - d : d;
    if (s < 12 || s > e->len - 12) return 0;
    float x, z, y, tx, tz; edge_at(e, s, &x, &z, &y, &tx, &tz);
    double hx = e->ox + x - tz * side * setback, hz = e->oz + z + tx * side * setback;
    if (!lm_clear(H, hs, nh, hx, hz, rad, e)) return 0;
    o->x = hx; o->z = hz; o->y = ground_h(H, hx, hz, 0); o->h = h; o->kind = kind;
    o->yaw = atan2f(tz * side, -tx * side);
    return 1;
}
static int village_landmarks(const hood *H, const house *hs, int nh, const rnode *n, int ni, int nj, landmark *out) {
    int cnt = 0;
    int ei[4], ej[4], ed[4], ae[4]; int ne = node_roads(ni, nj, ei, ej, ed, ae);
    if (ne < 1) return 0;
    uint32_t vh = ihash(ni, nj, 900);
    /* church: set back from a road leaving the village, with its churchyard */
    for (int t = 0; t < ne * 2 && cnt == 0; t++) {
        int k = (int)((vh >> 3) + t / 2) % ne, side = ((vh >> 7) & 1) ? (t & 1 ? -1 : 1) : (t & 1 ? 1 : -1);
        redge *e = lm_edge(H, ei[k], ej[k], ed[k]); if (!e) continue;
        float d = junction_r(ni, nj) + 26 + ((vh >> 9) & 15);
        landmark o;
        if (lm_try(H, hs, nh, e, ae[k], d, side, e->hw + 17.0f, 20.0f, &o, vh, (vh >> 15) % 3 == 0 ? 1 : 0)) out[cnt++] = o;
    }
    /* pub: close to the village centre, on the other side if possible */
    int before = cnt;
    for (int t = 0; t < ne * 2 && cnt == before; t++) {
        int k = (int)((vh >> 11) + t / 2) % ne, side = ((vh >> 7) & 1) ? (t & 1 ? 1 : -1) : (t & 1 ? -1 : 1);
        redge *e = lm_edge(H, ei[k], ej[k], ed[k]); if (!e) continue;
        float d = junction_r(ni, nj) + 12 + ((vh >> 17) & 7);
        landmark o;
        if (lm_try(H, hs, nh, e, ae[k], d, side, e->hw + 12.5f, 15.0f, &o, vh ^ 0x51f3u, 2)) {
            int clash = 0;
            for (int q = 0; q < cnt; q++) { double dx = out[q].x - o.x, dz = out[q].z - o.z; if (dx * dx + dz * dz < 34 * 34) clash = 1; }
            if (!clash) out[cnt++] = o;
        }
    }
    return cnt;
}
static int road_pub(const hood *H, const house *hs, int nh, const redge *ce, landmark *o) {
    uint32_t h = ihash(ce->i * 2 + ce->dir, ce->j, 910);
    if ((h & 7) != 0 || ce->len < 220 || ce->nbr) return 0;          /* about one road in eight */
    if (near_village(H, ce->ox + ce->px[ce->np / 2], ce->oz + ce->pz[ce->np / 2], 170)) return 0;
    int side = (h >> 4) & 1 ? 1 : -1;
    float d = ce->len * (0.35f + 0.3f * ((h >> 6) & 255) / 255.f);
    return lm_try(H, hs, nh, (redge *)ce, 0, d, side, ce->hw + 13.0f, 15.0f, o, h, 3);
}

static void lm_quad(vec3 a, vec3 b, vec3 c, vec3 d) { quad_uv(a, b, c, d, 0, 0, 1, 1); }
/* vertical wall quad facing outward: corners bottom-left, bottom-right, top-right, top-left as seen from outside */
static void wall_quad(float x0, float y0, float x1, float y1, float z, int face) {
    float u = (x1 - x0) / (BR.uvs > 0.1f ? BR.uvs : 2.0f);
    float v = (y1 - y0) / (BR.uvs > 0.1f ? BR.uvs : 2.0f);
    if (face > 0) quad_uv(v3(x0, y0, z), v3(x1, y0, z), v3(x1, y1, z), v3(x0, y1, z), 0, 0, u, v);
    else quad_uv(v3(x1, y0, z), v3(x0, y0, z), v3(x0, y1, z), v3(x1, y1, z), 0, 0, u, v);
}
static void lancet(float x, float yb, float z, int face, float w, float h, float emis) {
    float zf = z + face * 0.035f, top = yb + h, spring = top - w * 1.15f;
    BR.mat = M_OPAQUE; BR.layer = L_STONE; BR.col = v3(0.84f, 0.80f, 0.72f); BR.uvs = 1.6f;
    /* stone surround + sill */
    wall_quad(x - w - 0.14f, yb - 0.08f, x + w + 0.14f, spring + 0.06f, zf, face);
    vec3 n = v3(0, 0, (float)face);
    { vec3 a = v3(x - w - 0.14f, spring, zf), b = v3(x + w + 0.14f, spring, zf), c = v3(x, top + 0.14f, zf);
      if (face > 0) tri_n(a, b, c, n, n, n, 0, 0, 1, 0, .5f, 1); else tri_n(b, a, c, n, n, n, 0, 0, 1, 0, .5f, 1); }
    float sz0 = face > 0 ? z - 0.02f : z - 0.14f, sz1 = face > 0 ? z + 0.14f : z + 0.02f;
    box(v3(x - w - 0.18f, yb - 0.14f, sz0), v3(x + w + 0.18f, yb - 0.02f, sz1));
    /* gothic glass */
    float gz = zf + face * 0.015f;
    BR.mat = M_WINDOW; BR.layer = 0; BR.col = v3(0.05f, 0.06f, 0.09f); BR.emis = emis;
    wall_quad(x - w, yb, x + w, spring, gz, face);
    { vec3 a = v3(x - w, spring, gz), b = v3(x + w, spring, gz), c = v3(x, top, gz);
      if (face > 0) tri_n(a, b, c, n, n, n, 0, 0, 1, 0, .5f, 1); else tri_n(b, a, c, n, n, n, 0, 0, 1, 0, .5f, 1); }
    BR.emis = 0; BR.mat = M_OPAQUE;
    /* stone tracery: central mullion and transom */
    float tz = gz + face * 0.012f;
    BR.layer = L_STONE; BR.col = v3(0.76f, 0.72f, 0.64f);
    wall_quad(x - 0.035f, yb, x + 0.035f, top - 0.12f, tz, face);
    wall_quad(x - w, spring - 0.035f, x + w, spring + 0.035f, tz, face);
}
static void gable_roof(float x0, float x1, float ze, float ridge, float eaves, int layer, vec3 col) {
    BR.layer = layer; BR.col = col; BR.mat = M_OPAQUE;
    float sl = sqrtf(ze * ze + (ridge - eaves) * (ridge - eaves));
    float u = (x1 - x0) / 2.2f, v = sl / 2.2f;
    for (int s = -1; s <= 1; s += 2) {
        vec3 e0 = v3(x0, eaves, s * ze), e1 = v3(x1, eaves, s * ze), r1 = v3(x1, ridge, 0), r0 = v3(x0, ridge, 0);
        if (s > 0) quad_uv(e0, e1, r1, r0, 0, 0, u, v); else quad_uv(e1, e0, r0, r1, 0, 0, u, v);
        vec3 d = v3(0, -0.14f, 0);
        if (s > 0) quad_uv(v3_add(e0, d), v3_add(e1, d), e1, e0, 0, 0, u, 0.1f); else quad_uv(v3_add(e1, d), v3_add(e0, d), e0, e1, 0, 0, u, 0.1f);
        if (s > 0) quad_uv(v3_add(e1, d), v3_add(e0, d), v3_add(r0, d), v3_add(r1, d), 0, 0, u, v); else quad_uv(v3_add(e0, d), v3_add(e1, d), v3_add(r1, d), v3_add(r0, d), 0, 0, u, v);
    }
    /* ridge roll */
    tube(v3(x0, ridge + 0.04f, 0), v3(x1, ridge + 0.04f, 0), 0.13f, 0.13f, 6, 0.4f);
}
static void gable_end(float x, float zb, float eaves, float ridge, int face, int layer, vec3 col) {
    BR.layer = layer; BR.col = col; BR.mat = M_OPAQUE;
    float sc = BR.uvs > 0.1f ? BR.uvs : 2.2f;
    vec3 n = v3((float)face, 0, 0);
    vec3 a = v3(x, eaves, -zb), b = v3(x, eaves, zb), c = v3(x, ridge, 0);
    if (face > 0) tri_n(a, c, b, n, n, n, -zb / sc, -eaves / sc, 0, -ridge / sc, zb / sc, -eaves / sc);
    else tri_n(a, b, c, n, n, n, -zb / sc, -eaves / sc, zb / sc, -eaves / sc, 0, -ridge / sc);
}

/* 5x7 capitals for pub signs */
static const char *glyph5(char ch) {
    switch (ch) {
    case 'A': return "01110100011000111111100011000110001";
    case 'B': return "11110100011000111110100011000111110";
    case 'C': return "01110100011000010000100001000101110";
    case 'D': return "11100100101000110001100011001011100";
    case 'E': return "11111100001000011110100001000011111";
    case 'F': return "11111100001000011110100001000010000";
    case 'G': return "01110100011000010111100011000101110";
    case 'H': return "10001100011000111111100011000110001";
    case 'I': return "11111001000010000100001000010011111";
    case 'K': return "10001100101010011000101001001010001";
    case 'L': return "10000100001000010000100001000011111";
    case 'M': return "10001110111010110001100011000110001";
    case 'N': return "10001110011010110011100011000110001";
    case 'O': return "01110100011000110001100011000101110";
    case 'P': return "11110100011000111110100001000010000";
    case 'R': return "11110100011000111110101001001010001";
    case 'S': return "01111100001000001110000010000111110";
    case 'T': return "11111001000010000100001000010000100";
    case 'U': return "10001100011000110001100011000101110";
    case 'V': return "10001100011000110001010100101000100";
    case 'W': return "10001100011000110001101011101110001";
    case 'X': return "10001100010101000100010101000110001";
    case 'Y': return "10001100010101000100001000010000100";
    default: return 0;
    }
}
static void sign_text(const char *txt, float cx, float cy, float z, int face, float px, vec3 col) {
    int n = (int)strlen(txt); float w = n * 6 * px;
    BR.layer = 0; BR.mat = M_OPAQUE; BR.col = col;
    for (int i = 0; i < n; i++) {
        const char *g = glyph5(txt[i]);
        if (g) for (int r = 0; r < 7; r++) for (int c = 0; c < 5; c++) if (g[r * 5 + c] == '1') {
            float off = (i * 6 + c) * px - w * 0.5f;
            float gx = face > 0 ? cx + off : cx - off - px;
            float gy = cy + (3 - r) * px;
            wall_quad(gx, gy - px, gx + px, gy, z, face);
        }
    }
}

static void church(const landmark *L, int lod) {
    uint32_t q = L->h;
    br_place((float)(L->x - CX0), L->y, (float)(L->z - CZ0), L->yaw, 1);
    BR.uvs = 2.4f; BR.mat = M_OPAQUE; BR.emis = 0;
    /* stone palette: grey limestone, honey Cotswold limestone, or weathered flint rubble */
    int st = (q >> 7) % 3;
    int wl = st == 2 ? L_DRYSTONE : L_STONE;
    vec3 stone = st == 0 ? v3(0.84f, 0.83f, 0.78f) : st == 1 ? v3(0.96f, 0.88f, 0.72f) : v3(0.76f, 0.74f, 0.68f);
    vec3 tstone = v3_scale(stone, L->kind == 1 ? 0.68f : 0.86f);
    vec3 quoin = st == 1 ? v3(0.98f, 0.92f, 0.78f) : v3(0.90f, 0.88f, 0.82f);
    int rl = ((q >> 10) & 1) ? L_SLATE : L_ROOF;
    vec3 rcol = rl == L_SLATE ? v3(0.56f, 0.60f, 0.66f) : v3(0.70f, 0.66f, 0.58f);

    /* churchyard: weathered drystone wall with stone coping and lychgate gap facing the road (+z) */
    float X0 = -13.5f, X1 = 13.5f, Z0 = -12.0f, Z1 = 13.0f;
    BR.layer = L_DRYSTONE; BR.col = v3(0.74f, 0.72f, 0.65f); BR.uvs = 1.8f;
    box(v3(X0, -0.6f, Z0), v3(X1, 0.92f, Z0 + 0.42f));
    box(v3(X0, -0.6f, Z0), v3(X0 + 0.42f, 0.92f, Z1));
    box(v3(X1 - 0.42f, -0.6f, Z0), v3(X1, 0.92f, Z1));
    box(v3(X0, -0.6f, Z1 - 0.42f), v3(-1.7f, 0.92f, Z1));
    box(v3(1.7f, -0.6f, Z1 - 0.42f), v3(X1, 0.92f, Z1));
    BR.layer = L_STONE; BR.col = v3(0.82f, 0.80f, 0.73f);
    box(v3(X0 - 0.05f, 0.92f, Z0 - 0.05f), v3(X1 + 0.05f, 1.04f, Z0 + 0.47f));
    box(v3(X0 - 0.05f, 0.92f, Z1 - 0.47f), v3(-1.65f, 1.04f, Z1 + 0.05f));
    box(v3(1.65f, 0.92f, Z1 - 0.47f), v3(X1 + 0.05f, 1.04f, Z1 + 0.05f));
    /* lychgate: stone dwarf walls, dark oak posts, timber gate, pitched slate roof */
    BR.layer = L_STONE; BR.col = stone;
    box(v3(-1.75f, -0.4f, Z1 - 0.75f), v3(-1.25f, 1.05f, Z1 + 0.55f));
    box(v3(1.25f, -0.4f, Z1 - 0.75f), v3(1.75f, 1.05f, Z1 + 0.55f));
    BR.layer = L_PLANK; BR.col = v3(0.30f, 0.22f, 0.14f);
    box(v3(-1.62f, 1.05f, Z1 - 0.60f), v3(-1.38f, 2.45f, Z1 - 0.36f));
    box(v3(-1.62f, 1.05f, Z1 + 0.18f), v3(-1.38f, 2.45f, Z1 + 0.42f));
    box(v3(1.38f, 1.05f, Z1 - 0.60f), v3(1.62f, 2.45f, Z1 - 0.36f));
    box(v3(1.38f, 1.05f, Z1 + 0.18f), v3(1.62f, 2.45f, Z1 + 0.42f));
    box(v3(-1.20f, 0.15f, Z1 - 0.14f), v3(1.20f, 1.15f, Z1 - 0.04f));
    BR.layer = L_SLATE; BR.col = v3(0.50f, 0.54f, 0.60f);
    for (int s = -1; s <= 1; s += 2) {
        float ze = Z1 - 0.08f + s * 1.25f, zr = Z1 - 0.08f;
        vec3 e0 = v3(-2.1f, 2.40f, ze), e1 = v3(2.1f, 2.40f, ze), r1 = v3(2.1f, 3.55f, zr), r0 = v3(-2.1f, 3.55f, zr);
        if (s > 0) quad_uv(e0, e1, r1, r0, 0, 0, 2.0f, 1.0f); else quad_uv(e1, e0, r0, r1, 0, 0, 2.0f, 1.0f);
    }

    /* nave with darker plinth, buttresses and quoins */
    float nx0 = -8.2f, nx1 = 3.4f, nd = 3.8f, ne = 5.6f, nr = 8.6f;
    BR.uvs = 2.4f; BR.layer = wl; BR.col = stone;
    box_skip(v3(nx0, -1.2f, -nd), v3(nx1, ne, nd), 8);
    BR.layer = L_DRYSTONE; BR.col = v3(0.56f, 0.54f, 0.48f);
    box_skip(v3(nx0 - 0.08f, -1.2f, -nd - 0.08f), v3(nx1 + 0.08f, 0.55f, nd + 0.08f), 8);
    BR.layer = wl; BR.col = stone;
    gable_end(nx0, nd, ne, nr, -1, wl, stone);
    gable_end(nx1, nd, ne, nr, 1, wl, stone);
    gable_roof(nx0 - 0.35f, nx1 + 0.2f, nd + 0.42f, nr, ne - 0.25f, rl, rcol);
    /* stepped nave buttresses */
    BR.layer = L_STONE; BR.col = quoin; BR.uvs = 1.8f;
    for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 4; k++) {
        float bx = nx0 + 0.6f + k * 3.35f;
        float z0 = s > 0 ? nd - 0.05f : -nd - 0.62f, z1 = s > 0 ? nd + 0.62f : -nd + 0.05f;
        box(v3(bx - 0.28f, -0.8f, z0), v3(bx + 0.28f, 3.8f, z1));
    }

    /* chancel, lower and narrower, at the east end */
    BR.uvs = 2.4f; BR.layer = wl; BR.col = stone;
    box_skip(v3(nx1, -1.2f, -2.85f), v3(nx1 + 4.8f, 4.7f, 2.85f), 8);
    BR.layer = L_DRYSTONE; BR.col = v3(0.56f, 0.54f, 0.48f);
    box_skip(v3(nx1, -1.2f, -2.93f), v3(nx1 + 4.88f, 0.50f, 2.93f), 8);
    gable_end(nx1 + 4.8f, 2.85f, 4.7f, 7.1f, 1, wl, stone);
    gable_roof(nx1 - 0.1f, nx1 + 5.1f, 3.2f, 7.1f, 4.45f, rl, rcol);

    /* darker west tower with string courses, corner quoins, belfry louvres and clock face */
    float tx0 = nx0 - 4.6f, tx1 = nx0 + 0.15f, td = 2.65f, th = 14.0f;
    BR.uvs = 2.3f; BR.layer = wl; BR.col = tstone;
    box(v3(tx0, -1.2f, -td), v3(tx1, th, td));
    BR.layer = L_DRYSTONE; BR.col = v3(0.52f, 0.50f, 0.45f);
    box(v3(tx0 - 0.10f, -1.2f, -td - 0.10f), v3(tx1 + 0.10f, 0.85f, td + 0.10f));
    /* string courses */
    BR.layer = L_STONE; BR.col = quoin;
    box(v3(tx0 - 0.16f, 5.2f, -td - 0.16f), v3(tx1 + 0.16f, 5.48f, td + 0.16f));
    box(v3(tx0 - 0.16f, 9.6f, -td - 0.16f), v3(tx1 + 0.16f, 9.88f, td + 0.16f));
    box(v3(tx0 - 0.22f, th, -td - 0.22f), v3(tx1 + 0.22f, th + 0.38f, td + 0.22f));
    /* alternating corner quoins up the tower */
    if (!lod) for (int r = 0; r < 14; r++) {
        float y0 = 1.0f + r * 0.90f, y1 = y0 + 0.46f;
        float qx = (r & 1) ? 0.48f : 0.32f, qz = (r & 1) ? 0.32f : 0.48f;
        box(v3(tx0 - 0.05f, y0, td - qz), v3(tx0 + qx, y1, td + 0.05f));
        box(v3(tx1 - qx, y0, td - qz), v3(tx1 + 0.05f, y1, td + 0.05f));
        box(v3(tx0 - 0.05f, y0, -td - 0.05f), v3(tx0 + qx, y1, -td + qz));
        box(v3(tx1 - qx, y0, -td - 0.05f), v3(tx1 + 0.05f, y1, -td + qz));
    }
    /* corner buttresses on the west side of the tower */
    box(v3(tx0 - 0.65f, -0.8f, td - 0.55f), v3(tx0 + 0.1f, 6.8f, td + 0.15f));
    box(v3(tx0 - 0.65f, -0.8f, -td - 0.15f), v3(tx0 + 0.1f, 6.8f, -td + 0.55f));

    if (L->kind == 0) {
        /* square crenellated parapet with corner pinnacles */
        BR.layer = L_STONE; BR.col = quoin;
        for (int a = 0; a < 2; a++) for (int b = 0; b < 3; b++) {
            float bx = a ? tx1 - 0.58f : tx0 - 0.22f, bz = -td - 0.22f + b * (2 * td - 0.45f) / 2.f;
            box(v3(bx, th + 0.38f, bz), v3(bx + 0.80f, th + 1.38f, bz + 0.78f));
            float bz2 = a ? td - 0.58f : -td - 0.22f, bx2 = tx0 - 0.22f + b * (tx1 - tx0 + 0.44f - 0.80f) / 2.f;
            box(v3(bx2, th + 0.38f, bz2), v3(bx2 + 0.80f, th + 1.38f, bz2 + 0.78f));
        }
    } else {
        /* tall tapered slate spire, with corner pinnacles at the tower top */
        BR.layer = L_SLATE; BR.col = v3(0.40f, 0.44f, 0.50f);
        float cx = (tx0 + tx1) * 0.5f, apex = th + 11.2f;
        BR.layer = L_STONE; BR.col = quoin;
        for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) {
            float px0 = a ? tx1 - 0.42f : tx0 - 0.28f;
            float pz0 = b ? td - 0.42f : -td - 0.28f;
            box(v3(px0, th + 0.38f, pz0), v3(px0 + 0.70f, th + 2.15f, pz0 + 0.70f));
            box(v3(px0 + 0.12f, th + 2.15f, pz0 + 0.12f), v3(px0 + 0.58f, th + 2.85f, pz0 + 0.58f));
        }
        BR.layer = L_SLATE; BR.col = v3(0.40f, 0.44f, 0.50f);
        vec3 top = v3(cx, apex, 0);
        vec3 c4[4] = { v3(tx0 - 0.15f, th + 0.38f, -td - 0.15f), v3(tx1 + 0.15f, th + 0.38f, -td - 0.15f), v3(tx1 + 0.15f, th + 0.38f, td + 0.15f), v3(tx0 - 0.15f, th + 0.38f, td + 0.15f) };
        for (int k = 0; k < 4; k++) {
            vec3 a = c4[k], b = c4[(k + 1) & 3];
            vec3 n = v3_norm(v3_cross(v3_sub(b, a), v3_sub(top, a)));
            tri_n(a, b, top, n, n, n, 0, 0, 2.5f, 0, 1.25f, 5.0f);
        }
        /* weathervane / cross at spire apex */
        BR.layer = 0; BR.col = v3(0.85f, 0.75f, 0.35f);
        box(v3(cx - 0.05f, apex - 0.1f, -0.05f), v3(cx + 0.05f, apex + 1.15f, 0.05f));
        box(v3(cx - 0.42f, apex + 0.65f, -0.05f), v3(cx + 0.42f, apex + 0.75f, 0.05f));
    }

    /* belfry louvres on south (+z) and north (-z) faces of upper tower */
    float tcx = (tx0 + tx1) * 0.5f;
    for (int s = -1; s <= 1; s += 2) {
        float z = s * td;
        lancet(tcx, 10.6f, z, s, 0.48f, 2.3f, 0);
        BR.layer = L_PLANK; BR.col = v3(0.18f, 0.15f, 0.12f);
        for (int lv = 0; lv < 5; lv++) {
            float ly = 10.8f + lv * 0.36f;
            wall_quad(tcx - 0.42f, ly, tcx + 0.42f, ly + 0.12f, z + s * 0.075f, s);
        }
    }
    /* west face of a spire tower: louvred belfry opening and a lower lancet, so that face is not blank */
    if (L->kind == 1) {
        float wx = tx0;
        /* belfry opening and lower lancet on the west face */
        BR.layer = L_STONE; BR.col = v3(0.84f, 0.80f, 0.72f);
        box(v3(wx - 0.06f, 10.45f, -0.62f), v3(wx + 0.02f, 13.05f, 0.62f));
        BR.layer = 0; BR.col = v3(0.06f, 0.07f, 0.10f);
        box(v3(wx - 0.08f, 10.60f, -0.46f), v3(wx - 0.01f, 12.75f, 0.46f));
        BR.layer = L_PLANK; BR.col = v3(0.16f, 0.13f, 0.10f);
        for (int lv = 0; lv < 5; lv++) {
            float ly = 10.85f + lv * 0.36f;
            box(v3(wx - 0.11f, ly, -0.42f), v3(wx - 0.06f, ly + 0.11f, 0.42f));
        }
        BR.layer = L_STONE; BR.col = v3(0.84f, 0.80f, 0.72f);
        box(v3(wx - 0.06f, 3.25f, -0.50f), v3(wx + 0.02f, 5.55f, 0.50f));
        BR.layer = 0; BR.col = v3(0.06f, 0.07f, 0.10f);
        box(v3(wx - 0.08f, 3.40f, -0.34f), v3(wx - 0.01f, 5.30f, 0.34f));
    }
    /* tower clock face on the road-facing (+z) side */
    BR.layer = 0; BR.mat = M_OPAQUE;
    BR.col = v3(0.82f, 0.72f, 0.36f); disc(v3(tcx, 7.65f, td + 0.04f), v3(0, 0, 1), 0.92f, 16);
    BR.col = v3(0.08f, 0.11f, 0.18f); disc(v3(tcx, 7.65f, td + 0.06f), v3(0, 0, 1), 0.80f, 16);
    BR.col = v3(0.95f, 0.84f, 0.40f);
    wall_quad(tcx - 0.04f, 7.62f, tcx + 0.04f, 8.28f, td + 0.08f, 1);
    wall_quad(tcx - 0.04f, 7.61f, tcx + 0.52f, 7.69f, td + 0.08f, 1);

    /* lancet windows with tracery along both nave sides + chancel */
    for (int s = -1; s <= 1; s += 2) {
        for (int k = 0; k < 3; k++) {
            float x = nx0 + 2.25f + k * 3.35f;
            float em = (k == 1 && s > 0) ? 0.85f : 0.0f;
            lancet(x, 1.95f, s * nd, s, 0.46f, 2.85f, em);
        }
        lancet(nx1 + 2.4f, 1.75f, s * 2.85f, s, 0.42f, 2.2f, 0.0f);
    }
    /* arched oak doors: tower south face and nave south porch */
    BR.layer = L_PLANK; BR.col = v3(0.28f, 0.19f, 0.12f); BR.uvs = 1.5f;
    wall_quad(tcx - 0.62f, 0.0f, tcx + 0.62f, 2.45f, td + 0.05f, 1);
    BR.layer = wl; BR.col = stone; BR.uvs = 2.2f;
    box(v3(-3.5f, -0.3f, nd), v3(-1.1f, 3.1f, nd + 2.3f));
    gable_roof(-3.75f, -0.85f, nd + 2.55f, 4.25f, 3.05f, rl, rcol);
    BR.layer = L_PLANK; BR.col = v3(0.26f, 0.17f, 0.11f);
    wall_quad(-2.82f, 0.0f, -1.78f, 2.30f, nd + 2.34f, 1);

    /* weathered stone headstones in the churchyard (including visible front-yard rows) */
    BR.layer = L_STONE; BR.uvs = 1.4f;
    int nhs = lod ? 8 : 18;
    for (int k = 0; k < nhs; k++) {
        uint32_t hh = ihash(q, k, 915);
        float x, z;
        if (k < 10) {
            /* front churchyard between nave and road wall */
            x = -11.2f + (k % 5) * 5.2f + ((hh & 31) - 16) * 0.06f;
            z = nd + 3.2f + (k / 5) * 3.1f + (((hh >> 6) & 31) - 16) * 0.04f;
            if (fabsf(x + 2.3f) < 1.8f) x += 2.6f;   /* keep path to porch clear */
        } else {
            x = -11.0f + (hh & 255) / 255.f * 22.0f;
            z = -10.5f + ((hh >> 8) & 255) / 255.f * 5.5f;
        }
        float sh = 0.62f + ((hh >> 12) & 31) / 31.f * 0.24f;
        BR.col = v3(sh, sh * 0.98f, sh * 0.92f);
        float hw = 0.30f + ((hh >> 18) & 3) * 0.05f, ht = 0.85f + ((hh >> 20) & 3) * 0.16f;
        box(v3(x - hw, -0.2f, z - 0.09f), v3(x + hw, ht, z + 0.09f));
    }
    /* ancient churchyard yew: gnarled bark trunk + dark layered foliage blobs */
    {
        float yx = 9.2f, yz = 8.4f;
        BR.layer = L_BARK; BR.col = v3(0.52f, 0.38f, 0.28f); BR.uvs = 1.6f;
        tube(v3(yx, -0.3f, yz), v3(yx, 2.5f, yz), 0.44f, 0.30f, 7, 1);
        BR.layer = L_HEDGE; BR.mat = M_FOLIAGE; BR.col = v3(0.38f, 0.56f, 0.34f);
        blob(v3(yx, 3.3f, yz), 2.5f, 1.8f, 2.4f, 5, 8, 0.16f, q % 97);
        blob(v3(yx - 0.8f, 4.6f, yz + 0.4f), 1.9f, 1.6f, 1.9f, 4, 7, 0.15f, (q + 19) % 97);
        blob(v3(yx + 0.7f, 5.4f, yz - 0.3f), 1.5f, 1.5f, 1.5f, 4, 7, 0.15f, (q + 41) % 97);
        BR.mat = M_OPAQUE;
    }
    br_reset();
}

static const char *PUB_LINE1[] = { "THE RED", "THE", "THE", "THE WHITE", "THE", "THE", "THE ROYAL", "THE GREEN", "FOX AND", "THE" };
static const char *PUB_LINE2[] = { "LION", "PLOUGH", "CROWN", "HART", "BELL", "SWAN", "OAK", "MAN", "HOUNDS", "GEORGE" };

static void picnic_bench(float x, float z) {
    BR.layer = L_PLANK; BR.mat = M_OPAQUE; BR.uvs = 1.6f; BR.col = v3(0.62f, 0.46f, 0.30f);
    /* tabletop */
    box(v3(x - 0.95f, 0.72f, z - 0.42f), v3(x + 0.95f, 0.80f, z + 0.42f));
    /* two attached seats */
    box(v3(x - 0.95f, 0.42f, z - 0.88f), v3(x + 0.95f, 0.49f, z - 0.56f));
    box(v3(x - 0.95f, 0.42f, z + 0.56f), v3(x + 0.95f, 0.49f, z + 0.88f));
    /* sturdy timber legs and crossbars */
    BR.col = v3(0.46f, 0.34f, 0.22f);
    for (int s = -1; s <= 1; s += 2) {
        float lx = x + s * 0.72f;
        box(v3(lx - 0.06f, 0.0f, z - 0.78f), v3(lx + 0.06f, 0.42f, z + 0.78f));
        box(v3(lx - 0.06f, 0.0f, z - 0.34f), v3(lx + 0.06f, 0.72f, z - 0.24f));
        box(v3(lx - 0.06f, 0.0f, z + 0.24f), v3(lx + 0.06f, 0.72f, z + 0.34f));
    }
}
static void hanging_basket(float x, float y, float z) {
    BR.layer = 0; BR.mat = M_OPAQUE; BR.col = v3(0.14f, 0.14f, 0.14f);
    box(v3(x - 0.03f, y + 0.28f, z - 0.35f), v3(x + 0.03f, y + 0.34f, z + 0.08f));
    tube(v3(x, y + 0.06f, z), v3(x, y + 0.30f, z), 0.02f, 0.02f, 4, 1);
    BR.layer = L_HEDGE; BR.mat = M_FOLIAGE; BR.col = v3(0.65f, 0.85f, 0.55f);
    blob(v3(x, y, z), 0.26f, 0.20f, 0.26f, 3, 6, 0.14f, (uint32_t)(x * 13 + y * 7));
    BR.mat = M_OPAQUE; BR.layer = 0;
    BR.col = v3(0.88f, 0.18f, 0.24f);
    box(v3(x - 0.18f, y - 0.04f, z + 0.16f), v3(x - 0.04f, y + 0.10f, z + 0.28f));
    BR.col = v3(0.95f, 0.78f, 0.22f);
    box(v3(x + 0.05f, y - 0.02f, z + 0.16f), v3(x + 0.18f, y + 0.10f, z + 0.28f));
}

static void pub(const landmark *L, int lod) {
    uint32_t q = L->h;
    br_place((float)(L->x - CX0), L->y, (float)(L->z - CZ0), L->yaw, 1);
    BR.uvs = 2.4f; BR.mat = M_OPAQUE; BR.emis = 0;
    float W = 7.4f, D = 4.5f, E = 5.6f, rh = 2.8f;
    int render = (q >> 5) & 1;
    int thatch = ((q >> 6) % 3) == 0;
    int wl = render ? L_RENDER : L_BRICK;
    vec3 wc = render ? v3(0.95f, 0.92f, 0.84f) : v3(0.94f, 0.86f, 0.80f);
    int rl = thatch ? L_THATCH : L_SLATE;
    vec3 rcol = thatch ? v3(0.90f, 0.85f, 0.74f) : v3(0.46f, 0.50f, 0.56f);

    /* main walls + stone plinth + dark timber fascia band */
    BR.layer = wl; BR.col = wc;
    box_skip(v3(-W, -1.4f, -D), v3(W, E, D), 8);
    BR.layer = L_DRYSTONE; BR.col = v3(0.55f, 0.53f, 0.48f);
    box_skip(v3(-W - 0.06f, -1.4f, -D - 0.06f), v3(W + 0.06f, 0.42f, D + 0.06f), 8);
    if (render) {
        /* dark timber eaves & mid-floor beams on whitewashed pubs */
        BR.layer = L_PLANK; BR.col = v3(0.22f, 0.16f, 0.11f);
        box(v3(-W - 0.05f, 2.72f, D - 0.04f), v3(W + 0.05f, 2.90f, D + 0.06f));
        box(v3(-W - 0.05f, E - 0.18f, D - 0.04f), v3(W + 0.05f, E, D + 0.06f));
    }
    gable_end(-W, D, E, E + rh, -1, wl, wc);
    gable_end(W, D, E, E + rh, 1, wl, wc);
    gable_roof(-W - 0.42f, W + 0.42f, D + 0.48f, E + rh, E - 0.22f, rl, rcol);

    /* two brick chimneys with terracotta chimney pots */
    for (int s = -1; s <= 1; s += 2) {
        float cx = s * (W - 1.15f);
        BR.layer = L_BRICK; BR.col = v3(0.88f, 0.78f, 0.72f); BR.uvs = 2.0f;
        box(v3(cx - 0.48f, E + rh - 0.9f, -0.42f), v3(cx + 0.48f, E + rh + 1.25f, 0.42f));
        BR.layer = L_ROOF; BR.col = v3(0.82f, 0.50f, 0.36f);
        tube(v3(cx - 0.18f, E + rh + 1.25f, 0), v3(cx - 0.18f, E + rh + 1.62f, 0), 0.11f, 0.09f, 6, 1);
        tube(v3(cx + 0.18f, E + rh + 1.25f, 0), v3(cx + 0.18f, E + rh + 1.62f, 0), 0.11f, 0.09f, 6, 1);
    }

    /* small-paned windows (warm glow at night) and recessed pub door with canopy */
    for (int fl = 0; fl < 2; fl++) for (int k = 0; k < 4; k++) {
        float x = -W + 2 * W * (k + 0.5f) / 4.f, y = fl ? 4.10f : 1.55f;
        int door = fl == 0 && k == 1;
        float ww = door ? 0.58f : 0.66f, hh = door ? 1.12f : 0.74f; if (door) y = 1.12f;
        BR.layer = L_PLANK; BR.mat = M_OPAQUE; BR.col = v3(0.95f, 0.94f, 0.90f);
        wall_quad(x - ww - 0.10f, y - hh - 0.10f, x + ww + 0.10f, y + hh + 0.10f, D + 0.03f, 1);
        if (door) {
            BR.col = ((q >> 8) & 1) ? v3(0.14f, 0.28f, 0.18f) : v3(0.42f, 0.12f, 0.12f);
            wall_quad(x - ww, y - hh, x + ww, y + hh, D + 0.055f, 1);
            /* pitched porch canopy + warm lantern */
            BR.layer = L_SLATE; BR.col = v3(0.44f, 0.48f, 0.54f);
            box(v3(x - ww - 0.35f, y + hh + 0.08f, D), v3(x + ww + 0.35f, y + hh + 0.24f, D + 0.85f));
            BR.layer = 0; BR.mat = M_WINDOW; BR.col = v3(0.95f, 0.82f, 0.48f); BR.emis = 1.0f;
            box(v3(x + ww + 0.18f, y + hh - 0.28f, D + 0.04f), v3(x + ww + 0.36f, y + hh - 0.02f, D + 0.22f));
            BR.emis = 0; BR.mat = M_OPAQUE;
        } else {
            BR.mat = M_WINDOW; BR.layer = 0; BR.col = v3(0.05f, 0.06f, 0.07f); BR.emis = 1.0f;
            wall_quad(x - ww, y - hh, x + ww, y + hh, D + 0.055f, 1);
            BR.emis = 0; BR.mat = M_OPAQUE;
            /* small-pane glazing bars (2x2 mullions/transoms) */
            BR.layer = L_PLANK; BR.col = v3(0.94f, 0.93f, 0.88f);
            wall_quad(x - 0.03f, y - hh, x + 0.03f, y + hh, D + 0.072f, 1);
            wall_quad(x - ww * 0.5f - 0.02f, y - hh, x - ww * 0.5f + 0.02f, y + hh, D + 0.072f, 1);
            wall_quad(x + ww * 0.5f - 0.02f, y - hh, x + ww * 0.5f + 0.02f, y + hh, D + 0.072f, 1);
            wall_quad(x - ww, y - 0.03f, x + ww, y + 0.03f, D + 0.072f, 1);
            /* stone sill and lintel */
            BR.layer = L_STONE; BR.col = v3(0.78f, 0.75f, 0.68f);
            box(v3(x - ww - 0.14f, y - hh - 0.15f, D - 0.02f), v3(x + ww + 0.14f, y - hh - 0.04f, D + 0.14f));
            box(v3(x - ww - 0.14f, y + hh + 0.04f, D - 0.02f), v3(x + ww + 0.14f, y + hh + 0.16f, D + 0.14f));
        }
    }

    /* hanging baskets along the front wall */
    if (!lod) {
        hanging_basket(-W + 0.7f, 2.55f, D + 0.34f);
        hanging_basket(0.0f, 2.55f, D + 0.34f);
        hanging_basket(W - 0.7f, 2.55f, D + 0.34f);
    }

    /* readable two-line hanging pub sign on a stout post at road height (front-left) */
    int ni = (q >> 9) % (sizeof PUB_LINE1 / sizeof *PUB_LINE1);
    const char *l1 = PUB_LINE1[ni], *l2 = PUB_LINE2[ni];
    int maxlen = (int)strlen(l1); if ((int)strlen(l2) > maxlen) maxlen = (int)strlen(l2);
    float sx = -W - 1.2f, sz = D + 3.2f;
    float bw = fmaxf(1.8f, maxlen * 6 * 0.068f + 0.36f);
    float bh = 1.48f, by0 = 2.35f, by1 = by0 + bh;
    /* stout timber post + cross-arm */
    BR.layer = L_PLANK; BR.col = v3(0.22f, 0.16f, 0.11f);
    box(v3(sx - bw * 0.5f - 0.30f, -0.4f, sz - 0.11f), v3(sx - bw * 0.5f - 0.08f, by1 + 0.42f, sz + 0.11f));
    box(v3(sx - bw * 0.5f - 0.12f, by1 + 0.16f, sz - 0.06f), v3(sx + bw * 0.5f + 0.15f, by1 + 0.30f, sz + 0.06f));
    /* hanging board: gold frame + dark racing-green/burgundy face, text on BOTH sides */
    BR.layer = 0; BR.col = v3(0.82f, 0.70f, 0.34f);
    box(v3(sx - bw * 0.5f - 0.06f, by0 - 0.06f, sz - 0.06f), v3(sx + bw * 0.5f + 0.06f, by1 + 0.06f, sz + 0.06f));
    vec3 boardc = ((q >> 8) & 1) ? v3(0.08f, 0.22f, 0.14f) : v3(0.32f, 0.09f, 0.10f);
    BR.col = boardc;
    box(v3(sx - bw * 0.5f, by0, sz - 0.075f), v3(sx + bw * 0.5f, by1, sz + 0.075f));
    sign_text(l1, sx, by0 + bh * 0.70f, sz + 0.09f,  1, 0.068f, v3(0.98f, 0.90f, 0.56f));
    sign_text(l2, sx, by0 + bh * 0.28f, sz + 0.09f,  1, 0.074f, v3(0.98f, 0.90f, 0.56f));
    sign_text(l1, sx, by0 + bh * 0.70f, sz - 0.09f, -1, 0.068f, v3(0.98f, 0.90f, 0.56f));
    sign_text(l2, sx, by0 + bh * 0.28f, sz - 0.09f, -1, 0.074f, v3(0.98f, 0.90f, 0.56f));

    /* front terrace + picnic benches */
    BR.layer = L_GRAVEL; BR.col = v3(0.86f, 0.82f, 0.74f); BR.uvs = 2.5f;
    quad_uv(v3(-W - 0.5f, 0.03f, D + 0.05f), v3(W + 0.5f, 0.03f, D + 0.05f), v3(W + 0.5f, 0.03f, D + 3.8f), v3(-W - 0.5f, 0.03f, D + 3.8f), 0, 0, 6, 1.5f);
    picnic_bench(-3.8f, D + 2.2f);
    picnic_bench(0.5f, D + 2.2f);
    picnic_bench(4.6f, D + 2.2f);

    /* gravel car park to the side with low stone border */
    BR.layer = L_GRAVEL; BR.col = v3(0.82f, 0.79f, 0.72f); BR.uvs = 2.5f;
    quad_uv(v3(W + 0.6f, 0.03f, -D - 1.0f), v3(W + 9.5f, 0.03f, -D - 1.0f), v3(W + 9.5f, 0.03f, D + 3.8f), v3(W + 0.6f, 0.03f, D + 3.8f), 0, 0, 3.6f, 4.0f);
    BR.layer = L_DRYSTONE; BR.col = v3(0.70f, 0.68f, 0.62f); BR.uvs = 1.8f;
    box(v3(W + 9.3f, -0.3f, -D - 1.0f), v3(W + 9.75f, 0.75f, D + 3.8f));
    box(v3(W + 0.6f, -0.3f, -D - 1.35f), v3(W + 9.75f, 0.75f, -D - 0.90f));
    br_reset();
    (void)lod;
}
static void build_chunk(chunk *c) {
    CX0 = c->cx * CHUNK; CZ0 = c->cz * CHUNK;
    double x0 = CX0, z0 = CZ0, x1 = x0 + CHUNK, z1 = z0 + CHUNK;
    int lod = c->lod;
    hood H; hood_get(&H, x0 - 60, z0 - 60, x1 + 60, z1 + 60);
    RS = ihash(c->cx, c->cz, 7) | 1;
    /* village houses near this chunk */
    static __thread house hs[MAXH * 4]; int nh = 0;
    for (int k = 0; k < H.nnode; k++) if (H.node[k].village) {
        int ni = ifloor(H.node[k].x / MACRO), nj = ifloor(H.node[k].z / MACRO);
        if (fabs(H.node[k].x - (x0 + 32)) > 260 || fabs(H.node[k].z - (z0 + 32)) > 260) continue;
        nh += village_houses(&H, &H.node[k], ni, nj, hs + nh);
        if (nh > MAXH * 3) break;
    }
    /* ---- terrain ---- */
    int N = lod ? 16 : 32; float st = (float)(CHUNK / N);
    c->tn = N; c->ntv = (N + 1) * (N + 1); c->tv = malloc(sizeof(TV) * c->ntv);
    int G = N + 3;
    float *hg = malloc(sizeof(float) * G * G);
    gsample *gsv = malloc(sizeof(gsample) * (N + 1) * (N + 1));
    for (int j = 0; j < G; j++) for (int i = 0; i < G; i++) {
        double x = x0 + (i - 1) * st, z = z0 + (j - 1) * st;
        gsample gs;
        hg[j * G + i] = ground_h(&H, x, z, &gs);
        if (i >= 1 && j >= 1 && i <= N + 1 && j <= N + 1) gsv[(j - 1) * (N + 1) + (i - 1)] = gs;
    }
    c->lo[0] = 0; c->lo[2] = 0; c->hi[0] = (float)CHUNK; c->hi[2] = (float)CHUNK; c->lo[1] = 1e9f; c->hi[1] = -1e9f;
    for (int j = 0; j <= N; j++) for (int i = 0; i <= N; i++) {
        TV *t = &c->tv[j * (N + 1) + i];
        float h = hg[(j + 1) * G + i + 1];
        float hx = hg[(j + 1) * G + i + 2] - hg[(j + 1) * G + i], hz = hg[(j + 2) * G + i + 1] - hg[j * G + i + 1];
        vec3 n = v3_norm(v3(-hx, 2 * st, -hz));
        t->p[0] = i * st; t->p[1] = h; t->p[2] = j * st;
        t->n[0] = (int8_t)(n.x * 127); t->n[1] = (int8_t)(n.y * 127); t->n[2] = (int8_t)(n.z * 127); t->n[3] = 0;
        gsample *g = &gsv[j * (N + 1) + i];
        double x = x0 + i * st, z = z0 + j * st;
        t->a[0] = (uint8_t)clampf(g->road_d * 10, 0, 255);
        t->a[1] = g->water == 2 ? 255 : g->water == 1 ? 200 : (uint8_t)(g->bank * 150);
        t->a[2] = 0;
        float ao = 0;
        rhit rr;
        if (g->road_d < 12 && road_near(&H, x, z, 20, &rr)) {
            rside rs = roadside(rr.e, rr.lat > 0 ? 1 : -1, rr.s);
            if (rs.kind == B_HEDGE || rs.kind == B_WALL) { float hd = fabsf(road_edge_dist(&rr) - rs.verge - 0.9f); ao = expf(-hd * hd * 0.25f) * (rs.kind == B_HEDGE ? 1 : 0.6f); }
        }
        float garden=0;
        for(int k=0;k<nh;k++) {
            double dx=x-hs[k].x,dz=z-hs[k].z;
            if(fabs(dx)>16||fabs(dz)>16)continue;
            float c=cosf(hs[k].yaw),sn=sinf(hs[k].yaw);
            float lx=(float)(dx*c-dz*sn),lz=(float)(dx*sn+dz*c);
            float ex=fabsf(lx)-(hs[k].w*.5f+1.8f);
            float ez=lz>0?lz-(hs[k].d*.5f+6.0f):-lz-(hs[k].d*.5f+3.5f);
            float e=fmaxf(ex,ez);
            garden=fmaxf(garden,1-smoothstepf(-1.5f,2.5f,e));
        }
        t->a[2]=(uint8_t)(garden*255+.5f);
        t->a[3] = (uint8_t)(ao * 255);
        c->lo[1] = fminf(c->lo[1], h); c->hi[1] = fmaxf(c->hi[1], h);
    }
    free(hg); free(gsv);

    /* ---- roads ---- */
    BR.m = &c->rm; br_reset();
    for (int q = 0; q < H.nroad; q++) {
        redge *e = H.road[q];
        float t0 = edge_trim0(e), t1 = e->len - edge_trim1(e);
        int sub = lod ? 1 : 2;
        for (int k = 0; k < e->np - 1; k++) {
            double mx = e->ox + (e->px[k] + e->px[k + 1]) * 0.5, mz = e->oz + (e->pz[k] + e->pz[k + 1]) * 0.5;
            if (!in_chunk(mx, mz)) continue;
            float sa = e->ps[k], sb = e->ps[k + 1];
            if (sb <= t0 || sa >= t1) continue;
            sa = fmaxf(sa, t0); sb = fminf(sb, t1);
            for (int ss = 0; ss < sub; ss++) {
                float s0 = sa + (sb - sa) * ss / sub, s1 = sa + (sb - sa) * (ss + 1) / sub;
                enum { NC = 7 };
                vec3 row[2][NC]; float us[2][NC];
                for (int r = 0; r < 2; r++) {
                    float s = r ? s1 : s0, x, z, h, tx, tz; edge_at(e, s, &x, &z, &h, &tx, &tz);
                    float bs, bay = edge_bay(e, s, &bs);
                    float L = -(e->hw + (bs < 0 ? bay : 0)), Rr = e->hw + (bs > 0 ? bay : 0);
                    float u[NC] = { L - 0.4f, L, -e->hw * 0.5f, 0, e->hw * 0.5f, Rr, Rr + 0.4f };
                    for (int k2 = 0; k2 < NC; k2++) {
                        float uu = u[k2]; float y = h + 0.0f;
                        if (k2 == 0 || k2 == NC - 1) y -= 0.3f; else if (fabsf(uu) < e->hw) y += 0.04f * (1 - (uu / e->hw) * (uu / e->hw));
                        /* left is +u: (tz, -tx) -> right-handed with y up: facing +z, left is +x */
                        row[r][k2] = LP(e->ox + x + tz * uu, y, e->oz + z - tx * uu); us[r][k2] = uu;
                    }
                }
                for (int k2 = 0; k2 < NC - 1; k2++) {
                    vec3 a = row[0][k2], b = row[0][k2 + 1], cc = row[1][k2 + 1], d = row[1][k2];
                    vec3 n = v3_norm(v3_cross(v3_sub(d, a), v3_sub(b, a)));
                    if (n.y < 0) n = v3_scale(n, -1);
                    BR.col = v3(e->type ? 1.0f : 0.0f, e->grass_mid ? 1.0f : 0.0f, 0); BR.layer = L_TARMAC; BR.mat = 0; BR.emis = e->hw / 4.0f;
                    float ua = us[0][k2], ub = us[0][k2 + 1], uc = us[1][k2 + 1], ud = us[1][k2];
                    vert(a, n, ua, s0, BR.col); vert(cc, n, uc, s1, BR.col); vert(b, n, ub, s0, BR.col);
                    vert(a, n, ua, s0, BR.col); vert(d, n, ud, s1, BR.col); vert(cc, n, uc, s1, BR.col);
                }
            }
        }
    }
    /* junction aprons */
    for (int k = 0; k < H.nnode; k++) {
        rnode *nd = &H.node[k];
        if (!in_chunk(nd->x, nd->z)) continue;
        int ni = ifloor(nd->x / MACRO), nj = ifloor(nd->z / MACRO);
        float r = junction_r(ni, nj) + 0.6f;
        enum { NR = 32 };
        vec3 rim[NR]; float rh[NR];
        for (int a = 0; a < NR; a++) {
            float an = TAU * a / NR; double x = nd->x + cosf(an) * r, z = nd->z + sinf(an) * r;
            rhit rr; rh[a] = road_near(&H, x, z, r + 4, &rr) ? rr.h : nd->h;
            rim[a] = LP(x, rh[a] + 0.05f, z);
        }
        vec3 ctr = LP(nd->x, nd->h + 0.07f, nd->z);
        BR.col = v3(0, 0, 1); BR.layer = L_TARMAC; BR.mat = 0; BR.emis = 0;
        for (int a = 0; a < NR; a++) {
            vec3 p0 = rim[a], p1 = rim[(a + 1) % NR];
            vec3 m0 = v3_lerp(ctr, p0, 0.6f), m1 = v3_lerp(ctr, p1, 0.6f); m0.y = ctr.y + (p0.y - ctr.y) * 0.6f; m1.y = ctr.y + (p1.y - ctr.y) * 0.6f;
            vec3 up = v3(0, 1, 0);
            #define JV(P) vert(P, up, (float)((P).x + CX0) * 0.25f, (float)((P).z + CZ0) * 0.25f, BR.col)
            JV(ctr); JV(m1); JV(m0);
            JV(m0); JV(m1); JV(p1); JV(m0); JV(p1); JV(p0);
            vec3 s0 = v3(p0.x + (p0.x - ctr.x) * 0.03f, p0.y - 0.35f, p0.z + (p0.z - ctr.z) * 0.03f), s1 = v3(p1.x + (p1.x - ctr.x) * 0.03f, p1.y - 0.35f, p1.z + (p1.z - ctr.z) * 0.03f);
            JV(p0); JV(p1); JV(s1); JV(p0); JV(s1); JV(s0);
            #undef JV
        }
        /* fingerpost and place names */
        int ei[4], ej[4], ed[4], ae[4]; int ne = node_roads(ni, nj, ei, ej, ed, ae);
        float ang[4]; int na = 0; char txt[96] = ""; int tl = 0;
        for (int q = 0; q < ne; q++) {
            redge *e = 0; for (int w = 0; w < H.nroad; w++) if (H.road[w]->i == ei[q] && H.road[w]->j == ej[q] && H.road[w]->dir == ed[q]) e = H.road[w];
            if (!e) continue;
            float tx, tz; edge_at(e, ae[q] ? e->len - 8 : 8, 0, 0, 0, &tx, &tz); if (ae[q]) { tx = -tx; tz = -tz; }
            ang[na++] = atan2f(tx, tz);
            int oi = ae[q] ? ei[q] : (ed[q] == 0 ? ei[q] + 1 : ei[q]), oj = ae[q] ? ej[q] : (ed[q] == 0 ? ej[q] : ej[q] + 1);
            char nm[48], mi[8]; node_name(oi, oj, nm, sizeof nm); miles(e->len, mi, sizeof mi);
            if (tl < 80) tl += snprintf(txt + tl, sizeof txt - tl, "%s%s %s", tl ? "   " : "", nm, mi);
        }
        if (na >= 2) {
            /* stand the post in the widest gap between roads */
            float best = -1, ba = 0;
            for (int q = 0; q < na; q++) for (int w = 0; w < na; w++) if (q != w) {
                float d = ang[w] - ang[q]; while (d <= 0) d += TAU;
                int mid = 1; for (int o = 0; o < na; o++) if (o != q && o != w) { float d2 = ang[o] - ang[q]; while (d2 <= 0) d2 += TAU; if (d2 < d) mid = 0; }
                if (mid && d > best) { best = d; ba = ang[q] + d * 0.5f; }
            }
            double px = nd->x + sinf(ba) * (r + 1.5f), pz = nd->z + cosf(ba) * (r + 1.5f);
            BR.m = &c->wm;
            finger_post(LP(px, ground_h(&H, px, pz, 0), pz), ang, na);
            BR.m = &c->rm;
        }
        if (c->nsign < 4) { c->sign[c->nsign].x = ctr.x; c->sign[c->nsign].y = ctr.y; c->sign[c->nsign].z = ctr.z; snprintf(c->sign[c->nsign].text, 96, "%s", txt); c->nsign++; }
    }

    /* ---- roadside hedges, walls, fences, gates, poles, passing-place signs ---- */
    BR.m = &c->wm; br_reset();
    prun run = { 0 };
    for (int q = 0; q < H.nroad; q++) {
        redge *e = H.road[q];
        float t0 = edge_trim0(e) + 2.5f, t1 = e->len - edge_trim1(e) - 2.5f;
        float step = lod ? 4.0f : 2.0f;
        int ns = (int)(e->len / step) + 1;
        for (int side = -1; side <= 1; side += 2) {
            int prev_kind = -1; vec3 prev_p = v3(0, 0, 0); int prev_own = 0;
            run.n = 0; int run_kind = 0;
            float gate_s = -100; { int gk = 0; (void)gk; }
            for (int k = 0; k <= ns; k++) {
                float s = fminf(k * step, e->len);
                float x, z, h, tx, tz; edge_at(e, s, &x, &z, &h, &tx, &tz);
                rside rs = roadside(e, side, s);
                float bs, bay = edge_bay(e, s, &bs); if ((bs > 0) != (side > 0)) bay = 0;
                float off = e->hw + bay + rs.verge + (rs.kind == B_HEDGE ? 0.95f : rs.kind == B_FENCE ? 0.2f : 0.4f);
                double px = e->ox + x + tz * side * off, pz = e->oz + z - tx * side * off;
                int kind = rs.kind;
                if (s < t0 || s > t1) kind = B_NONE;
                for (int b = 0; b < e->nbr; b++) if (fabsf(s - e->br[b].s) < 12) kind = B_NONE;
                int vill = near_village(&H, px, pz, 100);
                if (vill && kind != B_NONE) kind = B_LOWWALL;
                if (kind != B_NONE && blocked(&H, hs, nh, px, pz, vill)) kind = B_NONE;
                /* other roads crossing our verge (near junctions) */
                if (kind != B_NONE) { rhit rr; if (road_near(&H, px, pz, 12, &rr) && rr.e != e && road_edge_dist(&rr) < 3.0f) kind = B_NONE; }
                /* field gates */
                int sg = (int)(s / 95.0f); uint32_t gh = ihash(e->i * 4 + e->dir * 2 + (side > 0), e->j * 977 + sg, 125);
                float gs = sg * 95.0f + 20 + (gh & 63);
                int gate = (gh >> 8 & 3) == 0 && (kind == B_HEDGE || kind == B_WALL) && fabsf(s - gs) < 2.4f;
                /* occasional gaps with a view across the field, more often on two-way roads */
                int gapseg = (int)(s / 38.0f);
                uint32_t gph = ihash(e->i * 8 + e->dir * 2 + (side > 0), e->j * 131 + gapseg, 128);
                float gapw = e->type == 1 ? 4.5f : 7.5f;
                int gap = kind == B_HEDGE && (gph & 7) < (e->type == 1 ? 4 : 6) && fmodf(s, 32.0f) < gapw;
                if (gap) kind = B_NONE;
                if (gate) {
                    if (fabsf(s - gs) < step * 0.5f + 0.01f && in_chunk(px, pz)) {
                        float gy = ground_h(&H, px, pz, 0);
                        double gx = px - tz * side * 0.6, gz = pz + tx * side * 0.6;
                        gate_at(LP(gx, gy, gz), atan2f(tx, tz) + PI * 0.5f, (gh >> 12) & 1);
                    }
                    kind = B_NONE;
                }
                vec3 p = LP(px, 0, pz);
                if (kind != B_NONE) p.y = ground_h(&H, px, pz, 0);
                /* segment (k-1,k) belongs to the chunk holding its midpoint */
                int own = 0;
                if (k > 0 && prev_kind == kind && kind != B_NONE) {
                    double mx = (p.x + prev_p.x) * 0.5 + CX0, mz = (p.z + prev_p.z) * 0.5 + CZ0;
                    own = in_chunk(mx, mz);
                }
                if (own) { if (!run.n) { prun_add(&run, prev_p); run_kind = kind; } prun_add(&run, p); }
                else if (run.n) emit_run(c, &run, run_kind, e->hedge_h, ihash(e->i, e->j, 126 + side), lod);
                /* hedgerow trees, decided on the 4 m lattice */
                if (kind == B_HEDGE && fmodf(s, 4.0f) < 0.01f && in_chunk(px, pz)) {
                    uint32_t th = ihash(e->i * 8 + e->dir * 2 + (side > 0), e->j * 4096 + (int)(s / 4), 127);
                    if ((th & 1023) < 78) tree_add(c, px + tz * side * 0.3, p.y, pz - tx * side * 0.3, 0.8f + ((th >> 10) & 255) / 255.f * 0.45f, ((th >> 18) & 3) == 0 ? T_ASH : ((th >> 18) & 7) == 1 ? T_THORN : ((th >> 20) & 1) ? T_OAK2 : T_OAK, th);
                }
                prev_kind = kind; prev_p = p; prev_own = own; (void)prev_own; (void)gate_s;
            }
            if (run.n) emit_run(c, &run, run_kind, e->hedge_h, ihash(e->i, e->j, 126 + side), lod);
        }
        /* passing-place signs */
        for (int p = 0; p < e->npp; p++) {
            float s = e->pp[p].s + 6 * e->pp[p].side;
            float x, z, h, tx, tz; edge_at(e, s, &x, &z, &h, &tx, &tz);
            float side = e->pp[p].side, off = e->hw + e->pp[p].hw + 0.5f;
            double px = e->ox + x + tz * side * off, pz = e->oz + z - tx * side * off;
            if (in_chunk(px, pz)) sign_post(LP(px, h, pz), atan2f(tx, tz) + (side > 0 ? PI : 0), 1);
        }
        /* telegraph poles behind the verge */
        if (e->poles) {
            float side = (float)e->poles; rside rs = roadside(e, (int)side, 0);
            float off = e->hw + rs.verge + 2.6f;
            vec3 prevtop = v3(0, 0, 0); int have = 0; int prev_in = 0;
            for (float s = 30; s < e->len - 30; s += 48) {
                float x, z, h, tx, tz; edge_at(e, s, &x, &z, &h, &tx, &tz);
                double px = e->ox + x + tz * side * off, pz = e->oz + z - tx * side * off;
                int skip = 0; for (int b = 0; b < e->nbr; b++) if (fabsf(s - e->br[b].s) < 14) skip = 1;
                if (blocked(&H, hs, nh, px, pz, 0)) skip = 1;
                if (skip) continue;
                float gy = ground_h(&H, px, pz, 0);
                vec3 p = LP(px, gy, pz); float yaw = atan2f(tx, tz) + PI * 0.5f;
                int inside = in_chunk(px, pz);
                if (inside) tpole(p, yaw);
                vec3 top = v3_add(p, v3(0, 8.0f, 0));
                if (have && prev_in && !lod) {
                    vec3 ax = v3(sinf(yaw) * 0.55f, 0, cosf(yaw) * 0.55f);
                    wire(v3_add(prevtop, ax), v3_add(top, ax), 0.45f); wire(v3_sub(prevtop, ax), v3_sub(top, ax), 0.45f);
                }
                prevtop = top; have = 1; prev_in = inside;
            }
        }
        /* humpback bridges owned by the chunk holding the crossing */
        for (int b = 0; b < e->nbr; b++) if (in_chunk(e->ox + e->br[b].x, e->oz + e->br[b].z)) humpback(e, &e->br[b]);
    }

    /* ---- field boundaries (Voronoi) ---- */
    {
        int a0 = ifloor(x0 / FCELL) - 1, a1 = ifloor(x1 / FCELL) + 1, b0 = ifloor(z0 / FCELL) - 1, b1 = ifloor(z1 / FCELL) + 1;
        float step = lod ? 4.0f : 2.0f;
        for (int b = b0; b <= b1; b++) for (int a = a0; a <= a1; a++) {
            fseed S = fseed_at(a, b);
            pv2 P[64], Q[64]; int n = 4; float R = (float)FCELL * 2.5f;
            P[0] = (pv2){ -R, -R, -1 }; P[1] = (pv2){ R, -R, -1 }; P[2] = (pv2){ R, R, -1 }; P[3] = (pv2){ -R, R, -1 };
            fseed NB[25]; int nn = 0;
            for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) {
                if (!dx && !dy) continue;
                fseed T = fseed_at(a + dx, b + dy); NB[nn] = T;
                float mx = (float)((T.x - S.x) * 0.5), mz = (float)((T.z - S.z) * 0.5);
                float l = sqrtf(mx * mx + mz * mz); float nx = mx / l, nz = mz / l;
                n = clip_poly(P, n, nx, nz, l, nn, Q); memcpy(P, Q, sizeof(pv2) * n); nn++;
            }
            for (int i = 0; i < n; i++) {
                pv2 A = P[i], B = P[(i + 1) % n];
                if (B.lab < 0) continue;
                fseed *T = &NB[B.lab];
                if (T->a < a || (T->a == a && T->b < b)) continue;   /* each shared edge once */
                int kind = fb_kind(&S, T);
                if (kind == FB_NONE) continue;
                double ax = S.x + A.x, az = S.z + A.z, bx = S.x + B.x, bz = S.z + B.z;
                /* clip the edge to this chunk */
                double t0 = 0, t1 = 1, dx = bx - ax, dz = bz - az;
                double pp[4] = { -dx, dx, -dz, dz }, qq[4] = { ax - x0, x1 - ax, az - z0, z1 - az }; int ok = 1;
                for (int w = 0; w < 4 && ok; w++) {
                    if (fabs(pp[w]) < 1e-9) { if (qq[w] < 0) ok = 0; continue; }
                    double t = qq[w] / pp[w]; if (pp[w] < 0) { if (t > t1) ok = 0; else if (t > t0) t0 = t; } else { if (t < t0) ok = 0; else if (t < t1) t1 = t; }
                }
                if (!ok || t1 <= t0) continue;
                double L = sqrt(dx * dx + dz * dz) * (t1 - t0); int ns = (int)ceil(L / step); if (ns < 1) ns = 1;
                uint32_t sh = ihash(a * 31 + T->a, b * 31 + T->b, 190);
                int bk = kind == FB_HEDGE ? B_HEDGE : kind == FB_WALL ? B_WALL : B_FENCE;
                run.n = 0;
                for (int w = 0; w <= ns; w++) {
                    double t = t0 + (t1 - t0) * w / ns, px = ax + dx * t, pz = az + dz * t;
                    int ok2 = 1;
                    rhit rr; if (road_near(&H, px, pz, 16, &rr) && road_edge_dist(&rr) < 6.5f) ok2 = 0;
                    if (ok2 && blocked(&H, hs, nh, px, pz, 0)) ok2 = 0;
                    if (ok2 && near_village(&H, px, pz, 60)) ok2 = 0;
                    if (ok2) prun_add(&run, LP(px, ground_h(&H, px, pz, 0), pz));
                    else emit_run(c, &run, bk, 2.0f + (sh & 255) / 255.f * 0.9f, sh, lod);
                }
                emit_run(c, &run, bk, 2.0f + (sh & 255) / 255.f * 0.9f, sh, lod);
                /* hedgerow trees along field hedges on a 4 m lattice of the full edge */
                if (kind == FB_HEDGE) {
                    double full = sqrt(dx * dx + dz * dz);
                    for (int w = (int)(t0 * full / 4); w <= (int)(t1 * full / 4) + 1; w++) {
                        double t = w * 4 / full; if (t < t0 || t > t1) continue;
                        double px = ax + dx * t, pz = az + dz * t; if (!in_chunk(px, pz)) continue;
                        uint32_t th = ihash(a * 64 + T->a, b * 64 + T->b * 4096 + w, 191);
                        if ((th & 1023) >= 40) continue;
                        rhit rr; if (road_near(&H, px, pz, 16, &rr) && road_edge_dist(&rr) < 6.5f) continue;
                        if (blocked(&H, hs, nh, px, pz, 0)) continue;
                        tree_add(c, px, ground_h(&H, px, pz, 0), pz, 0.85f + ((th >> 10) & 255) / 255.f * 0.5f, ((th >> 18) & 3) == 0 ? T_ASH : ((th >> 20) & 1) ? T_OAK2 : T_OAK, th);
                    }
                }
            }
            /* parkland oaks in pasture */
            if ((S.type == F_PASTURE || S.type == F_MEADOW) && (S.h >> 24) < 90) {
                int nt = 1 + ((S.h >> 20) & 1);
                for (int k = 0; k < nt; k++) {
                    uint32_t th = ihash(a, b, 195 + k);
                    double px = S.x + ((th & 255) / 255.0 - 0.5) * 50, pz = S.z + (((th >> 8) & 255) / 255.0 - 0.5) * 50;
                    if (!in_chunk(px, pz)) continue;
                    fseed F = field_at(px, pz); if (F.a != a || F.b != b) continue;
                    rhit rr; if (road_near(&H, px, pz, 20, &rr) && road_edge_dist(&rr) < 12) continue;
                    if (blocked(&H, hs, nh, px, pz, 0)) continue;
                    tree_add(c, px, ground_h(&H, px, pz, 0), pz, 1.15f + ((th >> 16) & 255) / 255.f * 0.35f, T_OAK, th);
                }
            }
        }
    }
    /* ---- woods ---- */
    for (int gz = ifloor(z0 / 9.0); gz * 9.0 < z1; gz++) for (int gx = ifloor(x0 / 9.0); gx * 9.0 < x1; gx++) {
        uint32_t th = ihash(gx, gz, 200);
        double px = (gx + 0.1 + 0.8 * (th & 255) / 255.0) * 9.0, pz = (gz + 0.1 + 0.8 * ((th >> 8) & 255) / 255.0) * 9.0;
        if (!in_chunk(px, pz)) continue;
        fseed F = field_at(px, pz); if (F.type != F_WOOD) continue;
        rhit rr; if (road_near(&H, px, pz, 16, &rr) && road_edge_dist(&rr) < 3.5f + ((th >> 16) & 3)) continue;
        if (blocked(&H, hs, nh, px, pz, 0)) continue;
        int ty = ((th >> 18) & 7); ty = ty < 3 ? T_OAK : ty < 5 ? T_BEECH : ty < 7 ? T_ASH : T_OAK2;
        tree_add(c, px, ground_h(&H, px, pz, 0), pz, 0.8f + ((th >> 21) & 255) / 255.f * 0.4f, ty, th);
    }
    /* ---- brooks: water surface and willows ---- */
    BR.m = &c->wa; br_reset();
    for (int q = 0; q < H.nstream; q++) {
        redge *e = H.stream[q];
        for (int k = 0; k < e->np - 1; k++) {
            double mx = e->ox + (e->px[k] + e->px[k + 1]) * 0.5, mz = e->oz + (e->pz[k] + e->pz[k + 1]) * 0.5;
            if (!in_chunk(mx, mz)) continue;
            vec3 r0[2], r1[2];
            for (int r = 0; r < 2; r++) {
                int kk = k + r; float x = e->px[kk], z = e->pz[kk];
                int ka = kk > 0 ? kk - 1 : kk, kb = kk < e->np - 1 ? kk + 1 : kk;
                float tx = e->px[kb] - e->px[ka], tz = e->pz[kb] - e->pz[ka], tl = sqrtf(tx * tx + tz * tz) + 1e-6f; tx /= tl; tz /= tl;
                float w = e->hw + 1.4f, y = e->ph[kk] + 0.32f;
                vec3 *R = r ? r1 : r0;
                R[0] = LP(e->ox + x + tz * w, y, e->oz + z - tx * w); R[1] = LP(e->ox + x - tz * w, y, e->oz + z + tx * w);
            }
            BR.col = v3(1, 1, 1); BR.layer = 0; BR.mat = M_WATER;
            vec3 up = v3(0, 1, 0);
            vert(r0[0], up, 0, e->ps[k], BR.col); vert(r1[0], up, 0, e->ps[k + 1], BR.col); vert(r1[1], up, 1, e->ps[k + 1], BR.col);
            vert(r0[0], up, 0, e->ps[k], BR.col); vert(r1[1], up, 1, e->ps[k + 1], BR.col); vert(r0[1], up, 1, e->ps[k], BR.col);
            /* willows and alders on the banks */
            uint32_t th = ihash(e->i, e->j * 1000 + k, 210);
            if ((th & 255) < 22) {
                float sd = (th & 256) ? 1.f : -1.f, off = e->hw + 2.5f + ((th >> 9) & 3);
                float x = e->px[k], z = e->pz[k], tx = e->px[k + 1] - x, tz = e->pz[k + 1] - z, tl = sqrtf(tx * tx + tz * tz) + 1e-6f; tx /= tl; tz /= tl;
                double px = e->ox + x + tz * sd * off, pz = e->oz + z - tx * sd * off;
                rhit rr; if (in_chunk(px, pz) && !(road_near(&H, px, pz, 16, &rr) && road_edge_dist(&rr) < 5)) tree_add(c, px, ground_h(&H, px, pz, 0), pz, 0.8f + ((th >> 12) & 255) / 255.f * 0.3f, (th >> 20) & 1 ? T_WILLOW : T_THORN, th);
            }
        }
    }
    /* lakes: a disc at the water level, a little beyond the shore */
    for (int l = 0; l < H.nlake; l++) {
        if (!in_chunk(H.lake[l].x, H.lake[l].z)) continue;
        enum { NA = 56, NRg = 7 };
        float ca = cosf(H.lake[l].ang), sa = sinf(H.lake[l].ang);
        vec3 ring[NRg + 1][NA];
        for (int r = 0; r <= NRg; r++) for (int a = 0; a < NA; a++) {
            float th = TAU * a / NA, rn = 1.22f * r / NRg;
            float wob = 1 + 0.12f * sinf(th * 3 + H.lake[l].ang * 5) + 0.07f * sinf(th * 5 + 1.3f);
            float u = cosf(th) * H.lake[l].r * wob * rn * H.lake[l].ex, v = sinf(th) * H.lake[l].r * wob * rn;
            double x = H.lake[l].x + u * ca - v * sa, z = H.lake[l].z + u * sa + v * ca;
            ring[r][a] = LP(x, H.lake[l].level, z);
        }
        BR.col = v3(1, 1, 1); BR.layer = 0; BR.mat = M_WATER; vec3 up = v3(0, 1, 0);
        for (int r = 0; r < NRg; r++) for (int a = 0; a < NA; a++) {
            vec3 p0 = ring[r][a], p1 = ring[r][(a + 1) % NA], p2 = ring[r + 1][(a + 1) % NA], p3 = ring[r + 1][a];
            vert(p0, up, p0.x, p0.z, BR.col); vert(p2, up, p2.x, p2.z, BR.col); vert(p1, up, p1.x, p1.z, BR.col);
            vert(p0, up, p0.x, p0.z, BR.col); vert(p3, up, p3.x, p3.z, BR.col); vert(p2, up, p2.x, p2.z, BR.col);
        }
        /* a few willows on the shore */
        for (int k = 0; k < 7; k++) {
            uint32_t th = ihash(l, k, 220 + (int)(H.lake[l].x));
            float an = TAU * ((th & 1023) / 1023.f);
            float wob = 1 + 0.12f * sinf(an * 3 + H.lake[l].ang * 5) + 0.07f * sinf(an * 5 + 1.3f);
            float rn = 1.32f; float u = cosf(an) * H.lake[l].r * wob * rn * H.lake[l].ex, v = sinf(an) * H.lake[l].r * wob * rn;
            double x = H.lake[l].x + u * ca - v * sa, z = H.lake[l].z + u * sa + v * ca;
            rhit rr; if (road_near(&H, x, z, 16, &rr) && road_edge_dist(&rr) < 5) continue;
            CX0 = c->cx * CHUNK; CZ0 = c->cz * CHUNK;
            tree_add(c, x, ground_h(&H, x, z, 0), z, 0.9f + ((th >> 12) & 255) / 255.f * 0.3f, (th >> 22) & 1 ? T_WILLOW : T_OAK2, th);
        }
    }
    /* ---- cottages ---- */
    BR.m = &c->wm;
    for (int k = 0; k < nh; k++) if (in_chunk(hs[k].x, hs[k].z)) {
        int dup = 0; for (int o = 0; o < k; o++) if (hs[o].x == hs[k].x && hs[o].z == hs[k].z) dup = 1;
        if (!dup) cottage(&hs[k], lod);
    }
    br_reset();
    /* ---- parish churches and pubs, deterministic per village ---- */
    {
        static __thread landmark lm[64]; int nlm = 0;
        hood HL; hood_get(&HL, x0 - 200, z0 - 200, x1 + 200, z1 + 200);
        for (int k = 0; k < HL.nnode; k++) if (HL.node[k].village) {
            int ni = ifloor(HL.node[k].x / MACRO), nj = ifloor(HL.node[k].z / MACRO);
            nlm += village_landmarks(&HL, hs, nh, &HL.node[k], ni, nj, lm + nlm);
            if (nlm > 56) break;
        }
        for (int k = 0; k < HL.nroad && nlm < 62; k++) nlm += road_pub(&HL, hs, nh, HL.road[k], lm + nlm);
        BR.m = &c->wm;
        for (int k = 0; k < nlm; k++) if (in_chunk(lm[k].x, lm[k].z)) {
            int dup = 0; for (int o = 0; o < k; o++) if (lm[o].x == lm[k].x && lm[o].z == lm[k].z) dup = 1;
            if (dup) continue;
            if (getenv("SH_LMDBG")) fprintf(stderr, "landmark kind %d at %.1f %.1f %.1f yaw %.2f\n", lm[k].kind, lm[k].x, lm[k].y, lm[k].z, lm[k].yaw);
            if (lm[k].kind <= 1) church(&lm[k], lod); else pub(&lm[k], lod);
        }
        /* trees in this chunk, including those overlapping a landmark whose origin is in a neighbour */
        for (int k = 0; k < nlm; k++) {
            float clear = lm[k].kind <= 1 ? 28.0f : 14.0f;
            int w = 0;
            for (int t = 0; t < c->ntr; t++) {
                double tx = c->tr[t].x + CX0, tz = c->tr[t].z + CZ0;
                double dx = tx - lm[k].x, dz = tz - lm[k].z;
                if (dx * dx + dz * dz < clear * clear) continue;
                c->tr[w++] = c->tr[t];
            }
            c->ntr = w;
        }
        br_reset();
        hood_put(&HL);
    }
    free(run.p);
    /* bounds */
    mesh *ms[4] = { &c->wm, &c->rm, &c->wa, &c->cm };
    for (int m = 0; m < 4; m++) for (int i = 0; i < ms[m]->n; i++) {
        V *v = &ms[m]->v[i];
        for (int e = 0; e < 3; e++) { c->lo[e] = fminf(c->lo[e], v->p[e]); c->hi[e] = fmaxf(c->hi[e], v->p[e]); }
    }
    for (int i = 0; i < c->ntr; i++) { tinst *t = &c->tr[i]; float r = 9 * t->s;
        c->lo[0] = fminf(c->lo[0], t->x - r); c->hi[0] = fmaxf(c->hi[0], t->x + r); c->lo[2] = fminf(c->lo[2], t->z - r); c->hi[2] = fmaxf(c->hi[2], t->z + r);
        c->lo[1] = fminf(c->lo[1], t->y); c->hi[1] = fmaxf(c->hi[1], t->y + 22 * t->s); }
    hood_put(&H);
}

