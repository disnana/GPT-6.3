#version 450
layout(location=0) in vec2 pos;
layout(location=1) in vec2 coords;
layout(location=2) in vec4 tint;
layout(location=0) out vec2 uv;
layout(location=1) out vec4 color;
layout(location=2) flat out vec3 normal;
layout(location=3) flat out int material;
layout(location=4) out vec3 eye;
void main(){
    eye=vec3(0);
    vec2 screen=pos/vec2(800,450)-1.;
    color=tint;
    normal=vec3(0);
    material=0;
    uv=coords;
    gl_Position=vec4(screen,0,1);
    if(coords.x < -2.){
        // Projected triangles retain perspective-correct attributes and depth.
        float depth=-2.-coords.x;
        gl_Position=vec4(screen*depth,depth-.03,depth);
        if(coords.y<0.){
            int code=int(-coords.y)-1;
            uv=code==0?vec2(-1,0):vec2((code-1)&4095,(code-1)>>12)/4096.;
            return;
        }
        int bits=int(coords.y);
        vec2 n=vec2(bits&1023,(bits>>10)&1023)/511.5-1.;
        normal=normalize(vec3(n,-sqrt(max(0.,1.-dot(n,n)))));
        int corner=(bits>>20)&7;
        eye=vec3((pos-vec2(800,450))*vec2(1,-1),1)*depth;
        uv=corner>=4?vec2(.5):vec2((corner==1||corner==2)?1.:0.,corner>=2?1.:0.);
        material=abs(tint.a-253./255.)<.001?4:tint.a<.998?2:bits>=8388608?3:1;
    }
}
