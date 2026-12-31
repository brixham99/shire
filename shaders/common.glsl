precision highp float;
precision highp int;
precision mediump sampler2DArray;
layout(std140, binding = 0) uniform Frame {
    mat4 uVP; mat4 uIVP;
    vec4 uCam;     /* camera (render-origin relative), w: time */
    vec4 uSun;     /* direction to the key light (sun, or moon at night), w: day factor */
    vec4 uSunCol;  /* key light colour, w: shadow strength */
    vec4 uSky;     /* zenith colour, w: cloud cover */
    vec4 uHor;     /* horizon colour, w: fog density */
    vec4 uFog;     /* fog colour, w: height falloff */
    vec4 uWx;      /* cloud, rain, wetness, wind */
    vec4 uMisc;    /* night, headlights, hour, lightning */
    vec4 uHL;      /* headlight origin, w: on */
    vec4 uHD;      /* headlight direction, w: high beam */
    vec4 uOrg;     /* render origin x, z (absolute), seed, field-tint strength */
    vec4 uRes;     /* scene scale, width, height, aspect */
    vec4 uSunD;    /* real sun direction, w: sun disc */
    vec4 uMoon;    /* moon direction, w: brightness */
    mat4 uShadow;  /* shadow map matrix */
};
uniform mediump sampler2DArray tAlb;
uniform mediump sampler2DArray tDet;
uniform mediump sampler2D tNoise;
uniform highp sampler2DShadow tShadow;

/* rigid swing of a hanging inn sign; uv stores the board normal and its phase */
vec3 pubSwing(vec3 P, vec2 uv, float w) {
    float a = sin(uCam.w * 1.15 + uv.y) * (0.030 + 0.018 * min(uWx.w, 2.0));
    float d = w * 2.2;
    P.xz += vec2(cos(uv.x), sin(uv.x)) * sin(a) * d;
    P.y += (1.0 - cos(a)) * d;
    return P;
}
float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }

