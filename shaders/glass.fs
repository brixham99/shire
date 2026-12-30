in vec3 vP; in vec3 vN; in vec2 vUV; in vec4 vC; flat in vec4 vM; in float vWind;
layout(location = 0) out vec4 oC;
uniform vec4 uPaint; uniform vec4 uLampA; uniform vec4 uLampB; uniform vec4 uMode;
void main() {
    vec3 N = normalize(vN); if (!gl_FrontFacing) N = -N;
    vec3 V = normalize(uCam.xyz - vP);
    vec3 R = reflect(-V, N);
    float ext = smoothstep(0.4, 0.8, uMode.y);   /* 1.0 outside, 0.0 inside cockpit */
    float ndv = max(dot(N, V), 0.0);
    float fr = mix(ext > 0.5 ? 0.24 : 0.06, 1.0, pow(1.0 - ndv, 3.4));
    vec3 skyR = skyCol(R);
    /* realistic horizon & ground reflection band so dark tinted glass looks glossy from every angle */
    vec3 gndR = mix(uHor.rgb * 0.42, vec3(0.06, 0.08, 0.05) * (0.4 + 0.6 * uSun.w), clamp(-R.y * 3.0, 0.0, 1.0));
    vec3 refl = R.y >= 0.0 ? skyR : mix(skyR * 0.65, gndR, clamp(-R.y * 4.0, 0.0, 1.0));
    float sh = shadowAt(vP, N);
    vec3 H = normalize(uSun.xyz + V);
    float sp = pow(max(dot(N, H), 0.0), 260.0) * 5.5 * sh;
    vec3 baseTint = vec3(0.012, 0.016, 0.022);
    vec3 col = baseTint + refl * fr * mix(0.85, 1.15, ext) + uSunCol.rgb * sp;
    float aOut = clamp(0.93 + fr * 0.06, 0.93, 0.99);   /* near-opaque smoked privacy glass from outside */
    float aIn  = clamp(0.32 + fr * 0.45, 0.0, 0.85) * uMode.y;
    float a = mix(aIn, aOut, ext);
    oC = vec4(fogApply(col, vP, V) * a, a);
}
