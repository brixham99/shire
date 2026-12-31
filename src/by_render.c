/* by_render.c - GPU side: programs, the baked texture layers and font, render targets and the shadow map, the
 * streamed chunk rings (built on worker threads, uploaded a few per frame), tree instancing, the far terrain ring
 * that carries the patchwork to the horizon, vehicle meshes, and HUD helpers. */
#include "by_shaders.h"

typedef struct {
    float vp[16], ivp[16];
    float cam[4], sun[4], sunc[4], sky[4], hor[4], fog[4], wx[4], misc[4], hl[4], hd[4], org[4], res[4], sund[4], moon[4];
    float shadow[16];
} frame_ubo;

typedef struct { float x, y, u, v, r, g, b, a; } hv;
#define MAXHV 16000
static hv HV[MAXHV]; static int nhv;
typedef struct { int16_t x, y, w, h, xo, yo, adv4; } glyph;
static glyph GLY[190]; static int font_px = 60, font_asc = 48;

enum { P_TERRAIN, P_WORLD, P_TREE, P_GLASS, P_ROAD, P_WATER, P_SKY, P_SHADOW, P_SHADOWT, P_RAIN, P_BRIGHT, P_BLUR, P_FINAL, P_HUD, P_CARD, P_TREECARD, NPROG };
typedef struct { GLint model, off, far, paint, lampA, lampB, mode, sm, rain, dir, post, post2, screen; } ulocs;
static int SHADOW_N = 1024;
static struct {
    int iw, ih;
    GLuint P[NPROG]; ulocs U[NPROG];
    GLuint ubo;
    GLuint ibo32, ibo16, ibo_far; int ni32, ni16, nifar;
    GLuint vaoHud, vboHud, vaoEmpty, vboInst;
    GLuint vaoVeh[NVT][5], vboVeh[NVT][5]; int nveh[NVT][5];
    GLuint vaoTree[NTT][NTREELOD], vboTree[NTT][NTREELOD]; int ntree[NTT][NTREELOD], ntcut[NTT][NTREELOD];
    GLuint vaoFar, vboFar; double fx0, fz0; int far_ok;
    GLuint texAlb, texDet, texFont, noiseTex;
    GLuint sceneTex, depthTex, fboScene, ldrTex, fboLdr;
    GLuint shadowTex, fboShadow; mat4 smat;
    GLuint b1, b2, c1, c2, fb1, fb2, fc1, fc2; int bw, bh, cw, ch;
    mat4 vp, view, proj; plane fr[6];
    int tris, draws, uploads;
} R;
static float g_rscale = 1.0f;

static GLuint mkprog(const char *name, const char *defs, const char *vs, const char *fs) {
    const char *v[5], *f[5];
    static const char *ver = "#version 310 es\n", *fver = "#version 310 es\n#define FRAG\n";
    v[0] = ver; v[1] = defs; v[2] = S_common_glsl; v[3] = vs; v[4] = 0;
    f[0] = fver; f[1] = defs; f[2] = S_common_glsl; f[3] = fs; f[4] = 0;
    GLuint p = mgs_gl_program(name, v, f);
    glUseProgram(p);
    const char *sn[] = { "tAlb", "tDet", "tNoise", "tShadow" };
    for (int i = 0; i < 4; i++) { GLint l = glGetUniformLocation(p, sn[i]); if (l >= 0) glUniform1i(l, i); }
    const char *pn[] = { "tSrc", "tScene", "tFont" };
    for (int i = 0; i < 3; i++) { GLint l = glGetUniformLocation(p, pn[i]); if (l >= 0) glUniform1i(l, 0); }
    GLint l = glGetUniformLocation(p, "tB1"); if (l >= 0) glUniform1i(l, 1);
    l = glGetUniformLocation(p, "tB2"); if (l >= 0) glUniform1i(l, 2);
    return p;
}
static void getlocs(int i) {
    GLuint p = R.P[i]; ulocs *u = &R.U[i];
    u->model = glGetUniformLocation(p, "uModel"); u->off = glGetUniformLocation(p, "uOff"); u->far = glGetUniformLocation(p, "uFar");
    u->paint = glGetUniformLocation(p, "uPaint"); u->lampA = glGetUniformLocation(p, "uLampA"); u->lampB = glGetUniformLocation(p, "uLampB");
    u->mode = glGetUniformLocation(p, "uMode"); u->sm = glGetUniformLocation(p, "uSM"); u->rain = glGetUniformLocation(p, "uRain");
    u->dir = glGetUniformLocation(p, "uDir"); u->post = glGetUniformLocation(p, "uPost"); u->post2 = glGetUniformLocation(p, "uPost2");
    u->screen = glGetUniformLocation(p, "uScreen");
}
static GLuint tex2d(GLenum ifmt, int w, int h, GLenum fmt, GLenum type, GLenum filt, const void *data) {
    GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, ifmt, w, h, 0, fmt, type, data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filt); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filt == GL_LINEAR_MIPMAP_LINEAR ? GL_LINEAR : filt);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}
