/* Traditional English inn signs. Everything is painted procedurally on both faces. */
typedef struct {
    float cx, top, z, depth;
    float ax, ay, as;
    int art;
    int lod;
} pubsign_state;
static __thread pubsign_state PS;

#define PSC(h) v3(((h) >> 16 & 255) / 255.f, ((h) >> 8 & 255) / 255.f, ((h) & 255) / 255.f)

static float ps_cross(float ax, float ay, float bx, float by, float cx, float cy) {
    return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
}
static void ps_tri3(vec3 a, vec3 b, vec3 c, vec3 n) {
    vec3 cr = v3_cross(v3_sub(b, a), v3_sub(c, a));
    if (v3_dot(cr, cr) < 1e-16f) return;
    if (v3_dot(cr, n) < 0) { vec3 t = b; b = c; c = t; }
    tri_n(a, b, c, n, n, n, 0, 0, 0, 0, 0, 0);
}
static vec3 ps_point(float x, float y, float z) {
    if (PS.art) { x = PS.ax + x * PS.as; y = PS.ay + y * PS.as; }
    return v3(PS.cx + x * .01f, PS.top - y * .01f, PS.z + z);
}
static void ps_emit(const float *p, int a, int b, int c) {
    for (int f = -1; f <= 1; f += 2) {
        vec3 A = ps_point(p[a * 2], p[a * 2 + 1], 0), B = ps_point(p[b * 2], p[b * 2 + 1], 0), C = ps_point(p[c * 2], p[c * 2 + 1], 0);
        if (f < 0) {
            A.x = 2 * PS.cx - A.x; B.x = 2 * PS.cx - B.x; C.x = 2 * PS.cx - C.x;
        }
        A.z += f * PS.depth; B.z += f * PS.depth; C.z += f * PS.depth;
        ps_tri3(A, B, C, v3(0, 0, (float)f));
    }
}
static void ps_ear(const float *p, int n) {
    int ix[96];
    if (n < 3 || n > 96) return;
    float area = 0;
    for (int i = 0; i < n; i++) { int j = (i + 1) % n; area += p[i * 2] * p[j * 2 + 1] - p[j * 2] * p[i * 2 + 1]; ix[i] = i; }
    float sg = area >= 0 ? 1.f : -1.f;
    while (n > 3) {
        int cut = -1;
        for (int k = 0; k < n && cut < 0; k++) {
            int a = ix[(k + n - 1) % n], b = ix[k], c = ix[(k + 1) % n];
            float cr = ps_cross(p[a*2], p[a*2+1], p[b*2], p[b*2+1], p[c*2], p[c*2+1]) * sg;
            if (cr <= .00001f) continue;
            int inside = 0;
            for (int j = 0; j < n; j++) {
                int q = ix[j]; if (q == a || q == b || q == c) continue;
                float d0 = ps_cross(p[a*2],p[a*2+1],p[b*2],p[b*2+1],p[q*2],p[q*2+1]) * sg;
                float d1 = ps_cross(p[b*2],p[b*2+1],p[c*2],p[c*2+1],p[q*2],p[q*2+1]) * sg;
                float d2 = ps_cross(p[c*2],p[c*2+1],p[a*2],p[a*2+1],p[q*2],p[q*2+1]) * sg;
                if (d0 >= -.00001f && d1 >= -.00001f && d2 >= -.00001f) { inside = 1; break; }
            }
            if (!inside) cut = k;
        }
        if (cut < 0) {
            /* skip a degenerate vertex if one remains */
            for (int k = 0; k < n; k++) {
                int a = ix[(k + n - 1) % n], b = ix[k], c = ix[(k + 1) % n];
                if (fabsf(ps_cross(p[a*2],p[a*2+1],p[b*2],p[b*2+1],p[c*2],p[c*2+1])) < .0001f) { cut = k; break; }
            }
            if (cut < 0) break;
            for (int k = cut; k < n - 1; k++) ix[k] = ix[k+1];
            n--; continue;
        }
        ps_emit(p, ix[(cut+n-1)%n], ix[cut], ix[(cut+1)%n]);
        for (int k = cut; k < n - 1; k++) ix[k] = ix[k+1];
        n--;
    }
    if (n == 3) ps_emit(p, ix[0], ix[1], ix[2]);
}
static void ps_paint(vec3 c) { BR.col = c; PS.depth += .00065f; }
static void ps_poly(vec3 c, const float *p, int n) { ps_paint(c); ps_ear(p, n); }
#define PG(c, ...) ps_poly((c), (const float[]){__VA_ARGS__}, (int)(sizeof((const float[]){__VA_ARGS__}) / (2 * sizeof(float))))

