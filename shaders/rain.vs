/* rain streaks: a box of drops that follows the camera, entirely procedural */
uniform vec4 uRain;   /* count, box size, streak length, alpha */
out float vA;
void main() {
    int id = gl_VertexID >> 1, end = gl_VertexID & 1;
    float h1 = fract(sin(float(id) * 12.9898) * 43758.5453), h2 = fract(sin(float(id) * 78.233) * 12543.21), h3 = fract(sin(float(id) * 39.425) * 24634.6345);
    float B = uRain.y, t = uCam.w;
    vec3 wind = vec3(uWx.w * 2.5, -9.0, uWx.w * 1.2);
    vec3 base = vec3(h1, h2, h3) * B;
    vec3 p = base + wind * t * (0.9 + h1 * 0.2);
    vec3 cam = uCam.xyz + vec3(uOrg.x, 0.0, uOrg.y);
    p = mod(p - cam + B * 0.5, B) - B * 0.5 + uCam.xyz;
    vec3 P = p - normalize(wind) * uRain.z * float(end);
    vA = uRain.w * (0.5 + 0.5 * h3) * (end == 0 ? 1.0 : 0.0);
    gl_Position = uVP * vec4(P, 1.0);
}
