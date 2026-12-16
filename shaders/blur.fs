in vec2 vUV;
layout(location = 0) out vec4 oC;
uniform sampler2D tSrc; uniform vec2 uDir;
void main() {
    vec2 px = uDir / vec2(textureSize(tSrc, 0));
    vec3 c = texture(tSrc, vUV).rgb * 0.227;
    c += (texture(tSrc, vUV + px * 1.384).rgb + texture(tSrc, vUV - px * 1.384).rgb) * 0.316;
    c += (texture(tSrc, vUV + px * 3.230).rgb + texture(tSrc, vUV - px * 3.230).rgb) * 0.070;
    oC = vec4(c, 1.0);
}
