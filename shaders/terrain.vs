layout(location = 0) in vec3 aP;
layout(location = 1) in vec4 aN;
layout(location = 2) in vec4 aA;
uniform vec4 uOff;   /* chunk corner relative to the render origin; w: lift */
uniform vec4 uFar;   /* x: 1 for the distant ring; yz: corner of the square the chunks cover, w: its size */
out vec3 vP; out vec3 vN; out vec4 vA; out vec3 vW;
void main() {
    vec3 P = aP + uOff.xyz; P.y += uOff.w;
    /* the far ring steps out of the way wherever the chunks have the ground (lakes, brooks and cuttings show) */
    if (uFar.x > 0.5) { vec2 q = P.xz - uFar.yz; if (all(greaterThan(q, vec2(8.0))) && all(lessThan(q, vec2(uFar.w - 8.0)))) P.y -= 80.0; }
    vP = P; vN = aN.xyz; vA = aA;
    vW = vec3(P.x + uOrg.x, P.y, P.z + uOrg.y);
    gl_Position = uVP * vec4(P, 1.0);
}
