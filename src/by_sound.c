/* by_sound.c - The Shire's soundscape, synthesised from engine/audio.c voices: no samples anywhere.
 *   the car  : the Model X's two-tone motor whine rising with speed, tyre roar (grittier on the lanes, hissing when
 *              wet), wind over the body, rain drumming on the glass roof, the wiper's soft thunk, hedge brushing
 *   the lanes: other cars' tyres and toots of thanks at the passing places, tractors chugging, your horn
 *   the land : songbirds, rooks and wood pigeons by day, tawny owls at night, distant sheep, wind in the trees */
#include "audio.h"

enum { E_HORN = 1, E_TOOT, E_WIPE, E_CHUG, E_PASS, E_GEAR };
enum { C_SPEED, C_THR, C_WET, C_RAIN, C_WIND, C_DAY, C_INSIDE, C_LANE, C_BRUSH, C_NIGHT, C_REV, C_PX, C_PY, C_PZ };

static mgs_voice *nv(float x, float y, float z) { mgs_voice *v = mgs_voice_new(); v->spatial = 1; v->x = x; v->y = y; v->z = z; return v; }
static mgs_voice *nv2d(void) { mgs_voice *v = mgs_voice_new(); v->spatial = 0; v->pan = 0; return v; }
static void s_tone(float x, float y, float z, int spatial, float f0, float f1, float dur, float amp, float d, float vib, float h2, float nz, float rev) {
    mgs_voice *v = spatial ? nv(x, y, z) : nv2d();
    v->src = MGS_OSC; v->f0 = f0; v->f1 = f1; v->curve = 1; v->dur = dur; v->att = fminf(0.02f, dur * 0.3f); v->rel = dur * 0.4f;
    v->amp = amp; v->delay = d; v->vibf = vib; v->vibd = vib > 0 ? 0.03f : 0; v->h2 = h2; v->nz = nz; v->rev = rev;
}
static void s_noise(float x, float y, float z, int spatial, float amp, float dur, float f0, float f1, float q, int filt, float d, float rev) {
    mgs_voice *v = spatial ? nv(x, y, z) : nv2d();
    v->src = MGS_NOISE; v->filt = filt; v->f0 = f0; v->f1 = f1; v->q = q; v->dur = dur; v->att = 0.005f; v->rel = dur * 0.5f; v->amp = amp; v->delay = d; v->rev = rev;
}
/* a songbird phrase: a run of quick chirps, each a little pitch sweep */
static void s_song(float x, float y, float z, int kind) {
    float t = 0, base = kind == 0 ? mgs_arange(3000, 4200) : kind == 1 ? mgs_arange(2200, 3000) : mgs_arange(4200, 5600);
    int n = 4 + (int)(mgs_arand() * 9);
    for (int i = 0; i < n; i++) {
        float f = base * mgs_arange(0.8f, 1.25f), d = mgs_arange(0.04f, 0.11f);
        s_tone(x, y, z, 1, f, f * mgs_arange(0.7f, 1.4f), d, 0.035f, t, 0, 0.05f, 0, 0.25f);
        t += d + mgs_arange(0.02f, 0.08f);
    }
}
static void s_pigeon(float x, float y, float z) {   /* the wood pigeon's five-note coo */
    static const float pat[5] = { 0.3f, 0.55f, 0.25f, 0.25f, 0.35f };
    float t = 0;
    for (int i = 0; i < 5; i++) { s_tone(x, y, z, 1, 520, 470, pat[i], 0.05f, t, 4, 0.25f, 0.15f, 0.35f); t += pat[i] + 0.08f; }
}
static void s_owl(float x, float y, float z) {     /* tawny: hoo ... hu-hoooo */
    s_tone(x, y, z, 1, 430, 400, 0.45f, 0.06f, 0, 0, 0.2f, 0.12f, 0.5f);
    s_tone(x, y, z, 1, 420, 410, 0.18f, 0.05f, 1.6f, 0, 0.2f, 0.12f, 0.5f);
    s_tone(x, y, z, 1, 440, 400, 0.9f, 0.06f, 1.9f, 9, 0.2f, 0.12f, 0.5f);
}
static void s_rook(float x, float y, float z) { for (int i = 0; i < 2 + (int)(mgs_arand() * 2); i++) s_tone(x, y, z, 1, 620, 480, 0.22f, 0.05f, i * 0.4f, 0, 0.6f, 0.7f, 0.4f); }
static void s_sheep(float x, float y, float z) { s_tone(x, y, z, 1, 330, 290, 0.75f, 0.05f, 0, 7, 0.5f, 0.35f, 0.5f); }
static void s_kite(float x, float y, float z) {  /* thin whistling red kite "weee-ooo" overhead */
    s_tone(x, y, z, 1, 2550, 2820, 0.16f, 0.032f, 0.00f, 11, 0.18f, 0.04f, 0.55f);
    s_tone(x, y, z, 1, 2820, 2050, 0.42f, 0.036f, 0.15f, 14, 0.18f, 0.04f, 0.60f);
    if (mgs_arand() < 0.45f) {
        s_tone(x, y, z, 1, 2650, 2350, 0.11f, 0.024f, 0.68f, 9, 0.15f, 0.03f, 0.55f);
        s_tone(x, y, z, 1, 2580, 2220, 0.12f, 0.022f, 0.84f, 9, 0.15f, 0.03f, 0.55f);
    }
}