static GLuint mkfbo(GLuint color, GLuint depth) {
    GLuint f; glGenFramebuffers(1, &f); glBindFramebuffer(GL_FRAMEBUFFER, f);
    if (color) glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
    if (depth) glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth, 0);
    if (!color) { GLenum none = GL_NONE; glDrawBuffers(1, &none); glReadBuffer(GL_NONE); }
    GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (st != GL_FRAMEBUFFER_COMPLETE) { fprintf(stderr, "shire: framebuffer incomplete 0x%x\n", st); exit(1); }
    return f;
}
static void vattr_world(void) {
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, 0, sizeof(V), (void *)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, 0, sizeof(V), (void *)12);
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, 0, sizeof(V), (void *)24);
    glEnableVertexAttribArray(3); glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, 1, sizeof(V), (void *)32);
    glEnableVertexAttribArray(4); glVertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, 0, sizeof(V), (void *)36);
}
static void vattr_terrain(void) {
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, 0, sizeof(TV), (void *)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 4, GL_BYTE, 1, sizeof(TV), (void *)12);
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, 1, sizeof(TV), (void *)16);
}

static unsigned char *load_file(const char *path, long *len) {
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); *len = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *b = malloc(*len); if (fread(b, 1, *len, f) != (size_t)*len) { free(b); fclose(f); return 0; }
    fclose(f); return b;
}
static char g_asset_dir[512] = "assets";
static int load_textures(void) {
    char p[600]; long len; snprintf(p, sizeof p, "%s/shire.pak", g_asset_dir);
    unsigned char *b = load_file(p, &len);
    if (!b || memcmp(b, "HRPK", 4)) { fprintf(stderr, "shire: cannot read %s\n", p); return -1; }
    uint32_t hdr[5]; memcpy(hdr, b + 4, 20);
    int W = hdr[1], H = hdr[2], L = hdr[3]; uLongf raw = hdr[4];
    if (L != L_COUNT) { fprintf(stderr, "shire: pak has %d layers, expected %d\n", L, L_COUNT); return -1; }
    unsigned char *u = malloc(raw);
    if (uncompress(u, &raw, b + 24, len - 24) != Z_OK) { fprintf(stderr, "shire: bad pak data\n"); return -1; }
    free(b);
    float aniso = 0; int has_aniso = strstr((const char *)glGetString(GL_EXTENSIONS), "GL_EXT_texture_filter_anisotropic") != 0;
    if (has_aniso) glGetFloatv(0x84FF, &aniso);
    GLuint t[2]; glGenTextures(2, t);
    for (int k = 0; k < 2; k++) {
        glBindTexture(GL_TEXTURE_2D_ARRAY, t[k]);
        int levels = 1; for (int s = W; s > 1; s >>= 1) levels++;
        glTexStorage3D(GL_TEXTURE_2D_ARRAY, levels, GL_RGBA8, W, H, L);
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, 0, W, H, L, GL_RGBA, GL_UNSIGNED_BYTE, u + (size_t)k * W * H * 4 * L);
        glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
        if (has_aniso) glTexParameterf(GL_TEXTURE_2D_ARRAY, 0x84FE, fminf(4.0f, aniso));
    }
    R.texAlb = t[0]; R.texDet = t[1];
    free(u);
    printf("shire: %d texture layers %dx%d (albedo + detail)\n", L, W, H);
    snprintf(p, sizeof p, "%s/font.bin", g_asset_dir);
    b = load_file(p, &len);
    if (!b || memcmp(b, "HRFT", 4)) { fprintf(stderr, "shire: cannot read %s\n", p); return -1; }
    int32_t fh[5]; memcpy(fh, b + 4, 20);
    font_px = fh[2]; font_asc = fh[3]; int ng = fh[4] < 190 ? fh[4] : 190;
    memcpy(GLY, b + 24, sizeof(glyph) * ng);
    R.texFont = tex2d(GL_R8, fh[0], fh[1], GL_RED, GL_UNSIGNED_BYTE, GL_LINEAR_MIPMAP_LINEAR, b + 24 + sizeof(glyph) * fh[4]);
    glGenerateMipmap(GL_TEXTURE_2D);
    free(b);
    return 0;
}

