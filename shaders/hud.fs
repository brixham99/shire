in vec2 vUV; in vec4 vC;
layout(location = 0) out vec4 oC;
uniform sampler2D tFont;
void main() { float a = vUV.x < 0.0 ? 1.0 : texture(tFont, vUV).r; oC = vec4(vC.rgb, vC.a * a); }
