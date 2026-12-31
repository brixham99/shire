/* by_frame.c - one frame: light and weather for the hour, the shadow map, sky, the streamed countryside, trees,
 * the far hills, traffic and the red Model X, rain, glass, bloom, the windscreen and the HUD. */

static int g_nohud; static int g_skip; static float g_exposure = 0.85f;
typedef struct { float x, y, z, s, yaw, hue, a, b; } tiv;
static tiv TI[24000]; static int tcount[NTT][NTREELOD], tstart[NTT][NTREELOD];

static inline vec3 v3mix(vec3 a, vec3 b, float t) { return v3_lerp(a, b, clampf(t, 0, 1)); }
static struct { vec3 sun, sund, sunc, sky, hor, fog, moon; float day, night, dens, fall, sh, moonb, expo, hl; } L;
static void light_for_hour(void) {
    vec3 sd = sun_dir_at(G.tod);
    float el = sd.y, cl = G.cloud, rain = G.rain;
    float day = smoothstepf(-0.12f, 0.12f, el), golden = 1 - smoothstepf(0.02f, 0.45f, el), twi = smoothstepf(-0.2f, 0.0f, el) * (1 - smoothstepf(0.0f, 0.15f, el));
    L.day = day; L.night = 1 - smoothstepf(-0.2f, 0.02f, el);
    L.sund = sd;
    vec3 warm = v3(1.0f, 0.42f, 0.16f), white = v3(1.0f, 0.94f, 0.86f);
    vec3 sunc = v3_scale(v3mix(white, warm, golden), 2.9f * smoothstepf(-0.04f, 0.1f, el) * (1 - cl * 0.82f));
    /* the moon rides opposite-ish to the sun */
    vec3 md = v3_norm(v3(-sd.x * 0.8f + 0.2f, fmaxf(-sd.y, 0.0f) * 0.9f + 0.25f, -sd.z * 0.8f - 0.3f));
    L.moon = md; L.moonb = L.night * (1 - cl * 0.7f);
    vec3 moonc = v3_scale(v3(0.55f, 0.65f, 0.95f), 0.16f * L.moonb);
    float useSun = smoothstepf(-0.06f, 0.02f, el);
    L.sun = useSun > 0.5f ? sd : md;
    L.sunc = useSun > 0.5f ? sunc : moonc;
    if (useSun > 0.5f && el < 0.05f) L.sun.y = fmaxf(L.sun.y, 0.05f);
    vec3 skyD = v3(0.22f, 0.42f, 0.85f), skyO = v3(0.5f, 0.54f, 0.6f), skyN = v3(0.006f, 0.009f, 0.02f), skyT = v3(0.2f, 0.22f, 0.42f);
    vec3 horD = v3(0.66f, 0.76f, 0.9f), horO = v3(0.62f, 0.65f, 0.68f), horN = v3(0.012f, 0.016f, 0.03f), horT = v3(1.0f, 0.52f, 0.28f);
    vec3 sky = v3mix(skyD, skyO, cl * 0.9f), hor = v3mix(horD, horO, cl * 0.9f);
    sky = v3mix(sky, skyT, twi * 0.6f); hor = v3mix(hor, v3mix(horT, horO, cl * 0.7f), twi);
    float lum = smoothstepf(-0.2f, 0.1f, el);
    sky = v3mix(skyN, sky, lum); hor = v3mix(horN, hor, lum);
    float dim = 1 - rain * 0.35f - cl * 0.15f;
    L.sky = v3_scale(sky, dim); L.hor = v3_scale(hor, dim);
    L.dens = 0.00012f + G.fog * 0.0095f + rain * 0.0012f;
    L.fall = 0.012f;
    L.fog = v3_scale(v3mix(L.hor, v3(0.62f, 0.64f, 0.66f), 0.4f + G.fog * 0.3f), 0.95f * (0.15f + 0.85f * lum));
    if (L.night > 0.5f) L.fog = v3mix(L.fog, v3(0.015f, 0.018f, 0.025f), L.night);
    L.sh = useSun > 0.5f ? (1 - cl * 0.75f) * smoothstepf(0.0f, 0.12f, el) : 0.5f * L.moonb;
    L.expo = 1.0f + L.night * 1.6f + (1 - day) * 0.4f;
    L.hl = (day < 0.55f || G.fog > 0.45f || rain > 0.6f) ? 1.0f : 0.0f;
}

static mat4 m4_from_basis(vec3 x, vec3 y, vec3 z, vec3 t) {
    mat4 m = {{ x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, t.x, t.y, t.z, 1 }};
    return m;
}
static mat4 veh_matrix(vec3 p, float yaw, float pitch, float roll) {
    vec3 f = v3(sinf(yaw) * cosf(pitch), sinf(pitch), cosf(yaw) * cosf(pitch));
    vec3 l0 = v3(cosf(yaw), 0, -sinf(yaw));
    vec3 u0 = v3_cross(f, l0);
    vec3 l = v3_add(v3_scale(l0, cosf(roll)), v3_scale(u0, sinf(roll)));
    vec3 u = v3_cross(f, l);
    return m4_from_basis(l, u, f, p);
}
static mat4 m4_translate(vec3 t) { mat4 m = m4_identity(); m.m[12] = t.x; m.m[13] = t.y; m.m[14] = t.z; return m; }