/* ---------------------------------------------------------------- chunk streaming */
#define MAXC 520
#define RING0 2      /* full-detail chunks within this many chunks (Chebyshev) of the camera's */
#define RING1 6      /* distance versions out to here */
static chunk CH[MAXC];
static pthread_mutex_t cmu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t ccv = PTHREAD_COND_INITIALIZER;
static int c_ccx, c_ccz, c_quit, c_queued;
static int cheb(int ax, int az, int bx, int bz) { int dx = abs(ax - bx), dz = abs(az - bz); return dx > dz ? dx : dz; }
static void chunk_free_cpu(chunk *c) {
    free(c->tv); c->tv = 0; mesh *ms[4] = { &c->wm, &c->rm, &c->wa, &c->cm };
    for (int m = 0; m < 4; m++) { free(ms[m]->v); free(ms[m]->d); memset(ms[m], 0, sizeof(mesh)); }
}
static void *chunk_worker(void *arg) {
    (void)arg;
    pthread_mutex_lock(&cmu);
    while (!c_quit) {
        int best = -1, bp = 1 << 30;
        for (int i = 0; i < MAXC; i++) if (CH[i].state == 1) {
            int p = cheb(CH[i].cx, CH[i].cz, c_ccx, c_ccz) * 4 - (CH[i].lod == 0 ? 6 : 0);
            if (p < bp) { bp = p; best = i; }
        }
        if (best < 0) { pthread_cond_wait(&ccv, &cmu); continue; }
        chunk *c = &CH[best]; c->state = 2; c_queued--;
        pthread_mutex_unlock(&cmu);
        free(c->tr); c->tr = 0; c->ntr = c->ctr = 0; c->nsign = 0;
        build_chunk(c);
        pthread_mutex_lock(&cmu);
        c->state = 3;
    }
    pthread_mutex_unlock(&cmu);
    return 0;
}
static void chunk_release(chunk *c) {   /* caller holds cmu; chunk is not being built */
    if (c->state == 4) { glDeleteBuffers(2, c->vbo); glDeleteVertexArrays(2, c->vao); }
    chunk_free_cpu(c); free(c->tr); c->tr = 0; c->ntr = c->ctr = 0;
    c->state = 0;
}
static void chunk_upload(chunk *c) {
    /* stitch: on full-detail terrain, odd vertices along the borders follow the coarse neighbour's straight edge */
    if (c->lod == 0) {
        int N = c->tn, W = N + 1;
        for (int k = 1; k < N; k += 2) {
            int e[4][3] = { { k, 0, 1 }, { k, N, 1 }, { 0, k, W }, { N, k, W } };
            for (int q = 0; q < 4; q++) { int i = e[q][1] * W + e[q][0]; if (q < 2) { int a = i - 1, b = i + 1; c->tv[i].p[1] = (c->tv[a].p[1] + c->tv[b].p[1]) * 0.5f; } else { int a = i - W, b = i + W; c->tv[i].p[1] = (c->tv[a].p[1] + c->tv[b].p[1]) * 0.5f; } }
        }
    }
    glGenVertexArrays(2, c->vao); glGenBuffers(2, c->vbo);
    glBindVertexArray(c->vao[0]); glBindBuffer(GL_ARRAY_BUFFER, c->vbo[0]);
    glBufferData(GL_ARRAY_BUFFER, sizeof(TV) * c->ntv, c->tv, GL_STATIC_DRAW); vattr_terrain();
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, c->lod ? R.ibo16 : R.ibo32);
    mesh *ms[4] = { &c->wm, &c->rm, &c->wa, &c->cm };
    int tot = 0; for (int m = 0; m < 4; m++) tot += ms[m]->n;
    glBindVertexArray(c->vao[1]); glBindBuffer(GL_ARRAY_BUFFER, c->vbo[1]);
    glBufferData(GL_ARRAY_BUFFER, sizeof(V) * (tot ? tot : 1), 0, GL_STATIC_DRAW);
    int off = 0;
    for (int m = 0; m < 4; m++) { if (ms[m]->n) glBufferSubData(GL_ARRAY_BUFFER, sizeof(V) * off, sizeof(V) * ms[m]->n, ms[m]->v); c->n[m] = ms[m]->n; off += ms[m]->n; }
    vattr_world();
    glBindVertexArray(0);
    c->n[4] = c->lod ? R.ni16 : R.ni32;
    chunk_free_cpu(c);
    c->state = 4;
}
/* per frame: queue what the rings want, retire what they no longer do, upload a few finished chunks */
static chunk *DRAW[(2 * RING1 + 1) * (2 * RING1 + 1)]; static int ndraw;
static void chunks_update(double camx, double camz, int budget) {
    int ccx = ifloor(camx / CHUNK), ccz = ifloor(camz / CHUNK);
    enum { WN = 2 * RING1 + 1 };
    static int have[2][WN][WN];
    pthread_mutex_lock(&cmu);
    c_ccx = ccx; c_ccz = ccz;
    memset(have, -1, sizeof have);
    for (int i = 0; i < MAXC; i++) {
        chunk *c = &CH[i]; if (!c->state) continue;
        int d = cheb(c->cx, c->cz, ccx, ccz);
        int keep = c->lod == 0 ? d <= RING0 + 1 : d <= RING1 + 1;
        if (!keep) { if (c->state != 2) chunk_release(c); else c->want = 0; continue; }
        if (c->state == 3 && !c->want) { chunk_release(c); continue; }
        int dx = c->cx - ccx + RING1, dz = c->cz - ccz + RING1;
        if (dx >= 0 && dz >= 0 && dx < WN && dz < WN) have[c->lod][dz][dx] = i;
    }
    int fi = 0, queued = 0;
    for (int r = 0; r <= RING1; r++)
        for (int dz = -r; dz <= r; dz++) for (int dx = -r; dx <= r; dx++) {
            if (abs(dx) != r && abs(dz) != r) continue;
            for (int lod = 0; lod < 2; lod++) {
                if (lod == 0 && r > RING0) continue;
                if (have[lod][dz + RING1][dx + RING1] >= 0) continue;
                while (fi < MAXC && CH[fi].state) fi++;
                if (fi >= MAXC) break;
                chunk *c = &CH[fi]; memset(c, 0, sizeof *c);
                c->cx = ccx + dx; c->cz = ccz + dz; c->lod = lod; c->want = 1; c->state = 1; c_queued++; queued++;
                have[lod][dz + RING1][dx + RING1] = fi;
            }
        }
    if (queued) pthread_cond_broadcast(&ccv);
    /* uploads, nearest first */
    R.uploads = 0;
    for (int n = 0; n < budget; n++) {
        int best = -1, bd = 1 << 30;
        for (int i = 0; i < MAXC; i++) if (CH[i].state == 3 && CH[i].want) { int d = cheb(CH[i].cx, CH[i].cz, ccx, ccz) * 2 + CH[i].lod; if (d < bd) { bd = d; best = i; } }
        if (best < 0) break;
        chunk_upload(&CH[best]); R.uploads++;
    }
    /* what to draw: full detail where it is ready, else the distance version */
    ndraw = 0;
    for (int dz = -RING1; dz <= RING1; dz++) for (int dx = -RING1; dx <= RING1; dx++) {
        int a = have[0][dz + RING1][dx + RING1], b = have[1][dz + RING1][dx + RING1];
        if (a >= 0 && CH[a].state == 4) DRAW[ndraw++] = &CH[a];
        else if (b >= 0 && CH[b].state == 4) DRAW[ndraw++] = &CH[b];
    }
    pthread_mutex_unlock(&cmu);
}
static int chunks_pending(void) { int n = 0; pthread_mutex_lock(&cmu); for (int i = 0; i < MAXC; i++) if (CH[i].state && CH[i].state < 4 && CH[i].want) n++; pthread_mutex_unlock(&cmu); return n; }
static pthread_t c_threads[4]; static int c_nthreads;
static void chunks_start(int n) {
    c_nthreads = n;
    for (int i = 0; i < n; i++) pthread_create(&c_threads[i], 0, chunk_worker, 0);
}
static void chunks_stop(void) {
    pthread_mutex_lock(&cmu); c_quit = 1; pthread_cond_broadcast(&ccv); pthread_mutex_unlock(&cmu);
    for (int i = 0; i < c_nthreads; i++) pthread_join(c_threads[i], 0);
}