static void ps_ell(vec3 c, float x, float y, float rx, float ry, float ang) {
    ps_paint(c);
    int n = (rx + ry) > 35 ? 16 : (rx + ry) > 10 ? 10 : 6;
    if (PS.lod) n = (rx + ry) > 35 ? 8 : 5;
    float p[34], ca = cosf(ang), sa = sinf(ang);
    p[0] = x; p[1] = y;
    for (int i = 0; i < n; i++) {
        float a = TAU * i / n, u = cosf(a) * rx, v = sinf(a) * ry;
        p[2 + i*2] = x + u*ca - v*sa; p[3+i*2] = y + u*sa + v*ca;
    }
    for (int i = 0; i < n; i++) ps_emit(p, 0, 1+i, 1+(i+1)%n);
}
static void ps_segment(float x0, float y0, float x1, float y1, float w0, float w1) {
    float dx = x1-x0, dy = y1-y0, l = sqrtf(dx*dx+dy*dy);
    if (l < .0001f) return;
    float nx = -dy/l*.5f, ny = dx/l*.5f;
    float p[8] = { x0+nx*w0,y0+ny*w0, x1+nx*w1,y1+ny*w1, x1-nx*w1,y1-ny*w1, x0-nx*w0,y0-ny*w0 };
    ps_emit(p,0,1,2); ps_emit(p,0,2,3);
}
static void ps_line(vec3 c, float x0, float y0, float x1, float y1, float w) {
    ps_paint(c); ps_segment(x0,y0,x1,y1,w,w);
}
static void ps_curve(vec3 c, float w0, float w1, float x0,float y0,float x1,float y1,float x2,float y2,float x3,float y3) {
    ps_paint(c);
    const int n = PS.lod ? 3 : 6;
    float px=x0, py=y0;
    for (int i=1;i<=n;i++) {
        float t=(float)i/n, u=1-t, s=(float)(i-1)/n;
        float x=u*u*u*x0+3*u*u*t*x1+3*u*t*t*x2+t*t*t*x3;
        float y=u*u*u*y0+3*u*u*t*y1+3*u*t*t*y2+t*t*t*y3;
        float l0=lerpf(w0,w1,s), l1=lerpf(w0,w1,t);
        ps_segment(px,py,x,y,l0,l1);
        if (i<n && l1>3.f) {
            float p[10]; p[0]=x;p[1]=y;
            for(int k=0;k<4;k++){p[2+k*2]=x+cosf(k*PI*.5f)*l1*.5f;p[3+k*2]=y+sinf(k*PI*.5f)*l1*.5f;}
            for(int k=0;k<4;k++)ps_emit(p,0,1+k,1+(k+1)%4);
        }
        px=x;py=y;
    }
}
static void ps_ring(vec3 c,float x,float y,float rx,float ry,float w,float a0,float a1) {
    ps_paint(c);
    int n=PS.lod ? 6 : 12;
    for(int i=0;i<n;i++) {
        float a=lerpf(a0,a1,(float)i/n), b=lerpf(a0,a1,(float)(i+1)/n);
        ps_segment(x+cosf(a)*rx,y+sinf(a)*ry,x+cosf(b)*rx,y+sinf(b)*ry,w,w);
    }
}
static void ps_rect(vec3 c,float x0,float y0,float x1,float y1) {
    ps_paint(c);
    float p[8]={x0,y0,x1,y0,x1,y1,x0,y1};
    ps_emit(p,0,1,2);ps_emit(p,0,2,3);
}

/* Stroke capitals with serif terminals. */
static const char *ps_font(char ch) {
    switch(ch) {
    case 'A': return "08 30 68|16 54";
    case 'B': return "00 08|00 40 61 63 44 04|44 65 67 48 08";
    case 'C': return "61 40 20 02 06 28 48 67";
    case 'D': return "00 08|00 30 52 56 38 08";
    case 'E': return "60 00 08 68|04 44";
    case 'F': return "60 00 08|04 44";
    case 'G': return "61 40 20 02 06 28 48 68 64 34";
    case 'H': return "00 08|60 68|04 64";
    case 'I': return "00 08";
    case 'K': return "00 08|60 05|23 68";
    case 'L': return "00 08 68";
    case 'M': return "08 00 35 60 68";
    case 'N': return "08 00 68 60";
    case 'O': return "20 40 62 66 48 28 06 02 20";
    case 'P': return "08 00 40 61 63 44 04";
    case 'R': return "08 00 40 61 63 44 04|34 68";
    case 'S': return "61 40 20 01 03 24 44 65 67 48 28 07";
    case 'T': return "00 60|30 38";
    case 'U': return "00 06 28 48 66 60";
    case 'V': return "00 38 60";
    case 'W': return "00 18 34 48 60";
    case 'X': return "00 68|60 08";
    case 'Y': return "00 34 60|34 38";
    case 'Z': return "00 60 08 68";
    case '&': return "68 12 11 30 41 32 14 06 08 38 57 65|06 08";
    default: return 0;
    }
}
static float ps_advance(char ch) { return ch==' ' ? 3.5f : ch=='I' ? 3.4f : 7.6f; }
static void ps_text(const char *s, float cy, float height, vec3 col) {
    float units=0;
    for(int i=0;s[i];i++) units+=ps_advance(s[i]);
    float u=fminf(height/8.f, 142.f/fmaxf(units,1));
    float x=-units*u*.5f;
    ps_paint(col);
    for(int i=0;s[i];i++) {
        const char *p=ps_font(s[i]);
        float ox=x+(s[i]=='I'?1.3f:0)*u;
        while(p && *p) {
            while(*p==' '||*p=='|')p++;
            if(!*p)break;
            int count=0; float sx=0,sy=0,px=0,py=0;
            while(*p && *p!='|') {
                if(*p==' '){p++;continue;}
                float gx=(p[0]-'0')*u, gy=(p[1]-'0'-4)*u;
                if(count) {
                    float dx=gx-px,dy=gy-py;
                    float w=u*(fabsf(dy)>fabsf(dx)*1.3f ? 1.05f : .62f);
                    ps_segment(ox+px,cy+py,ox+gx,cy+gy,w,w);
                } else {sx=gx;sy=gy;}
                px=gx;py=gy;count++;p+=2;
            }
            if(count>1) {
                for(int e=0;e<2;e++) {
                    float gx=e?px:sx,gy=e?py:sy;
                    if(fabsf(fabsf(gy)-4*u)<.001f)
                        ps_segment(ox+gx-1.25f*u,cy+gy,ox+gx+1.25f*u,cy+gy,.48f*u,.48f*u);
                }
            }
        }
        x+=ps_advance(s[i])*u;
    }
}