typedef struct { int type; mat4 M; vec3 paint; float lampA[4], lampB[4]; float spin, steer; int own; float wiper; } vdraw;
static vdraw VD[MAXV + 1]; static int nvd;
static void gather_vehicles(void) {
    nvd = 0;
    float night = L.hl;
    {
        vdraw *d = &VD[nvd++]; memset(d, 0, sizeof *d);
        d->type = VT_MODELX; d->own = 1;
        d->M = veh_matrix(rel(G.px, G.py, G.pz), G.yaw, G.pitch, G.roll);
        d->paint = VM[VT_MODELX].paint;
        float blink = fmodf(G.t, 0.8f) < 0.4f ? 1 : 0;
        d->lampA[0] = fmaxf(night, G.hl_flash > 0 ? 1.5f : 0); d->lampA[1] = night * 0.35f + 0.05f; d->lampA[2] = G.brake_lamp ? 1 : 0; d->lampA[3] = G.rev_gear ? 1 : 0;
        d->lampB[0] = 0.6f; d->lampB[1] = (G.so_player_rev && G.so_ai >= 0) ? blink : 0; d->lampB[2] = 1;
        d->spin = G.spin; d->steer = G.steer; d->wiper = G.wiper_ph;
    }
    for (int k = 0; k < MAXV; k++) {
        veh *v = &G.V[k]; if (!v->active) continue;
        double dx = v->x - G.px, dz = v->z - G.pz; if (dx * dx + dz * dz > 500.0 * 500.0) continue;
        vdraw *d = &VD[nvd++]; memset(d, 0, sizeof *d);
        d->type = v->type; d->M = veh_matrix(rel(v->x, v->y, v->z), v->yaw + (v->rev ? 0 : 0), v->pitch * (v->dir > 0 ? 1 : 1), 0);
        d->paint = v->paint;
        float flash = v->flash_t > 0 ? 1 : 0;
        d->lampA[0] = fmaxf(night, flash * 1.5f); d->lampA[1] = night * 0.35f + 0.03f; d->lampA[2] = v->brake || (v->speed < 0.2f && v->state != AI_DRIVE) ? 1 : 0; d->lampA[3] = v->rev;
        d->lampB[0] = 0.5f; d->lampB[1] = (v->state == AI_PULLIN || v->state == AI_WAIT) && fmodf(G.t, 0.8f) < 0.4f ? 1 : 0;
        d->spin = v->spin; d->steer = v->steer;
    }
}
static void set_model(int prog, mat4 M) { glUniformMatrix4fv(R.U[prog].model, 1, 0, M.m); }
static void draw_mesh(GLuint vao, int n) { if (!n) return; glBindVertexArray(vao); glDrawArrays(GL_TRIANGLES, 0, n); R.draws++; R.tris += n / 3; }
/* part: 0 body+inner+wheels, 1 glass, 2 shadow casters */
static void draw_vehicle(const vdraw *d, int prog, int part) {
    const vmodel *vm = &VM[d->type];
    if (part != 2) {
        glUniform4f(R.U[prog].paint, d->paint.x, d->paint.y, d->paint.z, 1);
        glUniform4fv(R.U[prog].lampA, 1, d->lampA); glUniform4fv(R.U[prog].lampB, 1, d->lampB);
    }
    set_model(prog, d->M);
    if (part == 1) { draw_mesh(R.vaoVeh[d->type][1], R.nveh[d->type][1]); return; }
    if (!(part == 0 && d->own && G.cam_mode == CAM_COCKPIT)) draw_mesh(R.vaoVeh[d->type][0], R.nveh[d->type][0]);
    /* The Model X interior is designed for the driver's camera only. */
    if (d->type != VT_MODELX) {
        if (part == 0) draw_mesh(R.vaoVeh[d->type][2], R.nveh[d->type][2]);
    } else if (part == 0 && d->own && G.cam_mode == CAM_COCKPIT) {
        draw_mesh(R.vaoVeh[d->type][2], R.nveh[d->type][2]);
    }
    /* wheels */
    for (int a = 0; a < 2; a++) for (int s = -1; s <= 1; s += 2) {
        float az = a ? vm->rear_axle : vm->front_axle;
        float r = (a && vm->rear_wheel_r > 0) ? vm->rear_wheel_r : vm->wheel_r;
        float sc = r / vm->wheel_r;
        float st = a ? 0 : d->steer;
        /* local: spin about x, then steer about y, mirrored for the right-hand side */
        float sp = d->spin / sc;
        float cy = cosf(st + (s < 0 ? PI : 0)), sy = sinf(st + (s < 0 ? PI : 0));
        float cs = cosf(s < 0 ? -sp : sp), ss = sinf(s < 0 ? -sp : sp);
        vec3 X = v3(cy, 0, -sy), Y0 = v3(0, cs, ss), Z0 = v3(0, -ss, cs);
        vec3 Y = v3(Y0.x * cy + Y0.z * sy, Y0.y, -Y0.x * sy + Y0.z * cy), Z = v3(Z0.x * cy + Z0.z * sy, Z0.y, -Z0.x * sy + Z0.z * cy);
        mat4 W = m4_from_basis(v3_scale(X, sc), v3_scale(Y, sc), v3_scale(Z, sc), v3(s * vm->track * 0.5f, r, az));
        set_model(prog, m4_mul(d->M, W));
        draw_mesh(R.vaoVeh[d->type][3], R.nveh[d->type][3]);
    }
    if (d->own && part == 0 && R.nveh[d->type][4]) {
        /* two wipers pivoting at the base of the windscreen */
        float ph = fmodf(d->wiper, 1.0f), sw = 0.5f - 0.5f * cosf(ph * TAU);
        vec3 nrm = v3_norm(v3(0, 0.78f, 0.62f)), upg = v3_norm(v3(0, 0.62f, -0.78f));
        for (int k = 0; k < 2; k++) {
            /* parked low along the base of the windscreen; sweep stays in the lower third */
            float a = 0.04f + sw * 0.55f;
            vec3 dir = v3_add(v3_scale(v3(-1, 0, 0), cosf(a)), v3_scale(upg, sinf(a)));
            vec3 X = dir, Y = nrm, Z = v3_cross(X, Y);
            mat4 W = m4_from_basis(X, Y, Z, v3(k ? 0.05f : 0.72f, 1.02f, 1.42f));
            set_model(prog, m4_mul(d->M, W));
            draw_mesh(R.vaoVeh[d->type][4], R.nveh[d->type][4]);
        }
    }
}

