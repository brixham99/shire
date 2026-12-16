in vec2 vUV;
layout(location = 0) out vec4 oC;
uniform sampler2D tSrc;
void main() { vec2 uv = vUV * uRes.x; vec3 c = texture(tSrc, uv).rgb; float l = dot(c, vec3(0.3, 0.5, 0.2)); oC = vec4(c * smoothstep(1.0, 3.0, l), 1.0); }
