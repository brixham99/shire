in vec3 vP; in vec3 vN; in vec2 vUV; in vec4 vC; flat in vec4 vM; in float vWind;
layout(location = 0) out vec4 oC;
uniform vec4 uPaint; uniform vec4 uLampA; uniform vec4 uLampB; uniform vec4 uMode;
void main() {
    vec3 N = normalize(vN); if (!gl_FrontFacing) N = -N;
    vec3 V = normalize(uCam.xyz - vP);
    vec3 R = reflect(-V, N);
    float ext = smoothstep(0.4, 0.8, uMode.y);   /* 1.0 outside, 0.0 inside cockpit */
    float ndv = max(dot(N, V), 0.0);
    float fr = mix(ext > 0.5 ? 0.16 : 0.06, 0.92, pow(1.0 - ndv, 3.6));
    vec3 skyR = skyCol(R);
    vec3 gndR = mix(uHor.rgb * 0.30, vec3(0.04, 0.06, 0.035) * (0.4 + 0.6 * uSun.w), clamp(-R.y * 3.0, 0.0, 1.0));
    vec3 refl = R.y >= 0.0 ? skyR : mix(skyR * 0.55, gndR, clamp(-R.y * 4.0, 0.0, 1.0));
    float sh = shadowAt(vP, N);
    vec3 H = normalize(uSun.xyz + V);
    float sp = pow(max(dot(N, H), 0.0), 140.0) * 0.12 * sh;
    vec3 baseTint = vec3(0.008, 0.011, 0.016);
    vec3 col = baseTint + refl * fr * mix(0.28, 0.14, ext) + uSunCol.rgb * sp;
    if (ext > 0.5 && vUV.y > 1.5) {
        float roof = clamp(vUV.y - 2.0, 0.0, 1.0);
        float u = vUV.x;
        col = baseTint + refl * fr * mix(0.19, 0.34, roof) + uSunCol.rgb * sp;
        float division = 1.0 - smoothstep(0.0025, 0.0055, abs(u - 0.455));
        float rearDivision = 1.0 - smoothstep(0.0025, 0.0055, abs(u - 0.192));
        col *= 1.0 - 0.82 * max(division, rearDivision) * smoothstep(0.35, 0.65, roof);
    }
    float aOut = 0.992;   /* near-opaque glossy black privacy glass */
    float aIn  = clamp(0.30 + fr * 0.42, 0.0, 0.82) * uMode.y;
    float a = mix(aIn, aOut, ext);
    if (ext < 0.5) {
        /* Clear interior glazing; only a gentle tint at the upper edge of the panoramic roof. */
        float top = smoothstep(0.72, 1.0, gl_FragCoord.y / max(uRes.z, 1.0));
        col = vec3(0.010, 0.016, 0.024);
        a = 0.018 + 0.20 * top;
    }
    oC = vec4(fogApply(col, vP, V) * a, a);
}
