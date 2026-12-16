out vec2 vUV;
void main() { vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2); vUV = p; 
#ifdef SKY_FAR
    gl_Position = vec4(p * 2.0 - 1.0, 1.0, 1.0);   /* on the far plane: only where nothing else was drawn */
#else
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
#endif
}