enum { PUB_LION, PUB_CROWN, PUB_SWAN, PUB_PLOUGH, PUB_OAK, PUB_BELL, PUB_FOX, PUB_HORSE, PUB_ROSE, PUB_WHEAT, PUB_COUNT };
static const char *const PUB_NAMES[PUB_COUNT] = {
    "RED LION","CROWN","SWAN","PLOUGH","ROYAL OAK","BELL","FOX & HOUNDS","BLACK HORSE","ROSE & CROWN","WHEATSHEAF"
};

/* The six-petal Tudor rose, used on its own and beneath a crown. */
static void ps_rose(float x,float y,float r) {
    for(int k=0;k<5;k++) {
        float a=-PI*.5f+k*TAU/5;
        ps_ell(PSC(0x8f1d25),x+cosf(a)*r*.52f,y+sinf(a)*r*.52f,r*.55f,r*.55f,0);
    }
    for(int k=0;k<5;k++) {
        float a=-PI*.5f+k*TAU/5;
        ps_ell(PSC(0xc73732),x+cosf(a)*r*.48f,y+sinf(a)*r*.48f-1,r*.43f,r*.43f,0);
    }
    for(int k=0;k<5;k++) {
        float a=-PI*.5f+(k+.5f)*TAU/5;
        ps_ell(PSC(0xf1e4c2),x+cosf(a)*r*.27f,y+sinf(a)*r*.27f,r*.28f,r*.28f,0);
    }
    ps_ell(PSC(0xe2b447),x,y,r*.23f,r*.23f,0);
    ps_ell(PSC(0x80521e),x,y,r*.09f,r*.09f,0);
}
static void ps_crown(float x,float y,float s) {
    float ax=PS.ax,ay=PS.ay,as=PS.as;
    PS.ax=ax+x*as;PS.ay=ay+y*as;PS.as=as*s;
    vec3 gold=PSC(0xe8b94e), dark=PSC(0x9b681e);
    /* velvet cap and arched gold bands */
    ps_curve(PSC(0x9e292e),0,0,-37,-5,-35,-44,35,-44,37,-5);
    PG(PSC(0xa82e31), -39,-3,-35,-23,-23,-34,0,-39,23,-34,35,-23,39,-3);
    ps_curve(gold,5,5,-39,-4,-39,-32,-15,-43,0,-43);
    ps_curve(gold,5,5,39,-4,39,-32,15,-43,0,-43);
    ps_line(gold,0,-42,0,-5,4);
    ps_line(gold,0,-55,0,-42,4.5f);ps_line(gold,-6,-50,6,-50,4.5f);
    PG(dark,-45,-4,-48,-30,-29,-16,-22,-36,-10,-18,0,-39,10,-18,22,-36,29,-16,48,-30,45,-4);
    PG(gold,-42,-5,-44,-25,-28,-12,-21,-30,-10,-13,0,-33,10,-13,21,-30,28,-12,44,-25,42,-5);
    ps_rect(dark,-45,-4,45,10);
    ps_rect(PSC(0xefdfb8),-43,-2,43,8);
    for(int k=-1;k<=1;k++) {
        PG(k==0?PSC(0x285b88):PSC(0xa3292c), k*24.f,-1,k*24.f+4,3,k*24.f,7,k*24.f-4,3);
    }
    for(int k=-1;k<=1;k+=2) {
        ps_ell(PSC(0x302b25),k*34.f,3,1.3f,2.5f,0);
        ps_ell(PSC(0x302b25),k*12.f,3,1.3f,2.5f,0);
    }
    ps_rect(gold,-45,9,45,13);
    const float tips[10]={-46,-31,-22,-37,0,-39,22,-37,46,-31};
    for(int k=0;k<5;k++)ps_ell(PSC(0xf5e7bc),tips[k*2],tips[k*2+1],3.2f,3.2f,0);
    PS.ax=ax;PS.ay=ay;PS.as=as;
}

static void ps_leaf(vec3 c,float x,float y,float len,float ang,float width) {
    float ca=cosf(ang),sa=sinf(ang);
    float p[16];
    const float q[16]={0,0, .25f,-.8f, .65f,-1, 1,0, .65f,1, .25f,.8f, 0,0, 0,0};
    for(int i=0;i<6;i++) {
        float u=q[i*2]*len,v=q[i*2+1]*width;
        p[i*2]=x+u*ca-v*sa;p[i*2+1]=y+u*sa+v*ca;
    }
    ps_poly(c,p,6);
}