/* ---------------------------------------------------------------- the far ring: bare hills out to the haze */
#define FARN 128
#define FARS 32.0
static TV FARV[(FARN + 1) * (FARN + 1)];
static void far_build(double cx, double cz) {
    double x0 = floor(cx / 256) * 256 - FARN * FARS * 0.5, z0 = floor(cz / 256) * 256 - FARN * FARS * 0.5;
    if (R.far_ok && x0 == R.fx0 && z0 == R.fz0) return;
    static float h[(FARN + 3) * (FARN + 3)];
    int G2 = FARN + 3;
    for (int j = 0; j < G2; j++) for (int i = 0; i < G2; i++) h[j * G2 + i] = terrain_nat(x0 + (i - 1) * FARS, z0 + (j - 1) * FARS);
    for (int j = 0; j <= FARN; j++) for (int i = 0; i <= FARN; i++) {
        TV *t = &FARV[j * (FARN + 1) + i];
        float hx = h[(j + 1) * G2 + i + 2] - h[(j + 1) * G2 + i], hz = h[(j + 2) * G2 + i + 1] - h[j * G2 + i + 1];
        vec3 n = v3_norm(v3(-hx, 2 * FARS, -hz));
        t->p[0] = (float)(i * FARS); t->p[1] = h[(j + 1) * G2 + i + 1]; t->p[2] = (float)(j * FARS);
        t->n[0] = (int8_t)(n.x * 127); t->n[1] = (int8_t)(n.y * 127); t->n[2] = (int8_t)(n.z * 127); t->n[3] = 0;
        t->a[0] = 255; t->a[1] = 0; t->a[2] = 0; t->a[3] = 0;
    }
    glBindVertexArray(R.vaoFar); glBindBuffer(GL_ARRAY_BUFFER, R.vboFar);
    glBufferData(GL_ARRAY_BUFFER, sizeof FARV, FARV, GL_STATIC_DRAW);
    glBindVertexArray(0);
    R.fx0 = x0; R.fz0 = z0; R.far_ok = 1;
}
static GLuint grid_ibo(int N, int *count) {
    uint32_t *ix = malloc(sizeof(uint32_t) * 6 * N * N); int m = 0;
    for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
        uint32_t a = j * (N + 1) + i, b = a + 1, c = a + N + 1, d = c + 1;
        /* counter-clockwise seen from above; alternate the diagonal for a less regular look */
        if ((i + j) & 1) { ix[m++] = a; ix[m++] = c; ix[m++] = b; ix[m++] = b; ix[m++] = c; ix[m++] = d; }
        else { ix[m++] = a; ix[m++] = c; ix[m++] = d; ix[m++] = a; ix[m++] = d; ix[m++] = b; }
    }
    GLuint b; glGenBuffers(1, &b); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, b); glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(uint32_t) * m, ix, GL_STATIC_DRAW);
    free(ix); *count = m; return b;
}