static float A_t, A_bird = 1, A_owl = 6, A_sheep = 9, A_kite = 24;
static void snd_tick(float dt) {
    A_t += dt;
    float day = mgs_audio_ctl(C_DAY), night = mgs_audio_ctl(C_NIGHT), rain = mgs_audio_ctl(C_RAIN);
    float px = mgs_audio_ctl(C_PX), py = mgs_audio_ctl(C_PY), pz = mgs_audio_ctl(C_PZ);
    A_bird -= dt; A_owl -= dt; A_sheep -= dt; A_kite -= dt;
    float a = mgs_arange(0, 6.2832f), r = mgs_arange(15, 70);
    float x = px + cosf(a) * r, z = pz + sinf(a) * r, y = py + mgs_arange(2, 9);
    if (A_bird <= 0) {
        A_bird = mgs_arange(0.6f, 3.0f) / fmaxf(day * (1 - rain * 0.8f), 0.05f);
        if (day > 0.3f) { float k = mgs_arand(); if (k < 0.7f) s_song(x, y, z, (int)(mgs_arand() * 3)); else if (k < 0.85f) s_pigeon(x, y, z); else s_rook(x, y + 8, z); }
    }
    if (A_owl <= 0) { A_owl = mgs_arange(8, 20); if (night > 0.6f && rain < 0.5f) s_owl(x, y + 4, z); }
    if (A_sheep <= 0) { A_sheep = mgs_arange(14, 40); if (day > 0.4f) s_sheep(px + cosf(a) * 120, py, pz + sinf(a) * 120); }
    if (A_kite <= 0) { A_kite = mgs_arange(28, 65); if (day > 0.45f && rain < 0.3f) s_kite(px + cosf(a) * 55, py + 95, pz + sinf(a) * 55); }
}
static void snd_event(const mgs_aevent *e) {
    switch (e->type) {
    case E_HORN: s_tone(0, 0, 0, 0, 392, 392, 0.45f, 0.12f, 0, 0, 0.6f, 0.02f, 0.2f); s_tone(0, 0, 0, 0, 494, 494, 0.45f, 0.1f, 0, 0, 0.6f, 0.02f, 0.2f); break;
    case E_TOOT: s_tone(e->x, e->y, e->z, 1, 440, 440, 0.12f, 0.12f, 0, 0, 0.5f, 0.02f, 0.3f); s_tone(e->x, e->y, e->z, 1, 440, 440, 0.12f, 0.12f, 0.2f, 0, 0.5f, 0.02f, 0.3f); break;
    case E_WIPE: s_noise(0, 0, 0, 0, 0.025f, 0.35f, 900, 500, 1.2f, MGS_F_BP, 0, 0); s_tone(0, 0, 0, 0, 90, 70, 0.06f, 0.05f, 0.33f, 0, 0, 0.4f, 0); break;
    case E_CHUG: s_noise(e->x, e->y, e->z, 1, 0.09f * e->a, 0.09f, 140, 90, 1.5f, MGS_F_LP, 0, 0.1f); break;
    case E_PASS: s_noise(e->x, e->y, e->z, 1, 0.12f * e->a, 1.4f, 300, 1800, 0.7f, MGS_F_BP, 0, 0.1f); break;
    case E_GEAR: s_tone(0, 0, 0, 0, 1800, 1800, 0.03f, 0.03f, 0, 0, 0, 0, 0); break;
    }
}
/* continuous beds: motor, tyres, wind, rain */
static float N[2][8]; static uint32_t WR = 0x9E3779B9u; static float ph1, ph2, ph3, sm_sp, sm_thr, crack;
static void snd_bed(float *l, float *r, int n) {
    float sp = fabsf(mgs_audio_ctl(C_SPEED)), thr = mgs_audio_ctl(C_THR), wet = mgs_audio_ctl(C_WET), rain = mgs_audio_ctl(C_RAIN);
    float wind = mgs_audio_ctl(C_WIND), inside = mgs_audio_ctl(C_INSIDE), lane = mgs_audio_ctl(C_LANE), brush = mgs_audio_ctl(C_BRUSH);
    float muff = inside > 0.5f ? 0.55f : 1.0f;
    for (int i = 0; i < n; i++) {
        sm_sp += (sp - sm_sp) * 0.0004f; sm_thr += (thr - sm_thr) * 0.0006f;
        float f1 = 120 + sm_sp * 40, f2 = f1 * 2.71f, f3 = 6200 + sm_sp * 90;
        ph1 += f1 / MGS_SR; ph2 += f2 / MGS_SR; ph3 += f3 / MGS_SR;
        ph1 -= floorf(ph1); ph2 -= floorf(ph2); ph3 -= floorf(ph3);
        float load = 0.25f + sm_thr * 0.75f;
        float motor = (sinf(ph1 * 6.2832f) * 0.016f + sinf(ph2 * 6.2832f) * 0.008f) * load * fminf(sm_sp / 3, 1) + sinf(ph3 * 6.2832f) * 0.0012f * load * fminf(sm_sp / 5, 1);
        float tyre = 0.0016f * sm_sp * (1 + lane * 0.5f) * muff, whoosh = 0.00002f * sm_sp * sm_sp * muff + wind * 0.012f;
        float hiss = wet * sm_sp * 0.0018f, drum = rain * (inside > 0.5f ? 0.05f : 0.022f);
        for (int c = 0; c < 2; c++) {
            WR ^= WR << 13; WR ^= WR >> 17; WR ^= WR << 5;
            float x = (float)(int32_t)WR * (1.0f / 2147483648.0f);
            float *w = N[c];
            w[0] += (x - w[0]) * 0.02f; w[1] += (w[0] - w[1]) * 0.02f;          /* ~150 Hz: tyre rumble */
            w[2] += (x - w[2]) * 0.09f; w[3] += (w[2] - w[3]) * 0.09f;          /* ~700 Hz: wind */
            w[4] += (x - w[4]) * 0.4f; w[5] = x - w[4];                          /* bright: hiss and rain */
            float y = w[1] * 9 * tyre + (w[2] - w[3]) * whoosh * 3 + w[5] * (hiss + drum * 0.35f) + motor;
            /* gravel and grit: sparse crackle on the lanes and when brushing the hedge */
            float pc = (lane * 0.004f + brush * 0.03f) * fminf(sm_sp / 4, 1) + rain * 0.004f;
            if ((WR & 0xffff) < pc * 65536) crack = (x > 0 ? 1 : -1) * (0.03f + brush * 0.08f + rain * 0.04f);
            y += crack; crack *= 0.85f;
            if (c) r[i] += y; else l[i] += y;
        }
    }
}
static const mgs_audio_cb SND_CB = { snd_tick, snd_event, snd_bed };