/* A four-legged animal facing left. kind 0 fox, 1 hound, 2 horse. */
static void ps_beast(int kind,float x,float y,float s,float dir,vec3 col,vec3 dark,vec3 light) {
    float ax=PS.ax,ay=PS.ay,as=PS.as;
    /* mirror after emission is avoided: draw into transformed coordinates through a saved mirror */
    (void)dir;
    PS.ax=ax+x*as;PS.ay=ay+y*as;PS.as=as*s;
    if(kind==1 || kind==0) {
        /* running fox or hound */
        if(kind==0) {
            ps_curve(col,12,2,20,0,40,-2,47,-22,59,-25);
            ps_curve(col,18,3,21,2,43,5,49,-15,58,-25);
            ps_ell(light,54,-22,5,3,-.5f);
        } else {
            ps_curve(col,5,1.5f,23,-4,40,-9,43,-23,51,-24);
        }
        ps_curve(dark,7,4,17,7,30,15,35,24,45,26);
        ps_curve(dark,7,4,-15,7,-20,20,-32,23,-40,20);
        ps_curve(col,9,4,22,4,23,20,14,29,25,31);
        ps_curve(col,7,3.5f,-19,5,-27,14,-17,26,-23,31);
        ps_ell(col,3,1,29,12,-.08f);
        if(kind==2) {}
        PG(col,-28,-2,-27,-17,-34,-29,-20,-35,-12,-18,-8,6);
        if(kind==0) {
            PG(col,-35,-29,-34,-47,-25,-35);
            PG(dark,-25,-34,-17,-45,-16,-28);
            PG(col,-17,-31,-29,-36,-38,-28,-53,-22,-51,-17,-31,-15,-19,-19);
            PG(light,-51,-18,-34,-23,-25,-16,-31,-12,-47,-15);
            ps_ell(PSC(0x211c18),-52,-21,2.3f,2.3f,0);
        } else {
            ps_ell(col,-29,-28,11,10,-.3f);
            PG(col,-32,-33,-47,-28,-49,-21,-31,-19);
            ps_ell(dark,-23,-22,5.5f,12,-.3f);
            ps_ell(PSC(0x211c18),-48,-26,2.5f,2.5f,0);
            ps_ell(light,-11,2,12,8,.2f);
            ps_ell(dark,10,-3,9,7,-.1f);
            ps_line(PSC(0xa9362b),-23,-15,-13,-18,3.5f);
        }
        ps_ell(PSC(0x211c18),-33,-29,1.8f,1.8f,0);
    } else {
        /* black horse, with a warm highlight separating it from the painted ground */
        ps_curve(dark,11,2,26,-8,52,-16,40,16,51,29);
        ps_curve(col,8,2,27,-8,47,-12,36,12,47,27);
        ps_curve(dark,9,4,19,7,30,19,31,39,25,41);
        ps_curve(dark,9,4,-17,7,-18,23,-27,39,-34,39);
        ps_curve(col,12,5,25,3,15,19,43,25,40,38);
        ps_curve(col,10,4,-21,3,-28,16,-43,12,-47,2);
        ps_ell(col,3,0,32,16,-.12f);
        PG(col,-29,7,-31,-10,-29,-34,-17,-43,-6,-31,1,-10,7,9);
        ps_curve(dark,12,8,-16,-43,-3,-34,1,-20,5,-10);
        PG(col,-29,-39,-29,-51,-21,-42);
        PG(col,-25,-42,-18,-50,-15,-37);
        PG(col,-17,-42,-30,-43,-39,-31,-49,-23,-46,-15,-35,-17,-22,-25,-13,-29);
        ps_line(light,-24,-35,-22,-35,2.5f);
        ps_curve(PSC(0x55504a),3,1,-23,-31,-24,-18,-27,-10,-25,-2);
        ps_line(PSC(0xb58b43),-30,-36,-35,-18,1.5f);
        ps_curve(PSC(0xb58b43),1.5f,1.5f,-36,-21,-22,-13,-5,-20,19,-17);
        ps_ell(col,11,1,17,10,-.12f);
        ps_curve(PSC(0x403b36),2,1,-7,-7,7,-13,20,-12,27,-6);
    }
    PS.ax=ax;PS.ay=ay;PS.as=as;
}

