#ifdef VERTEX
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aColor;
out vec4 vColor;
void main() {
    vColor = aColor;
    gl_Position = vec4(aPos.xy, 0.0, 1.0);   // already in normalised device coordinates
}
#endif

#ifdef FRAGMENT
in vec4 vColor;
out vec4 fragColor;
void main() { fragColor = vColor; }
#endif