static float tdist[24000];
static int tdcmp(const void *a, const void *b) { float x = tdist[*(const int *)a], y = tdist[*(const int *)b]; return (x > y) - (x < y); }
static int g_tlod = -1; static float g_tmax = 300;
static void gather_trees(vec3 cam, int shadow, const plane *fr, float maxd) {
    int total = 0;
    memset(tcount, 0, sizeof tcount);
    static uint16_t tl[24000]; static uint8_t tt[24000]; static uint8_t tlod[24000]; static int tc[24000]; int n = 0;
    for (int i = 0; i < ndraw && n < 23900; i++) {
        chunk *c = DRAW[i];
        vec3 o = rel(c->cx * CHUNK, 0, c->cz * CHUNK);
        float lo[3] = { c->lo[0] + o.x, c->lo[1], c->lo[2] + o.z }, hi[3] = { c->hi[0] + o.x, c->hi[1], c->hi[2] + o.z };
        if (!box_visible(fr, lo, hi)) continue;
        for (int k = 0; k < c->ntr && n < 23900; k++) {
            tinst *t = &c->tr[k];
            float x = t->x + o.x, y = t->y, z = t->z + o.z;
            float dx = x - cam.x, dz = z - cam.z, d = sqrtf(dx * dx + dz * dz);
            if (d > maxd) continue;
            float rr = 7.5f * t->s;
            if (!sphere_in_frustum(fr, v3(x, y + 6 * t->s, z), rr)) continue;
            int lod = shadow ? 3 : d < 26 ? 0 : d < 62 ? 1 : d < 125 ? 2 : 3;
            if (g_tlod >= 0 && !shadow) lod = g_tlod;
            TI[n] = (tiv){ x, y, z, t->s, t->yaw, t->hue / 255.0f, 0, 0 }; tdist[n] = d;
            tt[n] = t->type; tlod[n] = (uint8_t)lod; n++;
            tcount[t->type][lod]++;
        }
    }
    (void)tl; (void)tc;
    if (getenv("SH_TREEDBG")) { static int fr; if (!shadow && ++fr % 120 == 60) { int c0 = 0, c1 = 0, c2 = 0, c3 = 0; for (int t = 0; t < NTT; t++) { c0 += tcount[t][0]; c1 += tcount[t][1]; c2 += tcount[t][2]; c3 += tcount[t][3]; } fprintf(stderr, "shire: trees %d near, %d mid, %d far, %d distant\n", c0, c1, c2, c3); } }
    /* counting sort into (type, lod) runs */
    static tiv S[24000]; int fill[NTT][NTREELOD];
    for (int t = 0; t < NTT; t++) for (int l = 0; l < NTREELOD; l++) { tstart[t][l] = total; fill[t][l] = total; total += tcount[t][l]; }
    /* nearest first within every run, so the depth test rejects the hidden canopies behind */
    for (int i = 0; i < n; i++) tc[i] = i;
    qsort(tc, n, sizeof(int), tdcmp);
    for (int j = 0; j < n; j++) { int i = tc[j]; S[fill[tt[i]][tlod[i]]++] = TI[i]; }
    glBindBuffer(GL_ARRAY_BUFFER, R.vboInst);
    glBufferData(GL_ARRAY_BUFFER, 32 * 24000, 0, GL_STREAM_DRAW);
    if (total) glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(tiv) * total, S);
}
static void draw_trees_part(int cards) {
    for (int t = 0; t < NTT; t++) for (int l = 0; l < NTREELOD; l++) {
        if (!tcount[t][l]) continue;
        int cut = R.ntcut[t][l], n = cards ? R.ntree[t][l] - cut : cut;
        if (n <= 0) continue;
        glBindVertexArray(R.vaoTree[t][l]); glBindBuffer(GL_ARRAY_BUFFER, R.vboInst);
        glVertexAttribPointer(5, 4, GL_FLOAT, 0, 32, (void *)(intptr_t)(tstart[t][l] * 32));
        glVertexAttribPointer(6, 4, GL_FLOAT, 0, 32, (void *)(intptr_t)(tstart[t][l] * 32 + 16));
        glDrawElementsInstanced(GL_TRIANGLES, n, GL_UNSIGNED_SHORT, (void *)(intptr_t)(cards ? cut * 2 : 0), tcount[t][l]);
        R.draws++; R.tris += n / 3 * tcount[t][l];
    }
}
/* solids back-face culled with the given program, then the two-sided leaf cards with the card program */
static void draw_trees(int prog_solid, int prog_card) {
    glUseProgram(R.P[prog_solid]); glEnable(GL_CULL_FACE);
    if (!(g_skip & 4096)) draw_trees_part(0);
    if (prog_card >= 0) {
        glUseProgram(R.P[prog_card]); glDisable(GL_CULL_FACE);
        if (!(g_skip & 2048)) draw_trees_part(1);
    }
}

static mat4 m4_ortho(float l, float r, float b, float t, float n, float f);
static mat4 m4_inverse(mat4 a);

static void build_hud(void);
static float g_fade = 1;
#define INVC() do { GLenum a0 = GL_COLOR_ATTACHMENT0; glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &a0); } while (0)