static void ps_picture(int kind) {
    vec3 ink=PSC(0x35271d), gold=PSC(0xe5b94f), cream=PSC(0xf3e7c6);
    switch(kind) {
    case PUB_LION: {
        vec3 red=PSC(0xb52c22), dark=PSC(0x7e211b), hi=PSC(0xd34a2b);
        /* curled tail */
        ps_curve(red,8,3,15,73,48,90,55,39,38,35);
        ps_curve(red,4,3,38,35,27,33,31,20,42,20);
        PG(dark,39,23,34,12,43,16,49,8,48,20,54,23,43,28);
        ps_curve(dark,12,5,-12,43,-32,35,-38,23,-49,23);
        ps_curve(dark,16,5,-4,72,-22,76,-18,91,-34,92);
        ps_curve(red,20,8,-14,39,0,42,2,62,17,72);
        PG(red,-27,34,-8,32,2,43,5,55,20,64,25,77,13,84,-3,75,-10,59,-25,50);
        ps_curve(red,18,7,15,74,37,80,25,94,9,94);
        ps_curve(red,13,5,-18,47,-35,58,-45,48,-57,46);
        ps_curve(red,11,5,-20,40,-35,43,-42,32,-39,24);
        /* claws */
        for(int k=0;k<3;k++) {
            ps_line(dark,-55,43+k*3,-63+k,39+k*4,2);
            ps_line(dark,-42+k*3,27-k,-44+k*3,19-k,2);
        }
        ps_line(red,9,94,-3,94,5);
        ps_line(red,-31,92,-40,91,5);
        /* scalloped mane */
        float mane[64];
        for(int k=0;k<32;k++) {
            float a=k*TAU/32, r=(k&1)?17.f:24.f;
            mane[k*2]=-15+cosf(a)*r;mane[k*2+1]=28+sinf(a)*r;
        }
        ps_poly(dark,mane,32);
        ps_ell(red,-16,28,16,18,0);
        ps_ell(red,-5,12,5,6,0);
        PG(hi,-23,17,-30,20,-32,26,-44,28,-45,33,-31,34,-39,40,-27,44,-14,37,-7,25);
        ps_line(ink,-43,33,-30,32,1.6f);
        PG(cream,-40,34,-36,34,-37,38);
        ps_ell(cream,-29,25,2.5f,2,0);
        ps_ell(ink,-30,25,1.2f,1.5f,0);
        ps_curve(hi,2,1,-8,47,0,55,2,65,11,68);
        ps_curve(dark,2,1,8,73,20,70,23,81,14,83);
        break;
    }
    case PUB_CROWN:
        ps_crown(0,65,1.22f);
        for(int f=-1;f<=1;f+=2) {
            ps_curve(gold,2.5f,1.5f,f*8.f,96,f*35.f,94,f*57.f,76,f*59.f,43);
            for(int k=0;k<5;k++) {
                float t=k/4.f;
                float x=f*(22+34*t),y=91-43*t*t;
                ps_leaf(PSC(0x8eaa68),x,y,12,f>0?-.4f-t:PI+.4f+t,3.5f);
                ps_leaf(PSC(0xc4b66d),x,y,11,f>0?-2.0f:-1.1f,3.2f);
            }
        }
        break;
    case PUB_SWAN: {
        vec3 white=PSC(0xf5efdc), shade=PSC(0xc9c5b1);
        ps_ell(PSC(0xe0c98d),29,22,14,14,0);
        ps_curve(shade,15,7,-18,60,-36,40,-5,30,-20,16);
        PG(shade,-40,48,-10,51,30,54,53,36,44,70,20,78,-20,75,-39,62);
        ps_curve(white,13,6,-25,64,-39,43,-8,39,-22,20);
        ps_curve(white,7,6,-22,20,-28,9,-39,14,-38,20);
        ps_ell(white,-36,18,8,5,.1f);
        PG(PSC(0xd58c35),-42,16,-54,21,-42,23);
        ps_ell(ink,-43,17,3,3,0);
        ps_ell(ink,-36,16,1.3f,1.3f,0);
        ps_ell(white,4,61,41,17,-.04f);
        PG(white,-20,65,-6,46,20,33,48,25,41,42,51,43,40,57,46,57,28,70,0,73);
        ps_curve(shade,1.8f,.6f,-12,65,12,62,29,49,41,33);
        ps_curve(shade,1.8f,.6f,0,69,20,66,33,55,43,44);
        for(int row=0;row<3;row++)for(int k=0;k<3;k++) {
            float x=-60+k*41+(row&1)*10,y=80+row*7;
            ps_curve(PSC(0xa9c8c4),1.7f,1.7f,x,y,x+8,y-3,x+14,y+3,x+25,y);
        }
        break;
    }
    case PUB_PLOUGH: {
        vec3 wood=PSC(0x79502d), metal=PSC(0x303b3d);
        ps_curve(PSC(0x78904b),1,1,-68,79,-30,69,30,76,68,75);
        PG(PSC(0x859653),-68,80,-30,73,20,76,68,74,68,98,-68,98);
        for(int k=0;k<3;k++)ps_curve(PSC(0x5d4b32),3,3,-64,87+k*5.f,-20,79+k*6.f,25,88+k*4.f,64,82+k*5.f);
        ps_curve(wood,6,5,42,20,34,43,16,58,2,78);
        ps_curve(PSC(0xa77740),6,5,55,25,49,48,29,66,12,80);
        ps_line(PSC(0x4c3422),37,20,49,17,6);
        ps_line(PSC(0x4c3422),50,25,62,22,6);
        ps_curve(PSC(0x9c6b37),8,7,-55,48,-25,43,12,47,39,40);
        ps_line(metal,-8,46,-5,73,5);
        ps_line(metal,-35,46,-30,64,4);
        PG(metal,-16,66,2,57,19,51,27,65,18,81,-10,84,-29,79,-17,75);
        PG(PSC(0xb8b6a3),-29,79,-12,72,0,76,-4,85);
        ps_curve(PSC(0x777d73),2,1,-12,79,4,75,13,66,18,58);
        ps_ring(metal,-43,72,14,14,3,0,TAU);
        for(int k=0;k<4;k++) {
            float a=k*PI/4;
            ps_line(wood,-43-cosf(a)*13,-0+72-sinf(a)*13,-43+cosf(a)*13,72+sinf(a)*13,2);
        }
        ps_ell(gold,-43,72,3,3,0);
        break;
    }
    case PUB_OAK: {
        vec3 bark=PSC(0x704b2c);
        ps_curve(bark,18,6,0,94,-2,70,-3,47,-5,25);
        ps_curve(bark,8,3,-2,62,-17,51,-29,43,-40,31);
        ps_curve(bark,8,3,0,55,15,45,28,39,40,27);
        ps_curve(bark,9,2,-3,86,-8,93,-18,94,-28,96);
        ps_curve(bark,9,2,3,86,10,93,20,94,30,96);
        const float blobs[][3]={{-39,43,18},{-25,29,20},{-4,23,19},{19,28,21},{39,42,18},{-44,55,13},{-22,49,19},{1,43,20},{23,48,19},{43,56,12}};
        for(int k=0;k<10;k++)ps_ell(PSC(0x365c32),blobs[k][0],blobs[k][1]+3,blobs[k][2],blobs[k][2]*.78f,0);
        for(int k=0;k<10;k++)ps_ell(k%3==0?PSC(0x6d8c3c):PSC(0x51783a),blobs[k][0]-2,blobs[k][1],blobs[k][2]*.82f,blobs[k][2]*.65f,0);
        for(int k=0;k<12;k++) {
            float x=-44+(k*23%88),y=25+(k*17%35);
            ps_leaf(PSC(0x91a64c),x,y,8,(k%4)*.8f,2.5f);
        }
        for(int k=0;k<4;k++) {
            float x=-29+k*19,y=48+(k%2)*10;
            ps_ell(PSC(0xc49a50),x,y,2.6f,3.8f,0);
            ps_line(bark,x-3,y-3,x+3,y-3,2.5f);
        }
        ps_crown(0,13,.30f);
        ps_curve(PSC(0x66803d),3,3,-55,96,-20,93,25,98,55,95);
        break;
    }
    case PUB_BELL: {
        ps_ring(PSC(0xd5a944),0,15,8,9,4,0,TAU);
        ps_line(PSC(0x8d6030),-30,20,30,20,7);
        ps_ell(PSC(0x65451f),0,85,7,8,0);
        PG(PSC(0x8f6023),-10,20,10,20,23,28,28,43,30,61,40,73,43,79,-43,79,-40,73,-30,61,-28,43,-23,28);
        PG(PSC(0xd9a93f),-9,21,8,21,20,29,24,44,26,62,36,74,-35,74,-25,61,-24,43,-20,29);
        ps_curve(PSC(0xf3d582),6,2,-10,28,-18,36,-17,52,-20,65);
        ps_curve(PSC(0x9c6b25),2,2,-27,57,-10,61,14,61,27,57);
        ps_curve(PSC(0x9c6b25),2,2,-32,69,-10,73,14,73,32,69);
        ps_line(gold,-43,80,43,80,4);
        ps_curve(PSC(0xc6a16a),3,3,0,88,2,94,-3,96,0,99);
        for(int f=-1;f<=1;f+=2) {
            ps_curve(cream,2.5f,1,f*48.f,31,f*58.f,43,f*58.f,57,f*48.f,68);
            ps_curve(gold,2,1,f*56.f,24,f*69.f,41,f*69.f,60,f*56.f,75);
        }
        break;
    }
    case PUB_FOX:
        ps_ell(PSC(0x819052),0,89,67,10,0);
        ps_beast(0,-29,48,.67f,1,PSC(0xc76729),PSC(0x754021),cream);
        ps_beast(1,29,62,.72f,1,PSC(0xefe2bf),PSC(0x705034),PSC(0xfff3d8));
        for(int k=0;k<7;k++) {
            float x=-58+k*19;
            ps_line(PSC(0x4e6937),x,94,x-3,86,1.5f);
            ps_line(PSC(0x4e6937),x,94,x+4,88,1.5f);
        }
        break;
    case PUB_HORSE:
        ps_ell(PSC(0xd7b878),18,43,35,35,0);
        ps_ell(PSC(0x78824b),0,94,67,7,0);
        ps_beast(2,0,53,1.f,1,PSC(0x242321),PSC(0x151515),PSC(0xd9c9a3));
        break;
    case PUB_ROSE:
        ps_crown(0,31,.65f);
        ps_curve(PSC(0x527c3d),3,2,0,60,2,78,-3,88,0,99);
        ps_leaf(PSC(0x5e8a43),0,88,-0+24,-.25f,7);
        ps_leaf(PSC(0x3f7039),0,91,24,PI+.25f,7);
        ps_rose(0,66,27);
        break;
    case PUB_WHEAT: {
        for(int k=0;k<11;k++) {
            float t=(k-5)/5.f;
            float tx=t*45,ty=12+fabsf(t)*20;
            vec3 c=k%3==0?PSC(0xf0cf7c):k%3==1?PSC(0xd9ad4c):PSC(0xb98732);
            ps_curve(c,3.2f,2,t*29,98,t*8,77,t*7,49,tx,ty+10);
            float ang=atan2f((ty+10)-60,tx-t*6+ .001f);
            for(int j=0;j<4;j++) {
                float f=j/4.f;
                float x=tx+(tx>0?-1:1)*0;
                float y=ty+j*5;
                x-=t*j*1.1f;
                ps_ell(c,x-3.2f,y,2.7f,5.4f,-.55f);
                ps_ell(c,x+3.2f,y,2.7f,5.4f,.55f);
                (void)f;
            }
            ps_line(PSC(0xe9ca83),tx,ty-2,tx+t*5,ty-10,1);
            (void)ang;
        }
        ps_rect(PSC(0x8d3d29),-13,57,13,65);
        ps_line(PSC(0xc16b3c),-13,57,13,57,1.5f);
        ps_curve(PSC(0x8d3d29),3,2,10,61,25,54,28,68,13,64);
        ps_curve(PSC(0x8d3d29),3,2,12,63,20,70,22,75,27,77);
        break;
    }
    }
}