/* ---------------- game thread ---------------- */
static int SND_ON;
static float snd_wipe_last, snd_chug_t;
static void snd_start(int live) { SND_ON = mgs_audio_init(live, &SND_CB, 0x5A1Eu); }
static void snd_frame(float dt) {
    if (!SND_ON) return;
    mgs_audio_set_ctl(C_SPEED, G.speed); mgs_audio_set_ctl(C_THR, G.thr_in);
    mgs_audio_set_ctl(C_WET, G.wet); mgs_audio_set_ctl(C_RAIN, G.rain); mgs_audio_set_ctl(C_WIND, G.wind);
    vec3 sd = sun_dir_at(G.tod);
    mgs_audio_set_ctl(C_DAY, smoothstepf(-0.05f, 0.1f, sd.y)); mgs_audio_set_ctl(C_NIGHT, 1 - smoothstepf(-0.2f, -0.02f, sd.y));
    mgs_audio_set_ctl(C_INSIDE, G.cam_mode == CAM_COCKPIT ? 1 : 0); mgs_audio_set_ctl(C_LANE, G.pe && G.pe->type == 1 ? 1 : 0);
    mgs_audio_set_ctl(C_BRUSH, G.brush);
    vec3 p = rel(G.px, G.py, G.pz);
    mgs_audio_set_ctl(C_PX, p.x); mgs_audio_set_ctl(C_PY, p.y); mgs_audio_set_ctl(C_PZ, p.z);
    vec3 f = v3_norm(v3_sub(G.look, G.cam));
    vec3 Ls = G.cam_mode == CAM_ROADSIDE ? G.cam : v3_lerp(G.cam, p, 0.6f);
    mgs_audio_listener(Ls.x, Ls.y, Ls.z, f.x, f.y, f.z);
    if (G.ev_horn) mgs_audio_post(E_HORN, 0, 0, p.x, p.y, p.z);
    float wp = floorf(G.wiper_ph * 2); if (wp != snd_wipe_last) { if (G.wiper_ph > 0) mgs_audio_post(E_WIPE, 0, 0, 0, 0, 0); snd_wipe_last = wp; }
    snd_chug_t -= dt;
    for (int k = 0; k < MAXV; k++) {
        veh *v = &G.V[k]; if (!v->active) continue;
        vec3 q = rel(v->x, v->y + 1, v->z);
        float d = v3_len(v3_sub(q, p));
        if (v->honk_t > 0 && !v->honked) { mgs_audio_post(E_TOOT, 0, 0, q.x, q.y, q.z); v->honked = 1; }
        if (v->honk_t <= 0) v->honked = 0;
        if (v->type == VT_TRACTOR && d < 120 && snd_chug_t <= 0) mgs_audio_post(E_CHUG, 1, 0, q.x, q.y, q.z);
        if (d < 25 && !v->passed && fabsf(v->speed) > 4) { mgs_audio_post(E_PASS, fminf(fabsf(v->speed) / 12, 1), 0, q.x, q.y, q.z); v->passed = 1; }
        if (d > 40) v->passed = 0;
    }
    if (snd_chug_t <= 0) snd_chug_t = 0.13f;
    G.ev_horn = 0;
}
