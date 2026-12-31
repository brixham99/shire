layout(location = 0) in vec3 aP;
layout(location = 1) in vec3 aN;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec4 aC;
layout(location = 4) in vec4 aM;
#ifdef TREE
layout(location = 5) in vec4 iP;   /* x y z scale */
layout(location = 6) in vec4 iR;   /* yaw, hue, 0, 0 */
#else
uniform mat4 uModel;
#endif
out vec3 vP; out vec3 vN; out vec2 vUV; out vec4 vC; flat out vec4 vM; out float vWind;
void main() {
    vec3 p = aP, n = aN;
#ifdef TREE
    float c = cos(iR.x), s = sin(iR.x);
    float tv = fract(sin(iR.x * 17.13 + 1.7) * 437.585);
    float tw = fract(tv * 7.31 + .37);
    float crownBlend = smoothstep(1.5, 6.0, aP.y);
    vec3 ap = aP;
    ap.xz *= mix(1.0, mix(0.88, 1.13, tv), crownBlend);
    ap.y *= mix(0.92, 1.08, tw);
    ap.x += (tv - 0.5) * 0.65 * crownBlend;
    ap.z += (tw - 0.5) * 0.50 * crownBlend;
    p = vec3(ap.x * c + ap.z * s, ap.y, -ap.x * s + ap.z * c) * iP.w;
    n = vec3(n.x * c + n.z * s, n.y, -n.x * s + n.z * c);
    vec3 P = p + iP.xyz;
    float hue = iR.y;
    vec3 treeTint = hue < 0.5
          ? mix(vec3(0.88, 1.02, 1.02), vec3(1.0), hue * 2.0)
          : mix(vec3(1.0), vec3(1.16, 1.02, 0.73), (hue - 0.5) * 2.0);
    vC = vec4(aC.rgb * treeTint, aC.a);
#else
    vec3 P = (uModel * vec4(p, 1.0)).xyz;
    n = mat3(uModel) * n;
    vC = aC;
#endif
    float wind = aM.z / 255.0;
    if (int(aM.y + 0.5) == 13) {
        P = pubSwing(P, aUV, wind);
    } else if (wind > 0.0) {
        float t = uCam.w, ws = 0.25 + uWx.w;
        vec3 W = P + vec3(uOrg.x, 0.0, uOrg.y);
        float ph = W.x * 0.13 + W.z * 0.11;
        P.x += sin(t * 1.7 + ph) * wind * 0.09 * ws + sin(t * 4.3 + ph * 3.0) * wind * 0.03 * ws;
        P.z += cos(t * 1.3 + ph) * wind * 0.07 * ws;
    }
    vP = P; vN = n; vUV = aUV; vM = aM; vWind = wind;
    gl_Position = uVP * vec4(P, 1.0);
}
