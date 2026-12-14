#version 450
layout(set=0,binding=0) uniform sampler2D atlas;
layout(location=0) in vec2 uv;
layout(location=1) in vec4 color;
layout(location=0) out vec4 pixel;
void main(){
    float coverage = uv.x < 0 ? 1.0 : textureLod(atlas,uv,0).r;
    pixel = vec4(color.rgb, color.a * coverage);
}