/* ---------------------------------------------------------------- red kites */
static GLuint kiteVAO, kiteVBO; static int kiteN;
static void kv(mesh *m, vec3 p, vec3 n, vec3 c) {
    V o; memset(&o, 0, sizeof o);
    o.p[0]=p.x; o.p[1]=p.y; o.p[2]=p.z; o.n[0]=n.x; o.n[1]=n.y; o.n[2]=n.z;
    o.c[0]=(uint8_t)(clampf(c.x,0,1)*255); o.c[1]=(uint8_t)(clampf(c.y,0,1)*255); o.c[2]=(uint8_t)(clampf(c.z,0,1)*255); o.c[3]=255;
    mpush(m, &o);
}
static void ktri(mesh *m, vec3 a, vec3 b, vec3 c, vec3 col) {
    vec3 n = v3_norm(v3_cross(v3_sub(b, a), v3_sub(c, a)));
    kv(m, a, n, col); kv(m, b, n, col); kv(m, c, n, col);
}
static void kpoly(mesh *m, const float *xz, int n, float sx, float y, vec3 col) {
    /* fan-triangulate a convex outline given as x,z pairs; sx mirrors to the left wing */
    for (int i = 1; i + 1 < n; i++) {
        vec3 a = v3(sx * xz[0], y, xz[1]);
        vec3 b = v3(sx * xz[2 * i], y, xz[2 * i + 1]);
        vec3 c = v3(sx * xz[2 * i + 2], y, xz[2 * i + 3]);
        if (sx < 0) ktri(m, a, c, b, col); else ktri(m, a, b, c, col);
    }
}
static void kite_build(mesh *m, float t, float phase) {
    /* Red kite planform: long wings with a clear bend at the wrist, swept outer wing,
     * splayed dark primaries, slim body, long deeply forked tail. Units are metres. */
    vec3 wing = v3(0.42f, 0.18f, 0.08f), dark = v3(0.08f, 0.035f, 0.02f);
    vec3 pale = v3(0.78f, 0.68f, 0.50f), tailc = v3(0.55f, 0.24f, 0.10f), body = v3(0.32f, 0.14f, 0.07f);
    float flap = sinf(t * 0.45f + phase) * 0.006f;
    /* inner wing, root to wrist: leading edge nearly straight, trailing edge broad */
    static const float IN[] = {
        0.08f,  0.34f,   0.62f,  0.30f,   1.18f,  0.22f,
        1.18f, -0.28f,   0.62f, -0.34f,   0.08f, -0.30f,
    };
    /* outer wing, wrist to hand, swept back so the wrist is a visible kink */
    static const float OUT[] = {
        1.12f,  0.24f,   1.62f, -0.02f,   2.05f, -0.38f,
        1.98f, -0.78f,   1.55f, -0.62f,   1.12f, -0.30f,
    };
    static const float WIN[] = {
        1.28f,  0.02f,   1.72f, -0.22f,   1.68f, -0.52f,   1.26f, -0.28f,
    };
    static const float BODY[] = {
        0.00f, 0.72f, 0.08f, 0.50f, 0.11f, 0.08f, 0.08f, -0.42f,
       -0.08f, -0.42f, -0.11f, 0.08f, -0.08f, 0.50f,
    };
    /* long tail, deep fork: outer tips far back, notch cut well forward */
    static const float TAIL[] = {
       -0.10f, -0.36f,  0.10f, -0.36f,  0.22f, -1.15f,  0.48f, -2.15f,
        0.00f, -1.05f,
       -0.48f, -2.15f, -0.22f, -1.15f,
    };
    for (int s = -1; s <= 1; s += 2) {
        float sx = (float)s;
        kpoly(m, IN, 6, sx, 0.02f + flap, wing);
        kpoly(m, OUT, 6, sx, 0.02f + flap, wing);
        kpoly(m, WIN, 4, sx, 0.024f, pale);
        /* five separated primary fingers */
        static const float F[5][4] = {
            {1.92f, -0.36f, 2.55f, -0.42f},
            {1.96f, -0.48f, 2.62f, -0.68f},
            {1.94f, -0.60f, 2.46f, -0.96f},
            {1.86f, -0.70f, 2.18f, -1.18f},
            {1.74f, -0.76f, 1.86f, -1.32f},
        };
        for (int f = 0; f < 5; f++) {
            float bx = F[f][0], bz = F[f][1], tx = F[f][2], tz = F[f][3];
            float dx = tx - bx, dz = tz - bz, l = sqrtf(dx * dx + dz * dz);
            float hw = 0.070f;
            float nx = -dz / l * hw, nz = dx / l * hw;
            vec3 a = v3(sx * (bx + nx), 0.026f, bz + nz), b = v3(sx * (bx - nx), 0.026f, bz - nz), c = v3(sx * tx, 0.026f, tz);
            if (sx < 0) ktri(m, a, c, b, dark); else ktri(m, a, b, c, dark);
        }
        {
            static const float HAND[] = { 1.78f, -0.32f, 2.06f, -0.40f, 2.00f, -0.80f, 1.70f, -0.72f };
            kpoly(m, HAND, 4, sx, 0.025f, dark);
        }
    }
    kpoly(m, TAIL, 7, 1.f, 0.012f, tailc);
    kpoly(m, BODY, 7, 1.f, 0.035f, body);
}
static void draw_kites(void) {
    if (getenv("SH_NOKITE")) return;
    int force = getenv("SH_KITE") != 0;
    vec3 sd = sun_dir_at(G.tod);
    if (!force && (sd.y < 0.05f || G.rain > 0.35f)) return;
    static mesh km;
    km.n = 0;
    if (!kiteVAO) { glGenVertexArrays(1, &kiteVAO); glGenBuffers(1, &kiteVBO); }

    /* world-space thermals on a 320 m grid: natural circling independent of the car's yaw */
    int drawn = 0;
    int ci0 = ifloor(G.px / 320.0), cj0 = ifloor(G.pz / 320.0);
    for (int dj = -1; dj <= 1; dj++) for (int di = -1; di <= 1; di++) {
        int ci = ci0 + di, cj = cj0 + dj;
        uint32_t kh = ihash(ci, cj, 777);
        int is_here = (di == 0 && dj == 0);
        if (!force && (kh % 22) != 0) continue;   /* occasional: about one 320 m cell in twenty-two */
        if (force && !is_here) continue;

        double tx = (ci + 0.25 + 0.5 * ((kh & 255) / 255.0)) * 320.0;
        double tz = (cj + 0.25 + 0.5 * (((kh >> 8) & 255) / 255.0)) * 320.0;
        if (force && is_here) {
            /* fixed world-space field thermal near scene 1's open field, independent of car yaw */
            tx = 560.0; tz = 900.0;   /* ahead of scene 1, far enough that a 90 m bird sits in the chase-camera sky */
        }
        double dtx = tx - G.px, dtz = tz - G.pz;
        if (dtx * dtx + dtz * dtz > 720.0 * 720.0) continue;   /* high birds stay visible when far ahead */

        int two = ((kh >> 16) & 1) != 0;
        if (force && getenv("SH_KITE2")) two = 1;
        int nk = two ? 2 : 1;
        if (drawn >= 2) break;
        if (drawn + nk > 2) nk = 2 - drawn;
        drawn += nk;
        float dir = (kh & 512) ? 1.0f : -1.0f;
        float base_y = terrain_nat(tx, tz) + (force ? 78.0f : 62.0f + ((kh >> 18) & 15) * 5.6f);   /* 62..146 m */

        for (int k = 0; k < nk; k++) {
            float rad = 38.0f + ((kh >> 22) & 7) * 3.0f + k * 11.0f;
            float w = (0.14f + ((kh >> 25) & 7) * 0.014f) * dir;
            float ang = (force ? 1.15f : ((kh & 1023) / 1023.0f) * TAU) + G.t * w + k * 2.5f;
            double cx = tx + cosf(ang) * rad;
            double cz = tz + sinf(ang) * rad;
            float cy = base_y + k * 7.0f + 3.0f * sinf(G.t * 0.11f + k * 1.9f);

            /* true flight tangent heading + banking roll into the turn */
            float vx = -sinf(ang) * dir, vz = cosf(ang) * dir;
            float heading = atan2f(vx, vz);
            float bank = -0.22f * dir + 0.03f * sinf(G.t * 0.3f + k);
            float scale = 6.4f;

            mesh tmp; memset(&tmp, 0, sizeof tmp);
            kite_build(&tmp, G.t, k * 1.7f + (kh & 15));
            float cb = cosf(bank), sb = sinf(bank);
            float c = cosf(heading), sn = sinf(heading);
            vec3 org = rel(cx, cy, cz);
            /* Face the planform toward the camera so a high bird reads as a kite
             * silhouette from the chase view, and stays a planform when seen from below. */
            vec3 tocam = v3_norm(v3_sub(G.cam, org));
            vec3 fwd = v3(vx, 0.0f, vz);
            float fd = fwd.x * tocam.x + fwd.y * tocam.y + fwd.z * tocam.z;
            vec3 ff = v3_norm(v3_sub(fwd, v3_scale(tocam, fd)));
            if (v3_dot(ff, ff) < 0.01f) ff = fwd;
            vec3 rr = v3_norm(v3_cross(tocam, ff));
            for (int i = 0; i < tmp.n; i++) {
                V v = tmp.v[i];
                float lx = v.p[0] * scale, ly = v.p[1] * scale, lz = v.p[2] * scale;
                float rx = lx * cb - ly * sb;
                float ry = lx * sb + ly * cb;
                v.p[0] = org.x + rx * rr.x + ry * tocam.x + lz * ff.x;
                v.p[1] = org.y + rx * rr.y + ry * tocam.y + lz * ff.y;
                v.p[2] = org.z + rx * rr.z + ry * tocam.z + lz * ff.z;
                float nx = v.n[0] * cb - v.n[1] * sb;
                float ny = v.n[0] * sb + v.n[1] * cb;
                float nz = v.n[2];
                v.n[0] = nx * rr.x + ny * tocam.x + nz * ff.x;
                v.n[1] = nx * rr.y + ny * tocam.y + nz * ff.y;
                v.n[2] = nx * rr.z + ny * tocam.z + nz * ff.z;
                mpush(&km, &v);
            }
            free(tmp.v);
        }
    }
    kiteN = km.n;
    if (!kiteN) return;
    glUseProgram(R.P[P_WORLD]);
    glUniform4f(R.U[P_WORLD].paint, 0, 0, 0, 0);
    set_model(P_WORLD, m4_identity());
    glDisable(GL_CULL_FACE);
    glBindVertexArray(kiteVAO); glBindBuffer(GL_ARRAY_BUFFER, kiteVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(V) * kiteN, km.v, GL_STREAM_DRAW);
    vattr_world();
    glDrawArrays(GL_TRIANGLES, 0, kiteN); R.draws++; R.tris += kiteN / 3;
    glEnable(GL_CULL_FACE);
}