static void ps_iron(float x0,float y0,float x1,float y1,float r) {
    tube(v3(PS.cx+x0,y0,PS.z),v3(PS.cx+x1,y1,PS.z),r,r,4,1);
}
static void ps_scroll(float x,float y,float r,float start,float dir) {
    float px=x+cosf(start)*r,py=y+sinf(start)*r;
    const int n=PS.lod ? 5 : 12;
    for(int i=1;i<=n;i++) {
        float t=(float)i/n, a=start+dir*t*TAU*1.15f, rr=r*(1-.82f*t);
        float xx=x+cosf(a)*rr, yy=y+sinf(a)*rr;
        ps_iron(px,py,xx,yy,.019f);
        px=xx;py=yy;
    }
}

/* Extrude the shaped board. The same outline is used for the dark outer frame. */
static void ps_outline(float *p,float inset) {
    float w=88-inset;
    /* clockwise in screen coordinates; chamfered lower corners and a shallow arched top */
    p[0]=-w;p[1]=8+inset*.3f;
    p[2]=-w+7;p[3]=inset;
    p[4]=-30;p[5]=inset;
    p[6]=-16;p[7]=inset-4;
    p[8]=0;p[9]=inset-6;
    p[10]=16;p[11]=inset-4;
    p[12]=30;p[13]=inset;
    p[14]=w-7;p[15]=inset;
    p[16]=w;p[17]=8+inset*.3f;
    p[18]=w;p[19]=154-inset*.3f;
    p[20]=w-7;p[21]=162-inset;
    p[22]=-w+7;p[23]=162-inset;
    p[24]=-w;p[25]=154-inset*.3f;
}

