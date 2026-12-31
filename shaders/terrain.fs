in vec3 vP; in vec3 vN; in vec4 vA; in vec3 vW;
layout(location = 0) out vec4 oC;
uniform vec4 uFar;    /* x: 1 for the distant ring */
/* the identical integer hash to by_world.c ihash() */
uint ihash(int x, int y, uint k) {
    uint h = uint(x) * 0x8da6b343u ^ uint(y) * 0xd8163841u ^ (k + floatBitsToUint(uOrg.z)) * 0xcb1ab31fu;
    h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15; return h;
}
const float FCELL = 128.0;
/* nearest field seed (Voronoi), and the distance to the next one's border */
void field(vec2 w, out uint fh, out float edge, out vec2 sc) {
    ivec2 c = ivec2(floor(w / FCELL));
    float b1 = 1e9, b2 = 1e9; vec2 s1 = vec2(0.0), s2 = vec2(0.0); uint h1 = 0u;
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
        ivec2 q = c + ivec2(i, j);
        uint h = ihash(q.x, q.y, 101u);
        vec2 s = (vec2(q) + 0.12 + 0.76 * vec2(float((h >> 8) & 255u), float((h >> 16) & 255u)) / 255.0) * FCELL;
        float d = dot(s - w, s - w);
        if (d < b1) { b2 = b1; s2 = s1; b1 = d; s1 = s; h1 = h; } else if (d < b2) { b2 = d; s2 = s; }
    }
    vec2 m = (s1 + s2) * 0.5, n = normalize(s2 - s1);
    edge = dot(m - w, n); fh = h1; sc = s1;
}
void main() {
    vec3 N = normalize(vN);
    vec3 V = normalize(uCam.xyz - vP);
    vec2 w = vW.xz;
    float dist = length(uCam.xyz - vP);
    uint fh; float edge; vec2 sc; field(w, fh, edge, sc);
    float ft = float(fh & 0xffffu) / 65536.0;
    int type = ft < 0.34 ? 0 : ft < 0.45 ? 1 : ft < 0.63 ? 2 : ft < 0.71 ? 3 : ft < 0.79 ? 4 : ft < 0.85 ? 5 : ft < 0.93 ? 6 : 7;
    float var = float((fh >> 24) & 255u) / 255.0;
    vec2 uv = vP.xz / 4.0;
    vec4 g = texture(tAlb, vec3(uv, 0.0)), gd = texture(tDet, vec3(uv, 0.0));
    vec4 g2 = texture(tAlb, vec3(uv * 0.23, 0.0));
    vec3 grass = mix(g.rgb, g2.rgb, 0.35) * mix(vec3(0.95, 1.0, 0.9), vec3(1.08, 1.02, 0.86), var);
    vec3 alb = grass; vec2 nrm = gd.rg; float rough = 0.85, spec = 0.12, porous = 1.0;
    float nz = texture(tNoise, w / 190.0).r;
    float nz2 = texture(tNoise, w / 23.0).g;
    /* field crops: rows run along a per-field direction */
    float ang = var * 3.14159; vec2 rd = vec2(cos(ang), sin(ang));
    vec2 ruv = vec2(dot(w, rd), dot(w, vec2(-rd.y, rd.x)));
    if (type == 0) alb = grass * mix(vec3(0.85, 0.95, 0.8), vec3(1.0), nz2);
    else if (type == 1) { alb = grass * vec3(1.12, 1.05, 0.72); alb = mix(alb, vec3(0.80, 0.78, 0.48), smoothstep(0.62, 0.8, nz2) * 0.25); }
    else if (type == 2 || type == 3 || type == 7) {
        vec4 wt = texture(tAlb, vec3(ruv / vec2(3.0, 3.0), 12.0)); vec4 wd = texture(tDet, vec3(ruv / 3.0, 12.0));
        vec3 crop = type == 2 ? wt.rgb : type == 3 ? wt.rgb * vec3(0.95, 1.02, 0.85) : wt.rgb * vec3(0.85, 0.78, 0.65);
        float rowPhase = ruv.y * 6.2832 / 0.9;
        float rows = 0.5 + 0.5 * sin(rowPhase) * (1.0 - smoothstep(1.0, 3.5, fwidth(rowPhase)));
        alb = crop * (0.82 + 0.18 * rows); nrm = wd.rg; rough = 0.9;
        /* tramlines */
        float tl = abs(fract(ruv.y / 24.0) - 0.5) * 24.0;
        alb = mix(alb, alb * 0.6, smoothstep(0.9, 0.5, tl) * 0.6);
    } else if (type == 4) {
        vec4 pl = texture(tAlb, vec3(ruv / vec2(4.0, 4.0), 11.0)); vec4 pd = texture(tDet, vec3(ruv / 4.0, 11.0));
        alb = pl.rgb; nrm = pd.rg; porous = 1.0;
    } else if (type == 5) {
        alb = mix(grass * vec3(0.9, 1.05, 0.7), vec3(0.95, 0.85, 0.12), 0.65 + 0.3 * nz2);
    } else if (type == 6) {
        vec4 lv = texture(tAlb, vec3(uv, 1.0)); alb = mix(lv.rgb * vec3(0.8, 0.85, 0.6), grass * 0.6, 0.5 + 0.3 * nz2); nrm = texture(tDet, vec3(uv, 1.0)).rg;
    }
    /* a strip of rough grass along every field boundary (the hedges stand on it) */
    float eb = smoothstep(4.0, 1.0, edge);
    alb = mix(alb, grass * vec3(0.9, 0.95, 0.75), eb * (type == 6 ? 0.0 : 1.0));
    /* grassy cottage gardens replace crop rows around houses */
    float garden = vA.z;
    if (garden > 0.001) {
        float gm = smoothstep(0.05, 0.85, garden + (nz2 - 0.5) * 0.15);
        alb = mix(alb, grass * vec3(0.91, 1.02, 0.73), gm);
        nrm = mix(nrm, gd.rg, gm);
        rough = mix(rough, 0.88, gm);
    }
    /* road verges, yards and water margins */
    float rdist = vA.x * 25.5;
    float verge = smoothstep(4.0, 1.0, rdist);
    alb = mix(alb, grass * vec3(1.0, 1.03, 0.92), verge);
    vec4 gv = texture(tAlb, vec3(uv * 1.3, 2.0));
    float gravel = smoothstep(0.6, 0.15, rdist) * (0.55 + 0.45 * nz2);
    alb = mix(alb, gv.rgb * 0.9, gravel);
    float bank = vA.y;
    vec4 so = texture(tAlb, vec3(uv, 1.0));
    /* natural damp mossy/reedy English lake & brook shoreline instead of flat sand */
    float reed = smoothstep(0.30, 0.75, bank) * (0.65 + 0.35 * nz2);
    vec3 dampGrass = grass * vec3(0.58, 0.68, 0.44);
    vec3 wetPeat = mix(so.rgb * 0.45, vec3(0.09, 0.11, 0.07), 0.55 + 0.35 * nz);
    alb = mix(alb, dampGrass, reed * 0.75);
    alb = mix(alb, wetPeat, smoothstep(0.62, 0.95, bank + (nz2 - 0.5) * 0.14) * 0.85);
    rough = mix(rough, 0.42, smoothstep(0.65, 0.95, bank));
    /* the far ring: fake hedge lines and wooded fields */
    if (uFar.x > 0.5) {
        float hl = smoothstep(2.5 + dist * 0.002, 0.0, edge);
        alb = mix(alb, vec3(0.1, 0.15, 0.06), hl * 0.85);
        if (type == 6) alb = vec3(0.1, 0.15, 0.06) * (0.7 + 0.6 * nz2);
    }
    /* broad, soft changes in pasture and crop growth */
    float broad = texture(tNoise, w / 67.0 + vec2(0.21, 0.73)).b;
    float smallPatch = texture(tNoise, w / 11.0 + vec2(0.54, 0.12)).r;
    alb *= mix(vec3(0.86, 0.94, 0.90), vec3(1.10, 1.04, 0.88), smoothstep(0.2, 0.8, broad));
    alb *= 0.94 + 0.12 * smallPatch;
    if (type == 5 && garden < 0.5) {
        float grey = dot(alb, vec3(0.299, 0.587, 0.114));
        alb = mix(alb, vec3(grey) * vec3(1.03, 1.0, 0.78), 0.18);
    }
    alb *= 0.88 + 0.24 * nz;
    float ao = 1.0 - vA.w * 0.45;
    float lod = clamp(dist / 160.0, 0.0, 1.0);
    vec3 Nn = dist < 150.0 ? perturb(N, vP, uv, mix(nrm, vec2(0.5), lod), 0.45) : N;
    wetten(alb, rough, spec, porous, N.y, 0.0);
    float sh = shadowAt(vP, N);
    vec3 col = shade(vP, Nn, V, alb, rough, spec, ao, 0.0, sh);
    oC = vec4(fogApply(col, vP, V), 1.0);
}
