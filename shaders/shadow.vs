layout(location = 0) in vec3 aP;
layout(location = 4) in vec4 aM;
layout(location = 2) in vec2 aUV;
#ifdef TREE
layout(location = 5) in vec4 iP;
layout(location = 6) in vec4 iR;
#else
uniform mat4 uModel;
#endif
uniform mat4 uSM;
void main() {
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
    vec3 P = vec3(ap.x * c + ap.z * s, ap.y, -ap.x * s + ap.z * c) * iP.w + iP.xyz;
#else
    vec3 P = (uModel * vec4(aP, 1.0)).xyz;
#endif
    if (int(aM.y + 0.5) == 13) P = pubSwing(P, aUV, aM.z / 255.0);
    gl_Position = uSM * vec4(P, 1.0);
}
