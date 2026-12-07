#version 450
layout(location=0) out vec3 color;
layout(location=1) out vec2 uv;
void main() {
 const vec2 p[3]=vec2[3](vec2(0,-0.65),vec2(0.65,0.65),vec2(-0.65,0.65));
 const vec3 c[3]=vec3[3](vec3(1,0.12,0.5),vec3(0.25,0.9,0.6),vec3(0.3,0.4,1));
 gl_Position=vec4(p[gl_VertexIndex],0,1);color=c[gl_VertexIndex];uv=(p[gl_VertexIndex]+1.0)*2.0;
}