static void upload_models(void) {
    for (int t = 0; t < NVT; t++) {
        mesh *ms[5] = { &VM[t].body, &VM[t].glass, &VM[t].inner, &VM[t].wheel, &VM[t].wiper };
        for (int k = 0; k < 5; k++) {
            R.nveh[t][k] = ms[k]->n; if (!ms[k]->n) continue;
            glGenVertexArrays(1, &R.vaoVeh[t][k]); glGenBuffers(1, &R.vboVeh[t][k]);
            glBindVertexArray(R.vaoVeh[t][k]); glBindBuffer(GL_ARRAY_BUFFER, R.vboVeh[t][k]);
            glBufferData(GL_ARRAY_BUFFER, sizeof(V) * ms[k]->n, ms[k]->v, GL_STATIC_DRAW); vattr_world();
        }
    }
    glGenBuffers(1, &R.vboInst);
    glBindBuffer(GL_ARRAY_BUFFER, R.vboInst); glBufferData(GL_ARRAY_BUFFER, 32 * 24000, 0, GL_STREAM_DRAW);
    for (int t = 0; t < NTT; t++) for (int l = 0; l < NTREELOD; l++) {
        mesh *m = &TT[t].m[l]; R.ntree[t][l] = m->n; R.ntcut[t][l] = TT[t].cut[l];
        /* trees are drawn thousands of times: weld identical vertices and draw indexed, so the
         * post-transform cache does the work once per shared corner */
        int nu = 0; V *uv = malloc(sizeof(V) * m->n); uint16_t *ix = malloc(2 * m->n);
        int hs = 1; while (hs < m->n * 2) hs <<= 1; int *ht = malloc(sizeof(int) * hs); memset(ht, -1, sizeof(int) * hs);
        for (int i = 0; i < m->n; i++) {
            const uint8_t *b = (const uint8_t *)&m->v[i]; uint32_t h = 2166136261u;
            for (size_t k = 0; k < sizeof(V); k++) h = (h ^ b[k]) * 16777619u;
            int sl = h & (hs - 1);
            while (ht[sl] >= 0 && memcmp(&uv[ht[sl]], &m->v[i], sizeof(V))) sl = (sl + 1) & (hs - 1);
            if (ht[sl] < 0) { ht[sl] = nu; uv[nu++] = m->v[i]; }
            ix[i] = (uint16_t)ht[sl];
        }
        if (t == 0) fprintf(stderr, "shire: tree lod %d: %d vertices welded to %d\n", l, m->n, nu);
        glGenVertexArrays(1, &R.vaoTree[t][l]); glGenBuffers(1, &R.vboTree[t][l]);
        glBindVertexArray(R.vaoTree[t][l]); glBindBuffer(GL_ARRAY_BUFFER, R.vboTree[t][l]);
        glBufferData(GL_ARRAY_BUFFER, sizeof(V) * nu, uv, GL_STATIC_DRAW); vattr_world();
        GLuint ib; glGenBuffers(1, &ib); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ib);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, 2 * m->n, ix, GL_STATIC_DRAW);
        free(uv); free(ix); free(ht);
        glBindBuffer(GL_ARRAY_BUFFER, R.vboInst);
        glEnableVertexAttribArray(5); glVertexAttribPointer(5, 4, GL_FLOAT, 0, 32, (void *)0); glVertexAttribDivisor(5, 1);
        glEnableVertexAttribArray(6); glVertexAttribPointer(6, 4, GL_FLOAT, 0, 32, (void *)16); glVertexAttribDivisor(6, 1);
    }
    glBindVertexArray(0);
}

