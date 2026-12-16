in vec3 vP; in vec3 vN; in vec2 vUV; in vec4 vC; flat in vec4 vM; in float vWind;
layout(location = 0) out vec4 oC;
uniform vec4 uPaint; uniform vec4 uLampA; uniform vec4 uLampB; uniform vec4 uMode;
void main() {
    vec3 N = normalize(vN); if (!gl_FrontFacing) N = -N;
    vec3 V = normalize(uCam.xyz - vP);
    vec3 R = reflect(-V, N);
    float fr = mix(0.08, 1.0, pow(1.0 - max(dot(N, V), 0.0), 5.0));
    vec3 refl = skyCol(R) * (R.y < 0.0 ? 0.3 : 1.0);
    float sh = shadowAt(vP, N);
    vec3 H = normalize(uSun.xyz + V);
    float sp = pow(max(dot(N, H), 0.0), 300.0) * 6.0 * sh;
    vec3 col = vC.rgb * 0.02 + refl * fr + uSunCol.rgb * sp;
    float a = clamp(0.62 + fr * 0.35, 0.0, 0.97) * uMode.y;
    oC = vec4(fogApply(col, vP, V) * a, a);
}