static void render_frame(float aspect) {
    R.tris = R.draws = 0;
    light_for_hour();
    int iw = (int)(R.iw * g_rscale + 0.5f) & ~1, ih = (int)(R.ih * g_rscale + 0.5f) & ~1;
    float rsx = (float)iw / R.iw;
    /* camera */
    vec3 cam = G.cam, look = G.look;
    float nearp = G.cam_mode == CAM_COCKPIT ? 0.05f : G.cam_mode == CAM_BONNET ? 0.08f : 0.2f;
    mat4 proj = m4_perspective(G.fov * PI / 180, aspect, nearp, 4200);
    vec3 cameraUp = v3(0, 1, 0);
    if (G.cam_mode == CAM_COCKPIT || G.cam_mode == CAM_BONNET) {
        mat4 vm = veh_matrix(v3(0, 0, 0), G.yaw, G.pitch, G.roll);
        cameraUp = v3(vm.m[4], vm.m[5], vm.m[6]);
    }
    mat4 view = m4_look_at(cam, look, cameraUp);
    R.vp = m4_mul(proj, view); m4_frustum(&R.vp, R.fr);
    mat4 ivp = m4_inverse(R.vp);
    /* shadow map: an orthographic box around the view, snapped to texels so it does not shimmer */
    vec3 fwd = v3_norm(v3_sub(look, cam));
    vec3 sc = v3_add(cam, v3_scale(v3(fwd.x, 0, fwd.z), 35));
    float half = 62;
    vec3 Ls = L.sun;
    mat4 sview = m4_look_at(v3_add(sc, v3_scale(Ls, 200)), sc, fabsf(Ls.y) > 0.99f ? v3(0, 0, 1) : v3(0, 1, 0));
    {
        vec4 o = m4_xform(&sview, v3(0, 0, 0)); float tex = half * 2 / SHADOW_N;
        float ox = o.x - floorf(o.x / tex) * tex, oy = o.y - floorf(o.y / tex) * tex;
        sview.m[12] -= ox; sview.m[13] -= oy;
    }
    mat4 sproj = m4_ortho(-half, half, -half, half, 20, 420);
    R.smat = m4_mul(sproj, sview);
    int do_shadow = L.sh > 0.02f && !(g_skip & 1);
    /* frame constants */
    frame_ubo u; memset(&u, 0, sizeof u);
    memcpy(u.vp, R.vp.m, 64); memcpy(u.ivp, ivp.m, 64);
    u.cam[0] = cam.x; u.cam[1] = cam.y; u.cam[2] = cam.z; u.cam[3] = fmodf(G.t, 600.0f);
    u.sun[0] = L.sun.x; u.sun[1] = L.sun.y; u.sun[2] = L.sun.z; u.sun[3] = L.day;
    u.sunc[0] = L.sunc.x; u.sunc[1] = L.sunc.y; u.sunc[2] = L.sunc.z; u.sunc[3] = do_shadow ? L.sh : 0;
    u.sky[0] = L.sky.x; u.sky[1] = L.sky.y; u.sky[2] = L.sky.z; u.sky[3] = G.cloud;
    u.hor[0] = L.hor.x; u.hor[1] = L.hor.y; u.hor[2] = L.hor.z; u.hor[3] = L.dens;
    u.fog[0] = L.fog.x; u.fog[1] = L.fog.y; u.fog[2] = L.fog.z; u.fog[3] = L.fall;
    u.wx[0] = G.cloud; u.wx[1] = G.rain; u.wx[2] = G.wet; u.wx[3] = G.wind;
    u.misc[0] = L.night; u.misc[1] = L.hl; u.misc[2] = G.tod; u.misc[3] = G.flash;
    {   /* headlights from the front of the car, dipped a touch */
        vec3 f = v3(sinf(G.yaw) * cosf(G.pitch), sinf(G.pitch) - 0.045f, cosf(G.yaw) * cosf(G.pitch));
        vec3 p = rel(G.px + sinf(G.yaw) * 2.3f, G.py + 0.75f, G.pz + cosf(G.yaw) * 2.3f);
        u.hl[0] = p.x; u.hl[1] = p.y; u.hl[2] = p.z; u.hl[3] = fmaxf(L.hl, G.hl_flash > 0 ? 1.0f : 0.0f);
        f = v3_norm(f); u.hd[0] = f.x; u.hd[1] = f.y; u.hd[2] = f.z; u.hd[3] = 0;
    }
    u.org[0] = (float)ROX; u.org[1] = (float)ROZ; { uint32_t s = WSEED; memcpy(&u.org[2], &s, 4); } u.org[3] = getenv("SH_DBG") ? 1 : 0;
    u.res[0] = rsx; u.res[1] = (float)R.iw; u.res[2] = (float)R.ih; u.res[3] = aspect;
    u.sund[0] = L.sund.x; u.sund[1] = L.sund.y; u.sund[2] = L.sund.z; u.sund[3] = smoothstepf(-0.05f, 0.02f, L.sund.y);
    u.moon[0] = L.moon.x; u.moon[1] = L.moon.y; u.moon[2] = L.moon.z; u.moon[3] = L.moonb;
    memcpy(u.shadow, R.smat.m, 64);
    glBindBuffer(GL_UNIFORM_BUFFER, R.ubo); glBufferData(GL_UNIFORM_BUFFER, sizeof u, 0, GL_DYNAMIC_DRAW); glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof u, &u);
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, R.ubo);
    gather_vehicles();

    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D_ARRAY, R.texAlb);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D_ARRAY, R.texDet);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, R.noiseTex);
    glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, 0);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE); glCullFace(GL_BACK);
    mgs_gl_mark(0);
    /* ---- shadow pass ---- */
    glBindFramebuffer(GL_FRAMEBUFFER, R.fboShadow); glViewport(0, 0, SHADOW_N, SHADOW_N);
    glClear(GL_DEPTH_BUFFER_BIT);
    if (do_shadow) {
        plane sfr[6]; m4_frustum(&R.smat, sfr);
        glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(1.5f, 2.0f); glDisable(GL_CULL_FACE);
        glUseProgram(R.P[P_SHADOW]); glUniformMatrix4fv(R.U[P_SHADOW].sm, 1, 0, R.smat.m);
        for (int i = 0; i < ndraw; i++) {
            chunk *c = DRAW[i]; vec3 o = rel(c->cx * CHUNK, 0, c->cz * CHUNK);
            float dx = o.x + 32 - sc.x, dz = o.z + 32 - sc.z;
            if (dx * dx + dz * dz > 125.0f * 125.0f) continue;
            float lo[3] = { c->lo[0] + o.x, c->lo[1], c->lo[2] + o.z }, hi[3] = { c->hi[0] + o.x, c->hi[1], c->hi[2] + o.z };
            if (!box_visible(sfr, lo, hi) || !c->n[0]) continue;
            set_model(P_SHADOW, m4_translate(o));
            glBindVertexArray(c->vao[1]); glDrawArrays(GL_TRIANGLES, 0, c->n[0]); R.draws++;
        }
        for (int k = 0; k < nvd; k++) { vec3 p = v3(VD[k].M.m[12], VD[k].M.m[13], VD[k].M.m[14]); if (v3_len(v3_sub(p, sc)) < 105) draw_vehicle(&VD[k], P_SHADOW, 2); }
        gather_trees(sc, 1, sfr, 105);
        glUseProgram(R.P[P_SHADOWT]); glUniformMatrix4fv(R.U[P_SHADOWT].sm, 1, 0, R.smat.m);
        draw_trees(P_SHADOWT, -1);
        glDisable(GL_POLYGON_OFFSET_FILL); glEnable(GL_CULL_FACE);
    }
    glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, R.shadowTex);
    mgs_gl_mark(1);
    /* ---- scene ---- */
    glBindFramebuffer(GL_FRAMEBUFFER, R.fboScene); glViewport(0, 0, iw, ih);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);   /* full clear: the tiler need not load last frame */
    glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE);
    /* vehicles first: they cover the most screen when close */
    glUseProgram(R.P[P_WORLD]);
    for (int k = 0; k < nvd && !(g_skip & 16); k++) {
        vec3 p = v3(VD[k].M.m[12], VD[k].M.m[13], VD[k].M.m[14]);
        if (!sphere_in_frustum(R.fr, v3_add(p, v3(0, 1, 0)), 4)) continue;
        int inside = VD[k].own && G.cam_mode == CAM_COCKPIT;
        glUniform4f(R.U[P_WORLD].mode, 0, 0, inside ? 1 : 0, 0);
        draw_vehicle(&VD[k], P_WORLD, 0);
    }
    glUniform4f(R.U[P_WORLD].mode, 0, 0, 0, 0);
    glUniform4f(R.U[P_WORLD].paint, 0, 0, 0, 0);
    float zero[4] = { 0 }, wl[4] = { 0, 0, 0, 0 }; glUniform4fv(R.U[P_WORLD].lampA, 1, zero); glUniform4fv(R.U[P_WORLD].lampB, 1, wl);
    /* the countryside, nearest first */
    static chunk *vis[(2 * RING1 + 1) * (2 * RING1 + 1)]; static float vd[(2 * RING1 + 1) * (2 * RING1 + 1)]; int nv = 0;
    for (int i = 0; i < ndraw; i++) {
        chunk *c = DRAW[i]; vec3 o = rel(c->cx * CHUNK, 0, c->cz * CHUNK);
        float lo[3] = { c->lo[0] + o.x, c->lo[1], c->lo[2] + o.z }, hi[3] = { c->hi[0] + o.x, c->hi[1], c->hi[2] + o.z };
        if (!box_visible(R.fr, lo, hi)) continue;
        float dx = o.x + 32 - cam.x, dz = o.z + 32 - cam.z; float d = dx * dx + dz * dz;
        int j = nv++; while (j > 0 && vd[j - 1] > d) { vis[j] = vis[j - 1]; vd[j] = vd[j - 1]; j--; } vis[j] = c; vd[j] = d;
    }
    if (!(g_skip & 8)) for (int i = 0; i < nv; i++) { chunk *c = vis[i]; if (c->n[0]) { set_model(P_WORLD, m4_translate(rel(c->cx * CHUNK, 0, c->cz * CHUNK))); glBindVertexArray(c->vao[1]); glDrawArrays(GL_TRIANGLES, 0, c->n[0]); R.draws++; R.tris += c->n[0] / 3; } }
    /* trees */
    glDisable(GL_CULL_FACE);
    if (!(g_skip & 2)) { gather_trees(cam, 0, R.fr, g_tmax); draw_trees(P_TREE, P_TREECARD); }
    draw_kites();
    mgs_gl_mark(3);
    /* leaf cards on hedges */
    glUseProgram(R.P[P_CARD]);
    if (!(g_skip & 128)) for (int i = 0; i < nv; i++) { chunk *c = vis[i]; if (c->n[3] && vd[i] < 130.0f * 130.0f) { set_model(P_CARD, m4_translate(rel(c->cx * CHUNK, 0, c->cz * CHUNK))); glBindVertexArray(c->vao[1]); glDrawArrays(GL_TRIANGLES, c->n[0] + c->n[1] + c->n[2], c->n[3]); R.draws++; R.tris += c->n[3] / 3; } }
    glEnable(GL_CULL_FACE);
    /* roads */
    glUseProgram(R.P[P_ROAD]);
    glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1, -2);
    if (!(g_skip & 32)) for (int i = 0; i < nv; i++) { chunk *c = vis[i]; if (c->n[1]) { set_model(P_ROAD, m4_translate(rel(c->cx * CHUNK, 0, c->cz * CHUNK))); glBindVertexArray(c->vao[1]); glDrawArrays(GL_TRIANGLES, c->n[0], c->n[1]); R.draws++; R.tris += c->n[1] / 3; } }
    glDisable(GL_POLYGON_OFFSET_FILL);
    /* terrain */
    glUseProgram(R.P[P_TERRAIN]); glUniform4f(R.U[P_TERRAIN].far, 0, 0, 0, 0);
    if (!(g_skip & 4)) for (int i = 0; i < nv; i++) { chunk *c = vis[i]; vec3 o = rel(c->cx * CHUNK, 0, c->cz * CHUNK); glUniform4f(R.U[P_TERRAIN].off, o.x, 0, o.z, 0); glBindVertexArray(c->vao[0]); glDrawElements(GL_TRIANGLES, c->n[4], GL_UNSIGNED_INT, 0); R.draws++; R.tris += c->n[4] / 3; }
    mgs_gl_mark(6);
    /* water */
    glUseProgram(R.P[P_WATER]); glDisable(GL_CULL_FACE);   /* water sheets are single-sided, wound either way */
    if (!(g_skip & 1024)) for (int i = 0; i < nv; i++) { chunk *c = vis[i]; if (c->n[2]) { set_model(P_WATER, m4_translate(rel(c->cx * CHUNK, 0, c->cz * CHUNK))); glBindVertexArray(c->vao[1]); glDrawArrays(GL_TRIANGLES, c->n[0] + c->n[1], c->n[2]); R.draws++; } }
    glEnable(GL_CULL_FACE);
    /* the far hills: sunk out of sight wherever the chunk rings already cover the ground */
    if (R.far_ok && !(g_skip & 64)) {
        glUseProgram(R.P[P_TERRAIN]);
        {   /* hole: the square of chunks one ring inside the outermost, which are always resident */
            vec3 h0 = rel((double)(c_ccx - (RING1 - 1)) * CHUNK, 0, (double)(c_ccz - (RING1 - 1)) * CHUNK);
            glUniform4f(R.U[P_TERRAIN].far, 1, h0.x, h0.z, (float)((2 * (RING1 - 1) + 1) * CHUNK));
        }
        vec3 o = rel(R.fx0, 0, R.fz0);
        glUniform4f(R.U[P_TERRAIN].off, o.x, 0, o.z, -0.6f);
        glBindVertexArray(R.vaoFar); glDrawElements(GL_TRIANGLES, R.nifar, GL_UNSIGNED_INT, 0); R.draws++; R.tris += R.nifar / 3;
    }
    /* the sky last of the opaque things, so it is shaded only where it shows */
    if (!(g_skip & 256)) { glDepthMask(GL_FALSE); glDisable(GL_CULL_FACE); glUseProgram(R.P[P_SKY]); quad(); glDepthMask(GL_TRUE); glEnable(GL_CULL_FACE); }
    mgs_gl_mark(7);
    /* rain */
    if (G.rain > 0.03f) {
        glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
        glUseProgram(R.P[P_RAIN]);
        int n = (int)(G.rain * 6000) + 300;
        glUniform4f(R.U[P_RAIN].rain, (float)n, 30, 0.45f + G.rain * 0.3f, 0.10f + 0.12f * G.rain);
        glBindVertexArray(R.vaoEmpty); glDrawArrays(GL_LINES, 0, n * 2); R.draws++;
        glDepthMask(GL_TRUE); glDisable(GL_BLEND);
    }
    /* glass last */
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
    glUseProgram(R.P[P_GLASS]);
    for (int k = 0; k < nvd; k++) {
        vec3 p = v3(VD[k].M.m[12], VD[k].M.m[13], VD[k].M.m[14]);
        if (!sphere_in_frustum(R.fr, v3_add(p, v3(0, 1, 0)), 4)) continue;
        int inside = VD[k].own && (G.cam_mode == CAM_COCKPIT);
        glUniform4f(R.U[P_GLASS].mode, 0, inside ? 0.22f : 1.0f, 0, 0);
        if (inside) glDisable(GL_CULL_FACE);
        draw_vehicle(&VD[k], P_GLASS, 1);
        glEnable(GL_CULL_FACE);
    }
    glDepthMask(GL_TRUE); glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
    { GLenum dz = GL_DEPTH_ATTACHMENT; glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &dz); }   /* depth is never stored */
    mgs_gl_mark(2);
    /* ---- bloom ---- */
    if (!(g_skip & 512)) {
    glViewport(0, 0, R.bw, R.bh);
    glBindFramebuffer(GL_FRAMEBUFFER, R.fb1); INVC(); glUseProgram(R.P[P_BRIGHT]);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, R.sceneTex); quad();
    glUseProgram(R.P[P_BLUR]);
    glBindFramebuffer(GL_FRAMEBUFFER, R.fb2); INVC(); glUniform2f(R.U[P_BLUR].dir, 1, 0); glBindTexture(GL_TEXTURE_2D, R.b1); quad();
    glBindFramebuffer(GL_FRAMEBUFFER, R.fb1); INVC(); glUniform2f(R.U[P_BLUR].dir, 0, 1); glBindTexture(GL_TEXTURE_2D, R.b2); quad();
    glViewport(0, 0, R.cw, R.ch);
    glBindFramebuffer(GL_FRAMEBUFFER, R.fc1); INVC(); glUniform2f(R.U[P_BLUR].dir, 2, 0); glBindTexture(GL_TEXTURE_2D, R.b1); quad();
    glBindFramebuffer(GL_FRAMEBUFFER, R.fc2); INVC(); glUniform2f(R.U[P_BLUR].dir, 0, 2); glBindTexture(GL_TEXTURE_2D, R.c1); quad();
    }
    mgs_gl_mark(4);
    /* ---- final ---- */
    glBindFramebuffer(GL_FRAMEBUFFER, R.fboLdr); glViewport(0, 0, R.iw, R.ih); INVC();
    glUseProgram(R.P[P_FINAL]);
    int screen = G.cam_mode == CAM_COCKPIT || G.cam_mode == CAM_BONNET;
    float drops = G.rain > 0.03f ? (screen ? 0.35f + G.rain * 0.5f : (G.cam_mode == CAM_ROADSIDE ? 0 : 0.12f * G.rain)) : 0;
    float wa = sinf(fmodf(G.wiper_ph, 1.0f) * TAU - PI * 0.5f);
    glUniform4f(R.U[P_FINAL].post, g_exposure * L.expo, 0.55f, drops, wa);
    glUniform4f(R.U[P_FINAL].post2, g_fade, screen && G.wiper_ph > 0 ? 1.0f : 0.0f, 0.55f, 0);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, R.sceneTex);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, R.b1);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, R.c2);
    quad();
    if (!g_nohud) {
        build_hud();
        if (nhv) {
            glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glUseProgram(R.P[P_HUD]); glUniform2f(R.U[P_HUD].screen, (float)R.iw, (float)R.ih);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, R.texFont);
            glBindVertexArray(R.vaoHud); glBindBuffer(GL_ARRAY_BUFFER, R.vboHud);
            glBufferData(GL_ARRAY_BUFFER, sizeof(hv) * nhv, HV, GL_STREAM_DRAW);
            glDrawArrays(GL_TRIANGLES, 0, nhv); R.draws++;
            glDisable(GL_BLEND);
        }
    }
    mgs_gl_mark(5);
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(0);
}

