#version 450
layout(location=0) in vec3 color;
layout(location=1) in vec2 uv;
layout(set=0,binding=0) uniform sampler2D checker;
layout(location=0) out vec4 outColor;
void main(){outColor=vec4(color*texture(checker,uv).rgb,1);}
