in vec2 vUV;
layout(location = 0) out vec4 oC;
uniform sampler2D tScene; uniform sampler2D tB1; uniform sampler2D tB2;
uniform vec4 uPost;    /* exposure, bloom, drops, wiper angle */
uniform vec4 uPost2;   /* fade, wiper on, vignette, 0 */
vec3 aces(vec3 x) { return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
void main() {
    vec2 uv = vUV;
    vec2 off = vec2(0.0);
    /* raindrops on the windscreen (cockpit) or the lens (chase), cleared by the wiper sweep */
    if (uPost.z > 0.0) {
        vec2 g = uv * vec2(uRes.w, 1.0) * 14.0; vec2 c = floor(g); vec2 f = fract(g) - 0.5;
        float h = hash12(c);
        vec2 o = (vec2(hash12(c + 11.0), hash12(c + 37.0)) - 0.5) * 0.6;
        float r = 0.08 + 0.17 * hash12(c + 5.0);
        float life = fract(uCam.w * 0.15 + h);
        float age = life;
        if (uPost2.y > 0.5) {
            /* the wiper sweeps an arc from the bottom: drops behind it are fresh */
            vec2 sp = (uv - vec2(0.5, -0.25)) * vec2(uRes.w, 1.0);
            float a = atan(sp.x, sp.y);
            float sweep = uPost.w;   /* -1..1 */
            age = fract(life - max(0.0, 1.0 - abs(a - sweep * 1.2)) * 0.0);
            float since = fract((a / 2.4 + 0.5) - sweep * 0.5);
            age = since;
        }
        float vis = step(h, uPost.z) * smoothstep(1.0, 0.6, age);
        float dd = length(f - o);
        float drop = smoothstep(r, r * 0.6, dd) * vis;
        off = (f - o) * drop * 0.012;
    }
    vec2 suv = (uv + off) * uRes.x;
    vec3 c = texture(tScene, suv).rgb;
    c += texture(tB1, uv).rgb * uPost.y * 0.6 + texture(tB2, uv).rgb * uPost.y * 0.9;
    c *= uPost.x;
    c = aces(c);
    c = pow(c, vec3(1.0 / 2.2));
    vec2 q = uv - 0.5; c *= 1.0 - dot(q, q) * uPost2.z;
    c *= uPost2.x;
    /* Lightweight directional edge smoothing for shallow roof rails and other silhouettes. */
    {
        vec2 tx = vec2(uRes.x / max(uRes.y, 1.0), uRes.x / max(uRes.z, 1.0));
        const vec3 lw = vec3(0.299, 0.587, 0.114);
        vec3 rgbM = texture(tScene, suv).rgb;
        vec3 rgbN = texture(tScene, suv + vec2(0.0, tx.y)).rgb;
        vec3 rgbS = texture(tScene, suv - vec2(0.0, tx.y)).rgb;
        vec3 rgbE = texture(tScene, suv + vec2(tx.x, 0.0)).rgb;
        vec3 rgbW = texture(tScene, suv - vec2(tx.x, 0.0)).rgb;
        float lM = dot(rgbM, lw), lN = dot(rgbN, lw), lS = dot(rgbS, lw);
        float lE = dot(rgbE, lw), lW = dot(rgbW, lw);
        float lMin = min(lM, min(min(lN, lS), min(lE, lW)));
        float lMax = max(lM, max(max(lN, lS), max(lE, lW)));
        float contrast = lMax - lMin;
        if (contrast > max(0.0312, lMax * 0.125)) {
            /* Blend along the edge and soften the transition to the contrasting neighbour. */
            vec2 g = vec2(lE - lW, lN - lS);
            float crossN, crossP;
            float vy = abs(lN - lS) + abs(lN + lS - 2.0 * lM) * 0.5;
            float vx = abs(lE - lW) + abs(lE + lW - 2.0 * lM) * 0.5;
            vec3 other;
            if (vy >= vx) {
                other = abs(lN - lM) > abs(lS - lM) ? rgbN : rgbS;
                crossN = lN; crossP = lS;
            } else {
                other = abs(lE - lM) > abs(lW - lM) ? rgbE : rgbW;
                crossN = lE; crossP = lW;
            }
            vec2 tangent = vy >= vx ? vec2(tx.x, 0.0) : vec2(0.0, tx.y);
            float slope = vy >= vx
                ? -g.x / (abs(g.y) > 1e-5 ? g.y : (g.y < 0.0 ? -1e-5 : 1e-5))
                : -g.y / (abs(g.x) > 1e-5 ? g.x : (g.x < 0.0 ? -1e-5 : 1e-5));
            slope = clamp(slope, -1.0, 1.0);
            vec2 dir = tangent * 1.5 + (vy >= vx ? vec2(0.0, tx.y) : vec2(tx.x, 0.0)) * slope * 1.5;
            vec3 along = 0.5 * (texture(tScene, suv + dir).rgb + texture(tScene, suv - dir).rgb);
            float local = abs((crossN + crossP) * 0.5 - lM) / max(contrast, 1e-5);
            vec3 m = mix(mix(rgbM, along, 0.55), other, 0.16 + 0.24 * clamp(local * 2.0, 0.0, 1.0));
            m += texture(tB1, uv).rgb * uPost.y * 0.6 + texture(tB2, uv).rgb * uPost.y * 0.9;
            m = aces(m * uPost.x);
            m = pow(m, vec3(1.0 / 2.2));
            m *= 1.0 - dot(q, q) * uPost2.z;
            m *= uPost2.x;
            c = m;
        }
    }
    c += (hash12(gl_FragCoord.xy + fract(uCam.w) * 61.0) - 0.5) / 255.0;
    oC = vec4(c, 1.0);
}