/* ---------------------------------------------------------------- HUD */
static void build_hud(void) {
    nhv = 0;
    float W = R.iw, H = R.ih, u = H / 720.0f;
    if (G.title > 0) {
        float a = clampf(G.title / 1.5f, 0, 1) * clampf((9.5f - G.title) / 1.2f, 0, 1);
        text(W * 0.5f, H * 0.34f, 120 * u, "The Shire", (vec4){ 1, 0.97f, 0.9f, a }, 1, 0);
        text(W * 0.5f, H * 0.34f + 48 * u, 26 * u, "a drive through the English countryside, going nowhere in particular", (vec4){ 0.95f, 0.93f, 0.86f, a * 0.9f }, 1, 1);
        text(W * 0.5f, H * 0.34f + 92 * u, 19 * u, "RT drive   LT brake / reverse   A Sunday drive (autopilot)   Y camera   RB weather   D-pad time of day", (vec4){ 0.9f, 0.9f, 0.85f, a * 0.75f }, 1, 1);
    }
    if (!G.hud) return;
    vec4 soft = { 1, 0.98f, 0.92f, 0.85f };
    /* bottom left: speed, the hour and the sky */
    char b[96];
    snprintf(b, sizeof b, "%d mph%s", (int)(fabsf(G.speed) * 2.237f + 0.5f), G.rev_gear ? "  R" : "");
    text(34 * u, H - 64 * u, 34 * u, b, soft, 0, 0);
    int hh = (int)G.tod, mm = (int)((G.tod - hh) * 60);
    snprintf(b, sizeof b, "%02d:%02d   %s%s", hh, mm, WX_NAME[G.wx], G.autopilot ? "   Sunday drive" : "");
    text(34 * u, H - 30 * u, 20 * u, b, (vec4){ 1, 0.98f, 0.92f, 0.7f }, 0, 1);
    /* signposts and village names */
    if (G.cap_t > 0) {
        float a = clampf(G.cap_t / 1.2f, 0, 1) * clampf((7 - G.cap_t) / 0.8f, 0, 1);
        text(W * 0.5f, 86 * u, 40 * u, G.cap, (vec4){ 1, 0.98f, 0.92f, a }, 1, 0);
        if (G.cap2[0]) text(W * 0.5f, 120 * u, 20 * u, G.cap2, (vec4){ 1, 0.97f, 0.9f, a * 0.85f }, 1, 1);
    }
    if (G.hint_t > 0) {
        float a = clampf(G.hint_t / 0.5f, 0, 1);
        float tw = text_w(G.hint, 22 * u, 1);
        hrect(W * 0.5f - tw * 0.5f - 16 * u, H - 104 * u, tw + 32 * u, 38 * u, (vec4){ 0, 0, 0, 0.35f * a });
        text(W * 0.5f, H - 78 * u, 22 * u, G.hint, (vec4){ 1, 0.98f, 0.92f, a }, 1, 1);
    }
    if (G.mute_t > 0) text(W - 30 * u, 44 * u, 20 * u, mgs_audio_muted() ? "sound off" : "sound on", (vec4){ 1, 1, 1, clampf(G.mute_t, 0, 1) * 0.8f }, 2, 1);
}