static void gpu_init(int iw, int ih) {
    R.iw = iw; R.ih = ih;
    R.P[P_TERRAIN] = mkprog("terrain", "", S_terrain_vs, S_terrain_fs);
    R.P[P_WORLD] = mkprog("world", "", S_world_vs, S_world_fs);
    R.P[P_TREE] = mkprog("tree", "#define TREE\n", S_world_vs, S_world_fs);
    R.P[P_CARD] = mkprog("card", "#define CARDS\n", S_world_vs, S_world_fs);
    R.P[P_TREECARD] = mkprog("treecard", "#define TREE\n#define CARDS\n", S_world_vs, S_world_fs);
    R.P[P_GLASS] = mkprog("glass", "", S_world_vs, S_glass_fs);
    R.P[P_ROAD] = mkprog("road", "", S_world_vs, S_road_fs);
    R.P[P_WATER] = mkprog("water", "", S_world_vs, S_water_fs);
    R.P[P_SKY] = mkprog("sky", "#define SKY_FAR\n", S_quad_vs, S_sky_fs);
    R.P[P_SHADOW] = mkprog("shadow", "", S_shadow_vs, S_shadow_fs);
    R.P[P_SHADOWT] = mkprog("shadowtree", "#define TREE\n", S_shadow_vs, S_shadow_fs);
    R.P[P_RAIN] = mkprog("rain", "", S_rain_vs, S_rain_fs);
    R.P[P_BRIGHT] = mkprog("bright", "", S_quad_vs, S_bright_fs);
    R.P[P_BLUR] = mkprog("blur", "", S_quad_vs, S_blur_fs);
    R.P[P_FINAL] = mkprog("final", "", S_quad_vs, S_final_fs);
    R.P[P_HUD] = mkprog("hud", "", S_hud_vs, S_hud_fs);
    for (int i = 0; i < NPROG; i++) getlocs(i);
    glGenBuffers(1, &R.ubo); glBindBuffer(GL_UNIFORM_BUFFER, R.ubo); glBufferData(GL_UNIFORM_BUFFER, sizeof(frame_ubo), 0, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, R.ubo);
    glGenVertexArrays(1, &R.vaoHud); glGenVertexArrays(1, &R.vaoEmpty); glGenBuffers(1, &R.vboHud);
    glBindVertexArray(R.vaoHud); glBindBuffer(GL_ARRAY_BUFFER, R.vboHud); glBufferData(GL_ARRAY_BUFFER, sizeof(hv) * MAXHV, 0, GL_STREAM_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, 0, sizeof(hv), (void *)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, 0, sizeof(hv), (void *)8);
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_FLOAT, 0, sizeof(hv), (void *)16);
    glBindVertexArray(0);
    R.ibo32 = grid_ibo(32, &R.ni32); R.ibo16 = grid_ibo(16, &R.ni16);
    glGenVertexArrays(1, &R.vaoFar); glGenBuffers(1, &R.vboFar);
    glBindVertexArray(R.vaoFar); glBindBuffer(GL_ARRAY_BUFFER, R.vboFar); glBufferData(GL_ARRAY_BUFFER, sizeof FARV, 0, GL_STATIC_DRAW); vattr_terrain();
    R.ibo_far = grid_ibo(FARN, &R.nifar);
    glBindVertexArray(0);
    upload_models();
    /* render targets */
    /* the HDR scene in packed 32-bit float (half the tile-buffer and memory traffic of RGBA16F), if the GPU renders to it */
    int packed = getenv("SH_PACKED") != 0;
    R.depthTex = tex2d(GL_DEPTH_COMPONENT24, iw, ih, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_NEAREST, 0);
    if (packed) {
        R.sceneTex = tex2d(GL_R11F_G11F_B10F, iw, ih, GL_RGB, GL_HALF_FLOAT, GL_LINEAR, 0);
        GLuint f; glGenFramebuffers(1, &f); glBindFramebuffer(GL_FRAMEBUFFER, f);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, R.sceneTex, 0);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, R.depthTex, 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) R.fboScene = f;
        else { glDeleteFramebuffers(1, &f); glDeleteTextures(1, &R.sceneTex); packed = 0; while (glGetError()) {} }
    }
    if (!packed) { R.sceneTex = tex2d(GL_RGBA16F, iw, ih, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR, 0); R.fboScene = mkfbo(R.sceneTex, R.depthTex); }
    fprintf(stderr, "shire: scene target %s\n", packed ? "R11F_G11F_B10F" : "RGBA16F");
    GLenum bf = packed ? GL_R11F_G11F_B10F : GL_RGBA16F, bfmt = packed ? GL_RGB : GL_RGBA;
    R.ldrTex = tex2d(GL_RGBA8, iw, ih, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR, 0);
    R.fboLdr = mkfbo(R.ldrTex, 0);
    R.bw = iw / 4; R.bh = ih / 4; R.cw = iw / 8; R.ch = ih / 8;
    R.b1 = tex2d(bf, R.bw, R.bh, bfmt, GL_HALF_FLOAT, GL_LINEAR, 0); R.b2 = tex2d(bf, R.bw, R.bh, bfmt, GL_HALF_FLOAT, GL_LINEAR, 0);
    R.c1 = tex2d(bf, R.cw, R.ch, bfmt, GL_HALF_FLOAT, GL_LINEAR, 0); R.c2 = tex2d(bf, R.cw, R.ch, bfmt, GL_HALF_FLOAT, GL_LINEAR, 0);
    R.fb1 = mkfbo(R.b1, 0); R.fb2 = mkfbo(R.b2, 0); R.fc1 = mkfbo(R.c1, 0); R.fc2 = mkfbo(R.c2, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, R.fboLdr); { GLenum b0 = GL_COLOR_ATTACHMENT0; glDrawBuffers(1, &b0); }
    /* shadow map */
    glGenTextures(1, &R.shadowTex); glBindTexture(GL_TEXTURE_2D, R.shadowTex);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_DEPTH_COMPONENT24, SHADOW_N, SHADOW_N);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    R.fboShadow = mkfbo(0, R.shadowTex);
    /* a wrapping noise texture: two fbm fields and the gradient of the first */
    {
        const int N = 256; uint8_t *px = malloc(N * N * 4); float *f = malloc(sizeof(float) * N * N);
        for (int pass = 0; pass < 2; pass++)
            for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
                float v = 0, a = 0.5f, tot = 0; int per = 8;
                for (int o = 0; o < 5; o++) {
                    float fx = (float)x / N * per, fy = (float)y / N * per;
                    int ix = (int)floorf(fx), iy = (int)floorf(fy); float tx = fx - ix, ty = fy - iy;
                    tx = tx * tx * (3 - 2 * tx); ty = ty * ty * (3 - 2 * ty);
                    int s0 = pass * 977 + o * 131;
                    float h00 = hash2f((ix % per) + s0, (iy % per)), h10 = hash2f(((ix + 1) % per) + s0, (iy % per)), h01 = hash2f((ix % per) + s0, ((iy + 1) % per)), h11 = hash2f(((ix + 1) % per) + s0, ((iy + 1) % per));
                    v += a * (h00 + (h10 - h00) * tx + (h01 - h00) * ty + (h00 - h10 - h01 + h11) * tx * ty); tot += a; a *= 0.5f; per *= 2;
                }
                v /= tot;
                if (pass == 0) f[y * N + x] = v;
                px[(y * N + x) * 4 + pass] = u8c((v - 0.5f) * 1.8f + 0.5f);
            }
        for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
            float gx = f[y * N + (x + 1) % N] - f[y * N + (x + N - 1) % N], gy = f[((y + 1) % N) * N + x] - f[((y + N - 1) % N) * N + x];
            px[(y * N + x) * 4 + 2] = u8c(0.5f + gx * 12); px[(y * N + x) * 4 + 3] = u8c(0.5f + gy * 12);
        }
        glGenTextures(1, &R.noiseTex); glBindTexture(GL_TEXTURE_2D, R.noiseTex);
        glTexStorage2D(GL_TEXTURE_2D, 9, GL_RGBA8, N, N);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, N, N, GL_RGBA, GL_UNSIGNED_BYTE, px); glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        free(px); free(f);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

