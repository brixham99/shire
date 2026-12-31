in vec3 vP; in vec3 vN; in vec2 vUV; in vec4 vC; flat in vec4 vM; in float vWind;
layout(location = 0) out vec4 oC;
uniform vec4 uPaint; uniform vec4 uLampA; uniform vec4 uLampB; uniform vec4 uMode;
void main() {
    vec3 N = normalize(vN);
    vec3 V = normalize(uCam.xyz - vP);
    float dist = length(uCam.xyz - vP);
    vec2 W = vP.xz + uOrg.xy;
    vec2 tuv = vP.xz / 3.5;
    vec4 a = texture(tAlb, vec3(tuv, 10.0)), d = texture(tDet, vec3(tuv, 10.0));
    float lane = vC.r, gmid = vC.g, junc = vC.b;
    float hw = vM.w / 255.0 * 4.0;
    float u = vUV.x, s = vUV.y;
    float nz = texture(tNoise, W / 9.0).r, nz2 = texture(tNoise, W / 2.7).g, nz3 = texture(tNoise, W / 31.0).b;
    vec4 second = texture(tAlb, vec3(mat2(0.8, -0.6, 0.6, 0.8) * W / 5.3 + vec2(0.37, 0.61), 10.0));
    vec3 aggregate = mix(a.rgb, second.rgb, 0.30);
    vec3 calm = vec3(dot(aggregate, vec3(0.333))) * vec3(1.0, 0.99, 0.96);
    aggregate = mix(aggregate, calm, 0.25);
    aggregate = mix(aggregate, vec3(0.19, 0.188, 0.18), mix(0.15, 0.42, smoothstep(5.0, 70.0, dist)));
    vec3 alb = aggregate * (0.73 + 0.25 * nz3);
    /* patched repairs */
    alb *= mix(1.0, 0.86, smoothstep(0.60, 0.70, texture(tNoise, W / 17.0 + 0.3).g) * 0.8);
    float rough = 0.72, spec = 0.3, ao = 1.0;
    float au = abs(u);
    vec4 gv = texture(tAlb, vec3(W / 2.0, 2.0)); vec4 gr = texture(tAlb, vec3(W / 3.0, 0.0));
    if (junc < 0.5) {
        float edgeN = hw - au + (nz2 - 0.5) * 0.35;
        if (lane > 0.5) {
            /* single track: crumbling edges, and grass up the middle on the quietest lanes */
            alb = mix(gv.rgb * 0.85, alb, smoothstep(-0.05, 0.25, edgeN));
            alb = mix(gr.rgb * 0.85, alb, smoothstep(-0.35, -0.05, edgeN));
            if (gmid > 0.5) { float m = smoothstep(0.42 + nz2 * 0.15, 0.18, au); alb = mix(alb, gr.rgb * vec3(0.9, 1.0, 0.75), m * 0.9); alb = mix(alb, gv.rgb * 0.8, smoothstep(0.65, 0.42, au) * (1.0 - m) * 0.5); }
            /* wheel tracks a touch darker and polished */
            float trk = smoothstep(0.35, 0.0, abs(au - 0.75)); alb *= 1.0 - trk * 0.12; rough -= trk * 0.12;
        } else {
            /* B-road: dashed white centre line, edge lines, worn edges */
            float phase = fract(s / 9.0);
            float fw = max(fwidth(s / 9.0), 0.0001);
            float dash = smoothstep(0.0, fw, phase) * (1.0 - smoothstep(0.33 - fw, 0.33, phase));
            float fu = max(fwidth(u), 0.002);
            float cl = (1.0 - smoothstep(0.06 - fu * 0.5, 0.06 + fu * 0.5, au)) * dash;
            float ed = abs(au - (hw - 0.3));
            float el = (1.0 - smoothstep(0.05 - fu * 0.5, 0.05 + fu * 0.5, ed)) * step(au, hw);
            float wear = 0.55 + 0.45 * smoothstep(0.3, 0.7, nz2);
            alb = mix(alb, vec3(0.82, 0.82, 0.78), (cl + el * 0.8) * wear);
            alb = mix(gv.rgb * 0.82, alb, smoothstep(-0.06, 0.30, edgeN));
            alb = mix(gr.rgb * 0.88, alb, smoothstep(-0.38, -0.04, edgeN));
        }
    }
    /* drains and dips gather puddles */
    float pud = smoothstep(0.58, 0.75, nz) * (0.6 + 0.4 * smoothstep(hw * 0.4, hw, au));
    vec3 Nn = dist < 90.0 ? perturb(N, vP, tuv, d.rg, mix(0.32, 0.10, smoothstep(8.0, 70.0, dist))) : N;
    wetten(alb, rough, spec, 0.3, 1.0, pud);
    float sh = shadowAt(vP, N);
    vec3 col = shade(vP, Nn, V, alb, rough, spec, ao, 0.0, sh);
    /* wet tarmac mirrors the sky and the lamps */
    if (uWx.z > 0.05) {
        vec3 R = reflect(-V, normalize(mix(Nn, N, 0.6)));
        float fr = mix(0.03, 1.0, pow(1.0 - max(dot(N, V), 0.0), 5.0));
        col += skyCol(R) * fr * uWx.z * (0.5 + pud * 1.5) * mix(0.5, 1.0, sh);
    }
    /* rain splashes */
    if (uWx.y > 0.05 && dist < 40.0) {
        vec2 c = floor(W * 3.0); float h = hash12(c); float t = fract(uCam.w * 1.3 + h);
        vec2 f = fract(W * 3.0) - 0.5;
        float ring = smoothstep(0.03, 0.0, abs(length(f) - t * 0.4)) * (1.0 - t) * (1.0 - t) * step(h, uWx.y * 0.35);
        col += skyCol(vec3(0, 1, 0)) * ring * 0.15;
    }
    oC = vec4(fogApply(col, vP, V), 1.0);
}
