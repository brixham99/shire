in vec3 vP; in vec3 vN; in vec2 vUV; in vec4 vC; flat in vec4 vM; in float vWind;
layout(location = 0) out vec4 oC;
uniform vec4 uPaint;   /* rgb, w > 0: override painted panels */
uniform vec4 uLampA;   /* head, tail, brake, reverse */
uniform vec4 uLampB;   /* drl, indicator, screen, interior light */
uniform vec4 uMode;    /* x: road strip, y: glass pass */
void main() {
    int layer = int(vM.x + 0.5), mat = int(vM.y + 0.5);
    float emis = vM.w / 255.0;
    vec3 N = normalize(vN); if (!gl_FrontFacing && (mat == 1 || mat == 8 || mat == 7)) N = -N;
    vec3 V = normalize(uCam.xyz - vP);
    float dist = length(uCam.xyz - vP);
    vec2 uv = vUV;
#ifdef TREE
#ifndef CARDS
    if (mat == 1) {   /* dense, seamlessly tiled leaves fill the solid crown */
        vec3 an = abs(normalize(cross(dFdx(vP), dFdy(vP))));
        vec3 wp = vP + vec3(uOrg.x, 0.0, uOrg.y);
        uv = (an.y >= an.x && an.y >= an.z ? wp.xz : (an.x >= an.z ? wp.zy : wp.xy)) / 3.2;
        layer = 6;
    }
#endif
#endif
    vec4 a = texture(tAlb, vec3(uv, float(layer)));
#ifdef CARDS
    if (a.a < 0.5) discard;   /* discard before detail fetch and lighting: cuts alpha-overdraw cost in woodland */
#endif
#ifdef TREE
    {   /* trees: a lean foliage path (they are drawn in their thousands, with plenty of overdraw) */
        vec3 alb = a.rgb * vC.rgb * 1.3;
        if (mat == 1) { alb = a.rgb * vC.rgb * 2.7 + vC.rgb * 0.10; }
#ifndef CARDS
        if (mat == 1 || mat == 8) {   /* dappled light through the canopy */
            float dpl = texture(tNoise, (vP.xz + uOrg.xy) / 2.3 + vP.y * 0.21).r;
            alb *= mix(0.62, 1.28, smoothstep(0.28, 0.74, dpl));
        }
#endif
        alb *= mix(1.0, 0.7, uWx.z * step(0.5, N.y));
        float leaf = (mat == 1 || mat == 8) ? 1.0 : 0.0;
        alb *= mix(1.0, mix(0.72, 1.08, smoothstep(-0.85, 0.75, N.y)), leaf);
        float ndl = max(dot(N, uSun.xyz), 0.0), back = max(-dot(N, uSun.xyz), 0.0) * 0.6 * leaf;
#ifdef CARDS
        float sh = dist < 24.0 ? shadowAt(vP, N) : 1.0;
        float ao = 0.85;
#else
        float sh = dist < 52.0 ? shadowAt(vP, N) : 1.0;
        float ao = 0.7 + 0.3 * texture(tDet, vec3(uv, float(layer))).b;
#endif
        vec3 amb = uSky.rgb * (0.6 + 0.4 * N.y) * 0.85 + uHor.rgb * 0.25 * (1.0 - abs(N.y));
        vec3 col = alb * (uSunCol.rgb * sh * (ndl + back * 0.55) + amb * ao + headlights(vP, N));
        oC = vec4(fogApply(col, vP, V), 1.0);
        return;
    }
#endif
    vec4 d = texture(tDet, vec3(uv, float(layer)));
    vec3 alb = a.rgb * vC.rgb * 1.3;
    float rough = 0.8, spec = 0.15, ao = d.b, trans = 0.0, porous = 1.0, strength = 0.8;
    vec3 add = vec3(0.0);
    if (mat == 1 || mat == 8 || mat == 7) { trans = 0.6; rough = 0.75; spec = 0.2; }
    if (mat == 8) strength = 0.0;
    if (mat == 1) { float cov = smoothstep(0.2, 0.7, a.a); alb = mix(vC.rgb * 0.5, a.rgb * vC.rgb * 1.9, cov); ao = 0.7 + 0.3 * cov; strength = 0.0; }
    if (mat == 4) {   /* car paint: deep colour, clear coat */
        alb = (uPaint.w > 0.0 ? uPaint.rgb : vC.rgb) * 0.78; rough = 0.30; spec = 0.55; ao = 1.0; strength = 0.0; porous = 0.0;
    } else if (mat == 5 || mat == 12) { alb = vC.rgb; rough = 0.18; spec = 1.0; ao = 1.0; strength = 0.0; porous = 0.0; }
    else if (mat == 10) { alb = vec3(0.025); rough = 0.7; spec = 0.2; ao = 1.0; strength = 0.0; }
    else if (mat == 0 && layer == 0 && a.r > 0.0) { }
    if (layer == 0 && mat != 4) { alb = vC.rgb; ao = 1.0; strength = 0.0; }
    if (layer == 6) {   /* hedgerow: broad colour patches and a darker, damper base */
        vec2 Wp = vP.xz + uOrg.xy;
        float m1 = texture(tNoise, Wp / 9.0).r;
        float m2 = texture(tNoise, Wp / 3.4 + vec2(0.37, 0.11)).g;
        float macro = smoothstep(0.25, 0.78, m1 * 0.62 + m2 * 0.38);
        alb *= mix(vec3(0.62, 0.70, 0.52), vec3(1.18, 1.12, 0.78), macro);
        float base = 1.0 - smoothstep(0.15, 1.35, vP.y);
        alb *= mix(1.0, 0.55, base);
    }
    if (layer == 5) {
        vec2 Wp = vP.xz + uOrg.xy;
        float h1 = texture(tNoise, Wp / 6.5 + vP.y * 0.17).r;
        float h2 = texture(tNoise, Wp / 2.1 - vP.y * 0.31).g;
        float pocket = smoothstep(0.22, 0.78, h1 * 0.65 + h2 * 0.35);
        alb *= mix(vec3(0.66, 0.72, 0.62), vec3(1.16, 1.14, 0.92), pocket);
        trans = 0.22;
    }
    if (layer == 14) {   /* softly weathered lime render */
        float plaster = texture(tNoise, uv * 0.18).r;
        vec3 soft = mix(a.rgb, vec3(0.88, 0.865, 0.81), 0.78) * (0.91 + 0.12 * plaster);
        alb = soft * vC.rgb * 1.3;
        strength = 0.12; ao = 1.0;
    } else if (layer == 9) { /* softened rubble limestone: smaller, less exaggerated joints */
        vec4 st = texture(tAlb, vec3(uv * 2.0, 9.0));
        vec3 stone = mix(st.rgb, vec3(0.55, 0.535, 0.49), 0.48);
        alb = stone * vC.rgb * 1.3;
        strength = 0.22; ao = 0.94;
    } else if (layer == 3) {
        alb = mix(alb, vec3(dot(alb, vec3(0.299, 0.587, 0.114))), 0.18);
        strength = 0.35;
    } else if (layer == 4) {
        strength = 0.35;
    }
    if (layer == 8 || layer == 15 || layer == 16) {
        vec2 wp = vP.xz + uOrg.xy;
        float weather = texture(tNoise, wp / 5.5 + vec2(vP.y * .13, -.21)).r;
        float fine = texture(tNoise, uv * .37).g;
        alb *= mix(.79, 1.12, smoothstep(.22, .78, weather)) * mix(.93, 1.05, fine);
        strength *= .55;
    } else if (layer == 13) {
        vec2 wp = vP.xz + uOrg.xy;
        float lichen = texture(tNoise, wp / 3.7 + vP.y * .29).g;
        alb *= mix(vec3(.80, .82, .76), vec3(1.10, 1.06, .94), lichen);
        strength *= .65;
    } else if (layer == 4) {
        float grain = texture(tNoise, uv * vec2(.18, 1.8)).r;
        alb *= mix(.82, 1.10, grain);
    }
    if (layer == 19) {
        alb = a.rgb * vC.rgb; rough = 0.30; spec = 0.25; ao = 1.0; strength = 0.0; porous = 0.0;
        /* number-plate illumination when the vehicle's lights are on */
        add = alb * clamp(max(uLampB.x, uLampA.x), 0.0, 1.0) * uMisc.x * 0.65;
    }
    if (mat == 6) {   /* lamps: which group and how bright */
        int g = int(emis * 255.0 + 0.5);
        float on = g == 1 ? uLampA.x : g == 2 ? uLampA.y : g == 3 ? uLampA.z : g == 4 ? uLampA.w : g == 5 ? uLampB.x : g == 6 ? uLampB.y : g == 7 ? uLampB.z : 0.0;
        alb = vC.rgb * 0.25; rough = 0.25; spec = (g == 2 || g == 3) ? 0.12 : 1.0; ao = 1.0; strength = 0.0;
        add = vC.rgb * on * (g == 7 ? 0.55 : g == 1 ? 3.8 : g == 5 ? 2.6 : 3.2);
        porous = 0.0;
    }
    if (mat == 11) {   /* cottage windows: dark glass by day, warm lamplight at night */
        alb = vec3(0.05, 0.06, 0.07); rough = 0.08; spec = 1.2; strength = 0.0; porous = 0.0;
        add = vec3(1.0, 0.62, 0.3) * step(0.45, emis) * uMisc.x * 2.2 * (0.7 + 0.6 * emis);
    }
    if (mat == 13) {   /* pub sign lanterns: warm light only at night */
        alb = pow(max(alb, vec3(0.0)), vec3(1.65));
        add = alb * vec3(1.0, 0.90, 0.74) * emis * uMisc.x * 0.43;
        rough = 0.65; spec = 0.04; porous = 0.15; strength = 0.0; ao = 1.0;
    }
    if (mat == 2) add = vC.rgb * emis * 6.0;
    if (uMode.z > 0.5 && !gl_FrontFacing) { alb = vec3(0.045, 0.043, 0.04); rough = 0.9; spec = 0.05; N = -N; strength = 0.0; add = vec3(0.0); mat = 0; }
#ifdef TREE
    vec3 Nn = N;   /* leaf blobs: the albedo texture carries the detail */
#else
    vec3 Nn = strength > 0.0 && dist < 70.0 ? perturb(N, vP, uv, d.rg, strength) : N;
#endif
    if (uMode.x > 0.5) { }
    wetten(alb, rough, spec, porous, N.y, 0.0);
    float sh = shadowAt(vP, N);
    vec3 col = shade(vP, Nn, V, alb, rough, spec, ao, trans, sh);
    if (mat == 4 || mat == 5 || mat == 12 || mat == 11) {   /* reflections of the sky */
        vec3 R = reflect(-V, Nn);
        float fr = mix(mat == 4 ? 0.04 : 0.3, 1.0, pow(1.0 - max(dot(Nn, V), 0.0), 5.0)) * (mat == 4 ? 0.7 : 1.0);
        if (mat == 4) {
            float horizon = exp(-pow((R.y - 0.10) * 5.0, 2.0));
            vec3 env = R.y >= 0.0 ? skyCol(R) : mix(uHor.rgb, vec3(0.05, 0.065, 0.04), clamp(-R.y * 4.0, 0.0, 1.0)) * 0.65;
            col += env * (fr * 0.85 + 0.025) * mix(0.65, 1.0, sh);
            col += uHor.rgb * horizon * 0.035 * (0.3 + 0.7 * sh);
        } else {
            col += skyCol(R) * fr * (R.y > 0.0 ? mix(0.5, 1.0, sh) : 0.15) * 0.8;
        }
    }
    col += add;
    oC = vec4(fogApply(col, vP, V), 1.0);
}
