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
    /* edge smoothing: follow contrast edges and blend along them so shallow roof rails do not stair-step */
    {
        vec2 tx = vec2(uRes.x / max(uRes.y, 1.0), uRes.x / max(uRes.z, 1.0));
        vec3 rgbM = texture(tScene, suv).rgb;
        vec3 rgbN = texture(tScene, suv + vec2(0.0, tx.y)).rgb;
        vec3 rgbS = texture(tScene, suv - vec2(0.0, tx.y)).rgb;
        vec3 rgbE = texture(tScene, suv + vec2(tx.x, 0.0)).rgb;
        vec3 rgbW = texture(tScene, suv - vec2(tx.x, 0.0)).rgb;
        float lM = dot(rgbM, vec3(0.299, 0.587, 0.114));
        float lN = dot(rgbN, vec3(0.299, 0.587, 0.114));
        float lS = dot(rgbS, vec3(0.299, 0.587, 0.114));
        float lE = dot(rgbE, vec3(0.299, 0.587, 0.114));
        float lW = dot(rgbW, vec3(0.299, 0.587, 0.114));
        float lMin = min(lM, min(min(lN, lS), min(lE, lW)));
        float lMax = max(lM, max(max(lN, lS), max(lE, lW)));
        float contrast = lMax - lMin;
        if (contrast > max(0.0312, lMax * 0.125)) {
            vec3 rgbNW = texture(tScene, suv + vec2(-tx.x, tx.y)).rgb;
            vec3 rgbNE = texture(tScene, suv + vec2( tx.x, tx.y)).rgb;
            vec3 rgbSW = texture(tScene, suv + vec2(-tx.x,-tx.y)).rgb;
            vec3 rgbSE = texture(tScene, suv + vec2( tx.x,-tx.y)).rgb;
            float lNW = dot(rgbNW, vec3(0.299, 0.587, 0.114));
            float lNE = dot(rgbNE, vec3(0.299, 0.587, 0.114));
            float lSW = dot(rgbSW, vec3(0.299, 0.587, 0.114));
            float lSE = dot(rgbSE, vec3(0.299, 0.587, 0.114));
            float edgeH = abs(-2.0*lW + lNW + lSW) + abs(-2.0*lM + lN + lS)*2.0 + abs(-2.0*lE + lNE + lSE);
            float edgeV = abs(-2.0*lN + lNW + lNE) + abs(-2.0*lM + lW + lE)*2.0 + abs(-2.0*lS + lSW + lSE);
            bool horz = edgeH >= edgeV;
            float l1 = horz ? lS : lW;
            float l2 = horz ? lN : lE;
            float g1 = abs(l1 - lM);
            float g2 = abs(l2 - lM);
            bool steep1 = g1 >= g2;
            float gScaled = 0.25 * max(g1, g2);
            float stepLen = horz ? tx.y : tx.x;
            float lLocal;
            if (steep1) { stepLen = -stepLen; lLocal = 0.5*(l1 + lM); }
            else { lLocal = 0.5*(l2 + lM); }
            vec2 uvEdge = suv;
            if (horz) uvEdge.y += stepLen * 0.5;
            else uvEdge.x += stepLen * 0.5;
            vec2 off = horz ? vec2(tx.x, 0.0) : vec2(0.0, tx.y);
            vec2 uv1 = uvEdge - off;
            vec2 uv2 = uvEdge + off;
            float lEnd1 = dot(texture(tScene, uv1).rgb, vec3(0.299, 0.587, 0.114)) - lLocal;
            float lEnd2 = dot(texture(tScene, uv2).rgb, vec3(0.299, 0.587, 0.114)) - lLocal;
            bool done1 = abs(lEnd1) >= gScaled;
            bool done2 = abs(lEnd2) >= gScaled;
            if (!done1) uv1 -= off;
            if (!done2) uv2 += off;
            for (int i = 0; i < 6; i++) {
                if (done1 && done2) break;
                if (!done1) lEnd1 = dot(texture(tScene, uv1).rgb, vec3(0.299, 0.587, 0.114)) - lLocal;
                if (!done2) lEnd2 = dot(texture(tScene, uv2).rgb, vec3(0.299, 0.587, 0.114)) - lLocal;
                done1 = abs(lEnd1) >= gScaled;
                done2 = abs(lEnd2) >= gScaled;
                float q = (i < 2) ? 1.5 : (i < 4 ? 2.0 : 4.0);
                if (!done1) uv1 -= off * q;
                if (!done2) uv2 += off * q;
            }
            float dist1 = horz ? (suv.x - uv1.x) : (suv.y - uv1.y);
            float dist2 = horz ? (uv2.x - suv.x) : (uv2.y - suv.y);
            bool dir1 = dist1 < dist2;
            float distFinal = min(dist1, dist2);
            float edgeLen = dist1 + dist2;
            float pixelOffset = -distFinal / max(edgeLen, 1e-5) + 0.5;
            bool isLumaMSmaller = lM < lLocal;
            bool correct = ((dir1 ? lEnd1 : lEnd2) < 0.0) != isLumaMSmaller;
            float finalOffset = correct ? pixelOffset : 0.0;
            float lAvg = (1.0/12.0) * (2.0*(lN+lS+lE+lW) + lNW + lNE + lSW + lSE);
            float subpix = clamp(abs(lAvg - lM) / max(contrast, 1e-5), 0.0, 1.0);
            subpix = (-2.0*subpix + 3.0) * subpix * subpix;
            subpix = subpix * subpix * 0.75;
            finalOffset = max(finalOffset, subpix);
            vec2 uvFinal = suv;
            if (horz) uvFinal.y += finalOffset * stepLen;
            else uvFinal.x += finalOffset * stepLen;
            vec3 m = texture(tScene, uvFinal).rgb * uPost.x;
            m = aces(m);
            m = pow(m, vec3(1.0 / 2.2));
            vec2 qv = uv - 0.5;
            m *= 1.0 - dot(qv, qv) * uPost2.z;
            m *= uPost2.x;
            c = m;
        }
    }
    c += (hash12(gl_FragCoord.xy + fract(uCam.w) * 61.0) - 0.5) / 255.0;
    oC = vec4(c, 1.0);
}
