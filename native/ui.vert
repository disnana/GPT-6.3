#version 450
layout(location=0) in vec2 pos;
layout(location=1) in vec2 coords;
layout(location=2) in vec4 tint;
layout(location=0) out vec2 uv;
layout(location=1) out vec4 color;
void main(){
    gl_Position = vec4(pos / vec2(800,450) - 1.0, 0, 1);
    uv = coords;
    color = tint;
}