static void traditional_pub_sign(const landmark *L,int lod,float W,float D) {
    uint32_t q=L->h;
    int kind=(int)((q>>9)%PUB_COUNT);
    int wall=L->kind==2 && ((q>>18)&1);
    vec3 saved=BR.o;float cs=BR.c,ss=BR.s,yaw=atan2f(ss,cs);
    const float post=-1.38f;
    PS.cx=0;PS.z=0;PS.top=3.84f;PS.art=0;PS.lod=lod;
    if(wall) {
        /* projecting from the front corner of the inn, towards the road */
        vec3 anchor=xp(v3(-W+.22f,0,D));
        vec3 dir=xn(v3(0,0,1));
        br_place(anchor.x-dir.x*post,anchor.y,anchor.z-dir.z*post,yaw-PI*.5f,1);
    } else {
        vec3 anchor=xp(v3(-W-1.2f,0,D+3.2f));
        br_place(anchor.x,anchor.y,anchor.z,yaw,1);
    }

    const vec3 bgs[PUB_COUNT]={
        PSC(0xe9d9ad),PSC(0x263e60),PSC(0x315d68),PSC(0xd9cfad),PSC(0xd8c99e),
        PSC(0x753332),PSC(0x345b50),PSC(0x8d4b36),PSC(0x303f46),PSC(0x354e3c)
    };
    vec3 iron=PSC(0x242321), wood=(q>>7)&1?PSC(0x3d291b):PSC(0x2b2520);
    float arm=4.22f;
    BR.mat=M_OPAQUE;BR.emis=0;BR.wind=0;

    if(wall) {
        BR.layer=0;BR.col=iron;
        box(v3(post-.025f,3.25f,-.10f),v3(post+.035f,4.85f,.10f));
    } else {
        BR.layer=L_PLANK;BR.col=PSC(0x493523);
        box(v3(post-.12f,-.6f,-.12f),v3(post+.12f,4.94f,.12f));
        BR.layer=0;BR.col=wood;
        tube(v3(post,4.94f,0),v3(post,5.12f,0),.18f,.015f,4,1);
        BR.col=iron;
        for(int k=0;k<3;k++) {
            float y=k==0?3.55f:k==1?4.20f:4.78f;
            box(v3(post-.135f,y-.045f,-.135f),v3(post+.135f,y+.045f,.135f));
        }
        tube(v3(post,5.10f,0),v3(post,5.25f,0),.035f,.005f,6,1);
    }

    /* black wrought iron: swept upper brace, paired scrolls and a curled outer end */
    BR.layer=0;BR.mat=M_OPAQUE;BR.col=iron;
    ps_iron(post,arm,1.13f,arm,.037f);
    {
        float px=post,py=4.80f;
        for(int i=1;i<=10;i++) {
            float t=i/10.f,u=1-t;
            float x=u*u*post+2*u*t*(post+.65f)+t*t*.20f;
            float y=u*u*4.80f+2*u*t*4.72f+t*t*arm;
            ps_iron(px,py,x,y,.025f);
            px=x;py=y;
        }
        px=post;py=3.56f;
        for(int i=1;i<=10;i++) {
            float t=i/10.f;
            float x=post+.44f*sinf(t*PI*.5f);
            float y=3.56f+(arm-3.56f)*t;
            ps_iron(px,py,x,y,.023f);
            px=x;py=y;
        }
    }
    ps_scroll(post+.32f,arm+.22f,.19f,PI,1);
    ps_scroll(post+.85f,arm+.16f,.14f,PI,-1);
    ps_scroll(post+.20f,arm-.22f,.15f,0,1);
    ps_scroll(1.13f,arm+.13f,.14f,-PI*.5f,1);
    ps_scroll(.68f,arm+.12f,.11f,PI,-1);

    /* two hooded lanterns cast warm light down both faces after dark */
    for(int f=-1;f<=1;f+=2) {
        float z=f*.30f;
        BR.layer=0;BR.mat=M_OPAQUE;BR.emis=0;BR.col=iron;
        tube(v3(0,arm,0),v3(0,arm+.03f,z),.022f,.022f,4,1);
        tube(v3(0,arm+.03f,z),v3(0,arm-.06f,z),.018f,.018f,4,1);
        tube(v3(0,arm-.15f,z),v3(0,arm-.04f,z),.17f,.025f,4,1);
        BR.mat=M_WINDOW;BR.col=PSC(0x8a7550);BR.emis=1;
        box(v3(-.075f,arm-.32f,z-.075f),v3(.075f,arm-.15f,z+.075f));
        BR.mat=M_OPAQUE;BR.emis=0;BR.col=iron;
        box(v3(-.11f,arm-.35f,z-.11f),v3(.11f,arm-.32f,z+.11f));
        for(int a=-1;a<=1;a+=2)for(int b=-1;b<=1;b+=2)
            tube(v3(a*.08f,arm-.32f,z+b*.08f),v3(a*.08f,arm-.15f,z+b*.08f),.012f,.012f,4,1);
    }

    int start=BR.m->n;
    /* suspension rings and short chains */
    BR.layer=0;BR.mat=M_OPAQUE;BR.col=iron;
    for(int f=-1;f<=1;f+=2) {
        float x=f*.57f;
        for(int k=0;k<3;k++) {
            float cy=PS.top+.07f+k*.115f;
            for(int j=0;j<8;j++) {
                float a=j*TAU/8,b=(j+1)*TAU/8;
                if(k&1)
                    tube(v3(x,cy+cosf(a)*.065f,sinf(a)*.035f),v3(x,cy+cosf(b)*.065f,sinf(b)*.035f),.012f,.012f,4,1);
                else
                    ps_iron(x+sinf(a)*.035f,cy+cosf(a)*.065f,x+sinf(b)*.035f,cy+cosf(b)*.065f,.012f);
            }
        }
    }

    /* shaped dark wooden surround */
    float outer[26],inner[26];
    ps_outline(outer,0);ps_outline(inner,7);
    BR.layer=0;BR.col=wood;
    {
        /* triangulate caps using the painting helper, then collapse them to the frame thickness */
        PS.depth=.045f;ps_ear(outer,13);
    }
    BR.col=v3_scale(wood,.85f);
    for(int i=0;i<13;i++) {
        int j=(i+1)%13;
        vec3 a=ps_point(outer[i*2],outer[i*2+1],-.045f),b=ps_point(outer[j*2],outer[j*2+1],-.045f);
        vec3 c=ps_point(outer[j*2],outer[j*2+1],.045f),d=ps_point(outer[i*2],outer[i*2+1],.045f);
        vec3 n=v3((a.x+b.x)*.5f,(a.y+b.y)*.5f-(PS.top-.81f),0);
        /* perpendicular to the edge in the board plane */
        vec3 e=v3_sub(b,a);n=v3_norm(v3(e.y,-e.x,0));
        vec3 mid=v3((a.x+b.x)*.5f,(a.y+b.y)*.5f-(PS.top-.81f),0);
        if(v3_dot(n,mid)<0)n=v3_scale(n,-1);
        ps_tri3(a,b,c,n);ps_tri3(a,c,d,n);
    }

    BR.layer=0;BR.mat=M_OPAQUE;
    int paintStart=BR.m->n;
    PS.depth=.049f;
    ps_poly(PSC(0xb89550),inner,13);
    float bgInset[26];ps_outline(bgInset,8.5f);
    ps_poly(bgs[kind],bgInset,13);

    /* dark name bands above and below the picture */
    vec3 band=(q>>4)&1?PSC(0x35251d):PSC(0x252622);
    ps_rect(band,-79,3,79,25);
    ps_rect(band,-79,137,79,153.5f);
    vec3 gold=PSC(0xd9b15d), lettering=(q>>6)&1?PSC(0xf1e4bf):PSC(0xedc66e);
    ps_line(gold,-79,25,79,25,1.1f);
    ps_line(gold,-79,137,79,137,1.1f);

    PS.art=1;PS.ax=0;PS.ay=29;PS.as=1.05f;
    ps_picture(kind);
    PS.art=0;

    /* small painted corner flourishes */
    for(int a=-1;a<=1;a+=2)for(int b=0;b<2;b++) {
        float y=b?127.f:35.f;
        ps_curve(gold,1.0f,.5f,a*74.f,y+(b?5:-5),a*65.f,y+(b?5:-5),a*70.f,y,a*66.f,y+(b?-3:3));
    }

    if(!lod) {
        /* all lettering sits on one shallow layer */
        float dep=PS.depth;
        ps_text("THE",14,12.5f,lettering);
        PS.depth=dep;
        ps_text(PUB_NAMES[kind],145.2f,11.0f,lettering);
    } else {
        PS.depth+=.00065f;
    }
    /* keep the painted layers close to the board while preserving their order */
    for(int i=paintStart;i<BR.m->n;i++) {
        V *v=&BR.m->v[i];
        vec3 relp=v3(v->p[0]-BR.o.x,v->p[1]-BR.o.y,v->p[2]-BR.o.z);
        vec3 nz=xn(v3(0,0,1));
        float z=v3_dot(relp,nz);
        float az=fabsf(z);
        float compressed=.049f+(az-.049f)*fminf(1.f,.030f/fmaxf(PS.depth-.049f,.001f));
        float delta=(z<0?-1:1)*(compressed-az);
        v->p[0]+=nz.x*delta;v->p[2]+=nz.z*delta;
    }

    /* The whole hanging assembly shares one phase, so the board swings rigidly. */
    vec3 dir=xn(v3(0,0,1));
    float angle=atan2f(dir.z,dir.x),phase=(q%997)/997.f*TAU;
    for(int i=start;i<BR.m->n;i++) {
        V *v=&BR.m->v[i];
        float h=v->p[1]-BR.o.y;
        v->m[1]=M_PUBSIGN;
        v->m[2]=u8c((arm-h)/2.2f);
        float light=.70f+.30f*smoothstepf(2.15f,4.1f,h);
        v->m[3]=u8c(light*(v->m[0]==L_PLANK?.45f:1.f));
        v->uv[0]=angle;v->uv[1]=phase;
    }
    BR.layer=0;BR.mat=M_OPAQUE;BR.emis=0;BR.wind=0;
    br_place(saved.x,saved.y,saved.z,yaw,1);
}
