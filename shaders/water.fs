in vec3 vP; in vec3 vN; in vec2 vUV; in vec4 vC; flat in vec4 vM; in float vWind;
layout(location = 0) out vec4 oC;
uniform vec4 uPaint; uniform vec4 uLampA; uniform vec4 uLampB; uniform vec4 uMode;
void main() {
    vec3 V = normalize(uCam.xyz - vP);
    vec2 W = vP.xz + uOrg.xy;
    float t = uCam.w;
    float flow = vC.g;
    float wd = length(uCam.xyz - vP);
    float detail = 1.0 - smoothstep(18.0, 95.0, wd);
    vec2 wr = vec2(W.x * 0.8 - W.y * 0.6, W.x * 0.6 + W.y * 0.8);
    vec4 n1 = texture(tNoise, W / 27.0 + vec2(t * 0.008, t * 0.006));
    vec4 n2 = texture(tNoise, wr / 12.0 + vec2(-t * 0.012, t * 0.009));
    vec2 g = (n1.rg - 0.5) * (0.055 + uWx.w * 0.04)
           + (n2.gr - 0.5) * vec2(-1.0, 1.0) * (0.035 + 0.045 * detail + flow * 0.02);
    vec3 N = normalize(vec3(g.x, 1.0, g.y));
    /* rain rings */
    if (uWx.y > 0.05) {
        vec2 c = floor(W * 2.0); float h = hash12(c); float tt = fract(t * 1.1 + h);
        vec2 f = fract(W * 2.0) - 0.5 + (vec2(hash12(c + 7.0), hash12(c + 3.0)) - 0.5) * 0.4;
        float r = length(f); float ring = sin((r - tt * 0.5) * 60.0) * smoothstep(0.5, 0.0, r) * (1.0 - tt) * step(h, uWx.y * 0.7);
        N = normalize(N + vec3(f.x, 0.0, f.y) * ring * 0.6);
    }
    vec3 R = reflect(-V, N);
    float fr = mix(0.06, 0.92, pow(1.0 - max(V.y, 0.0), 3.6));
    vec3 deep = vC.r > 0.5 ? vec3(0.018, 0.044, 0.058) : vec3(0.030, 0.044, 0.038);
    vec3 body = deep * (uSunCol.rgb * max(uSun.y, 0.0) * 1.2 + uSky.rgb * 1.45);
    float sh = shadowAt(vP, vec3(0, 1, 0));
    /* low reflections pick up the far bank (hedges and trees), higher ones the sky */
    vec3 bank = vec3(0.035, 0.05, 0.03) * (uSky.rgb * 1.4 + uSunCol.rgb * 0.25 * max(uSun.y, 0.0));
    vec3 calmR = reflect(-V, vec3(0.0, 1.0, 0.0));
    vec3 rr = normalize(mix(calmR, R, 0.7));
    rr.y = abs(rr.y);
    vec3 refl = mix(bank, skyCol(rr) * vec3(0.85, 0.92, 1.0), smoothstep(-0.01, 0.15, rr.y));
    refl = mix(refl, uFog.rgb, clamp(uHor.w * 90.0, 0.0, 0.85));
    vec3 H = normalize(uSun.xyz + V);
    float sp = pow(max(dot(N, H), 0.0), 400.0) * 10.0 * sh;
    vec3 col = mix(body, refl, fr) + uSunCol.rgb * sp + headlights(vP, N) * 0.05;
    oC = vec4(fogApply(col, vP, V), 1.0);
}
