in vec2 vUV;
layout(location = 0) out vec4 oC;
void main() {
    vec2 ndc = vUV * 2.0 - 1.0;
    vec4 p = uIVP * vec4(ndc, 1.0, 1.0); vec3 d = normalize(p.xyz / p.w - uCam.xyz);
    vec3 c = skyCol(d);
    float t = uCam.w;
    /* sun disc and moon */
    float sd = dot(d, uSunD.xyz);
    c += uSunCol.rgb * smoothstep(0.9997, 0.99985, sd) * 30.0 * uSunD.w * (1.0 - uSky.w * 0.85);
    float md = dot(d, uMoon.xyz);
    c += vec3(0.9, 0.92, 1.0) * smoothstep(0.99975, 0.9999, md) * uMoon.w * 2.0 * (1.0 - uSky.w * 0.8);
    c += vec3(0.4, 0.45, 0.6) * pow(max(md, 0.0), 300.0) * uMoon.w * 0.2;
    /* stars */
    if (uMisc.x > 0.05 && d.y > 0.0) {
        vec3 sdir = d * 300.0; vec2 cell = floor(sdir.xz / (sdir.y + 40.0) * 90.0);
        float h = hash12(cell); vec2 f = fract(sdir.xz / (sdir.y + 40.0) * 90.0) - 0.5;
        float star = step(0.985, h) * smoothstep(0.12, 0.0, length(f)) * (0.5 + 0.5 * sin(t * 3.0 + h * 50.0));
        c += vec3(star) * uMisc.x * (1.0 - uSky.w) * 1.4;
    }
    /* clouds: two drifting layers projected on a dome */
    if (d.y > -0.02) {
        float wy = max(d.y, 0.02) + 0.08;
        vec2 cp = d.xz / wy;
        vec2 drift = vec2(t * 0.004, t * 0.0015) * (0.5 + uWx.w);
        float n = texture(tNoise, cp * 0.12 + drift).r * 0.6 + texture(tNoise, cp * 0.37 + drift * 1.7).g * 0.3 + texture(tNoise, cp * 1.1 + drift * 2.3).r * 0.1;
        float cov = uSky.w;
        float n2 = texture(tNoise, cp * 0.23 + drift * 1.3 + vec2(0.19, 0.47)).b;
        n = clamp((n - 0.48) * 1.18 + 0.48 + (n2 - 0.5) * 0.10, 0.0, 1.0);
        float dens = smoothstep(1.0 - cov * 0.95 - 0.10, 1.0 - cov * 0.95 + 0.22, n);
        float above = texture(tNoise, cp * 0.12 + drift + vec2(0.025, 0.045)).r;
        float thick = smoothstep(0.3, 1.0, n * 0.65 + above * 0.35) * cov;
        vec3 lit = mix(vec3(1.0), uSunCol.rgb * 0.8 + uSky.rgb, 0.5) * (0.5 + 0.6 * uSun.w);
        vec3 dark = mix(uHor.rgb * 0.55, vec3(0.25, 0.27, 0.3) * (0.2 + 0.8 * uSun.w), cov);
        float sdot = max(dot(d, uSunD.xyz), 0.0);
        vec3 cc = mix(lit, dark, thick * 0.9) + uSunCol.rgb * pow(sdot, 6.0) * 0.6 * uSunD.w * (1.0 - thick);
        cc = mix(cc, uHor.rgb, smoothstep(0.25, 0.0, d.y) * 0.7);
        c = mix(c, cc, dens * smoothstep(-0.02, 0.06, d.y));
        /* lightning flicker inside the cloud deck */
        c += vec3(0.7, 0.75, 1.0) * uMisc.w * dens;
    }
    /* fog swallows the horizon */
    float f = 1.0 - exp(-uHor.w * 900.0 * exp(-max(d.y, 0.0) * 18.0));
    c = mix(c, uFog.rgb, clamp(f, 0.0, 1.0));
    oC = vec4(c, 1.0);
}
