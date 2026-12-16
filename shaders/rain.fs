in float vA;
layout(location = 0) out vec4 oC;
void main() { vec3 c = (uSky.rgb * 0.8 + uHor.rgb * 0.5 + uSunCol.rgb * 0.2) * 1.3 + vec3(0.03); oC = vec4(c * vA, vA); }
