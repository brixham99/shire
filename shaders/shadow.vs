layout(location = 0) in vec3 aP;
layout(location = 4) in vec4 aM;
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
    vec3 P = vec3(aP.x * c + aP.z * s, aP.y, -aP.x * s + aP.z * c) * iP.w + iP.xyz;
#else
    vec3 P = (uModel * vec4(aP, 1.0)).xyz;
#endif
    gl_Position = uSM * vec4(P, 1.0);
}