/* the sky seen along a direction (also used for reflections) */
vec3 skyCol(vec3 d) {
    float y = max(d.y, 0.0);
    vec3 c = mix(uHor.rgb, uSky.rgb, sqrt(y) * (1.1 - 0.1 * y));   /* ~ y^0.55 */
    float below = clamp(-d.y * 4.0, 0.0, 1.0);
    c = mix(c, uHor.rgb * 0.75, below);
    float sd = max(dot(d, uSunD.xyz), 0.0);
    float s2 = sd * sd, s4 = s2 * s2, s8 = s4 * s4, s64 = s8 * s8; s64 *= s64; s64 *= s64;
    c += uSunCol.rgb * (s8 * 0.18 + s64 * 0.35) * uSunD.w * (1.0 - uSky.w * 0.7);
    return c;
}
vec3 fogApply(vec3 col, vec3 P, vec3 V) {
    vec3 d = P - uCam.xyz; float dist = length(d);
    float dens = uHor.w, fall = uFog.w;
    /* height fog: thicker in the valleys */
    float h0 = uCam.y, h1 = P.y;
    float k = fall * (h1 - h0);
    float od = dens * dist * exp(-fall * (h0 - uOrg.w * 0.0 - 0.0)) * (abs(k) > 1e-4 ? (1.0 - exp(-k)) / k : 1.0);
    float f = 1.0 - exp(-od);
    vec3 dir = d / max(dist, 1e-3);
    float sd = max(dot(dir, uSunD.xyz), 0.0);
    float sd2 = sd * sd; float sd6 = sd2 * sd2 * sd2;
    vec3 fc = mix(uFog.rgb, uFog.rgb + uSunCol.rgb * 0.35 * uSunD.w, sd6);
    /* aerial perspective toward the horizon colour (only worth the sky lookup at a distance) */
    float a = 1.0 - exp(-dist * 0.00022);
    if (a > 0.008) col = mix(col, skyCol(dir), a * 0.6);
    return mix(col, fc, clamp(f, 0.0, 1.0));
}
float shadowAt(vec3 P, vec3 N) {
    if (uSunCol.w <= 0.0) return 1.0;
    vec4 s = uShadow * vec4(P + N * 0.12, 1.0);
    vec3 c = s.xyz / s.w * 0.5 + 0.5;
    if (any(lessThan(c.xy, vec2(0.01))) || any(greaterThan(c.xy, vec2(0.99))) || c.z > 1.0) return 1.0;
    float b = -0.0008;
    float sh = texture(tShadow, vec3(c.xy, c.z + b));   /* one bilinear PCF tap */
    float edge = smoothstep(0.8, 0.98, max(abs(c.x - 0.5), abs(c.y - 0.5)) * 2.0);
    return mix(mix(1.0, sh, uSunCol.w), 1.0, edge);
}
/* the car's headlights: two spots from the bumper */
vec3 headlights(vec3 P, vec3 N) {
    if (uHL.w <= 0.0) return vec3(0.0);
    vec3 L = P - uHL.xyz; float d = length(L); L /= max(d, 1e-3);
    vec3 fwd = normalize(vec3(uHD.x, 0.0, uHD.z));
    vec3 right = vec3(fwd.z, 0.0, -fwd.x);
    vec3 delta = P - uHL.xyz;
    float forward = dot(delta, fwd);
    float side = dot(delta, right);
    float height = delta.y - forward * uHD.y;
    // A broad, feathered dipped beam. The virtual source behind the bumper
    // avoids an abrupt cut across the road immediately ahead of the car.
    float spread = 2.8 + max(forward, 0.0) * 0.42;
    float x = side / spread * 1.25;
    float cone = exp(-x * x * 0.95);
    float twin = 0.88 + 0.12 * cos(clamp(side / spread, -3.0, 3.0) * 1.6);
    float cut = 1.0 - 0.55 * smoothstep(0.2, 3.5, height);
    float nearRamp = smoothstep(-3.0, 9.0, forward);
    float fall = nearRamp / (1.0 + d * d * 0.0027);
    float ndl = max(dot(N, -L), 0.0) * 0.65 + 0.35;
    float vertical = mix(0.48, 1.0, smoothstep(0.35, 0.85, N.y));
    float energy = cone * twin * cut * fall * ndl * vertical * 1.65 * uHL.w;
    energy = energy / (1.0 + 0.20 * energy);
    vec3 tint = vec3(1.0, 0.95, 0.85);
    return tint * energy;
}
/* lighting: key light (sun or moon) with shadows, sky ambient, ground bounce, headlights */
vec3 shade(vec3 P, vec3 N, vec3 V, vec3 alb, float rough, float spec, float ao, float trans, float shadow) {
    vec3 L = uSun.xyz;
    float ndl = max(dot(N, L), 0.0), back = max(dot(-N, L), 0.0) * trans;
    vec3 key = uSunCol.rgb * shadow;
    vec3 amb = uSky.rgb * (0.6 + 0.4 * N.y) * 0.85 + uHor.rgb * 0.25 * (1.0 - abs(N.y));
    amb += vec3(0.08, 0.09, 0.05) * max(-N.y, 0.0) * uSun.w;
    vec3 H = normalize(L + V);
    rough = clamp(rough, 0.05, 1.0);
    float sh = 2.0 / (rough * rough) - 2.0;
    float fr = mix(0.04, 1.0, pow(clamp(1.0 - dot(H, V), 0.0, 1.0), 5.0));
    float sp = exp2(min(sh, 900.0) * log2(clamp(dot(N, H), 1e-4, 1.0))) * (sh + 8.0) / 25.0 * spec * fr * 3.0;
    vec3 hl = headlights(P, N);
    return alb * (key * (ndl + back * 0.55) + amb * ao + hl) + key * sp * ndl + hl * spec * 0.15;
}
#ifdef FRAG
vec3 perturb(vec3 N, vec3 P, vec2 uv, vec2 nxy, float strength) {
    vec3 dp1 = dFdx(P), dp2 = dFdy(P); vec2 du1 = dFdx(uv), du2 = dFdy(uv);
    vec3 dp2perp = cross(dp2, N), dp1perp = cross(N, dp1);
    vec3 T = dp2perp * du1.x + dp1perp * du2.x, B = dp2perp * du1.y + dp1perp * du2.y;
    float im = inversesqrt(max(max(dot(T, T), dot(B, B)), 1e-12));
    vec2 n = (nxy * 2.0 - 1.0) * strength;
    return normalize(T * im * n.x + B * im * n.y + N * sqrt(max(1.0 - dot(n, n), 0.0)));
}
/* rain on a surface: darker, glossier, and puddles in the dips */
void wetten(inout vec3 alb, inout float rough, inout float spec, float porous, float up, float puddle) {
    float w = uWx.z * smoothstep(0.2, 0.8, up);
    alb *= mix(1.0, 0.55 + 0.25 * (1.0 - porous), w);
    rough = mix(rough, mix(0.18, 0.35, porous), w * 0.8);
    spec = mix(spec, 1.0, w * 0.8);
    float p = clamp(puddle * w * 1.6, 0.0, 1.0);
    alb = mix(alb, alb * 0.35, p); rough = mix(rough, 0.03, p); spec = mix(spec, 1.4, p);
}
#endif