static int box_visible(const plane *f, const float *lo, const float *hi) {
    for (int i = 0; i < 6; i++) {
        float x = f[i].a > 0 ? hi[0] : lo[0], y = f[i].b > 0 ? hi[1] : lo[1], z = f[i].c > 0 ? hi[2] : lo[2];
        if (f[i].a * x + f[i].b * y + f[i].c * z + f[i].d < 0) return 0;
    }
    return 1;
}
static void quad(void) { glBindVertexArray(R.vaoEmpty); glDrawArrays(GL_TRIANGLES, 0, 3); }

/* ---- HUD ---- */
static void hquad(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, vec4 c) {
    if (nhv + 6 > MAXHV) return;
    hv a = { x0, y0, u0, v0, c.x, c.y, c.z, c.w }, b = { x1, y0, u1, v0, c.x, c.y, c.z, c.w }, cc = { x1, y1, u1, v1, c.x, c.y, c.z, c.w }, d = { x0, y1, u0, v1, c.x, c.y, c.z, c.w };
    HV[nhv++] = a; HV[nhv++] = b; HV[nhv++] = cc; HV[nhv++] = a; HV[nhv++] = cc; HV[nhv++] = d;
}
static void hrect(float x, float y, float w, float h, vec4 c) { hquad(x, y, x + w, y + h, -1, 0, -1, 0, c); }
static void hring(float cx, float cy, float r0, float r1, vec4 c) {
    for (int i = 0; i < 24; i++) {
        float a0 = TAU * i / 24, a1 = TAU * (i + 1) / 24;
        if (nhv + 6 > MAXHV) return;
        hv p0 = { cx + cosf(a0) * r0, cy + sinf(a0) * r0, -1, 0, c.x, c.y, c.z, c.w }, p1 = { cx + cosf(a0) * r1, cy + sinf(a0) * r1, -1, 0, c.x, c.y, c.z, c.w };
        hv p2 = { cx + cosf(a1) * r1, cy + sinf(a1) * r1, -1, 0, c.x, c.y, c.z, c.w }, p3 = { cx + cosf(a1) * r0, cy + sinf(a1) * r0, -1, 0, c.x, c.y, c.z, c.w };
        HV[nhv++] = p0; HV[nhv++] = p1; HV[nhv++] = p2; HV[nhv++] = p0; HV[nhv++] = p2; HV[nhv++] = p3;
    }
}
static float text_w(const char *s, float size, int face) {
    float sc = size / font_px, w = 0;
    for (; *s; s++) { int c = (unsigned char)*s; if (c < 32 || c > 126) c = 32; w += GLY[face * 95 + c - 32].adv4 / 4.0f * sc; }
    return w;
}
static void text(float x, float y, float size, const char *s, vec4 col, int align, int face) {
    float sc = size / font_px, w = text_w(s, size, face);
    if (align == 1) x -= w * 0.5f; else if (align == 2) x -= w;
    for (int pass = 0; pass < 2; pass++) {
        float cx = x + (pass ? 0 : size * 0.05f), cy = y + (pass ? 0 : size * 0.06f);
        vec4 c = pass ? col : (vec4){ 0, 0, 0, col.w * 0.55f };
        for (const char *p = s; *p; p++) {
            int ch = (unsigned char)*p; if (ch < 32 || ch > 126) ch = 32;
            glyph *g = &GLY[face * 95 + ch - 32];
            if (ch != 32) {
                float x0 = cx + g->xo * sc, y0 = cy + (g->yo - font_asc) * sc;
                hquad(x0, y0, x0 + g->w * sc, y0 + g->h * sc, g->x / 1024.0f, g->y / 1024.0f, (g->x + g->w) / 1024.0f, (g->y + g->h) / 1024.0f, c);
            }
            cx += g->adv4 / 4.0f * sc;
        }
    }
}
