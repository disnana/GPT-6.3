#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;
uniform sampler2D bloom;
uniform int pass;
uniform float hit;
uniform float flash;
uniform float slicer;
// Limit the reconstruction to high-contrast edges (brass trim and silhouettes).
float luma(vec3 c){return dot(c,vec3(.299,.587,.114));}
vec3 antialias(vec2 uv,vec2 px){
    vec3 center=texture(texture0,uv).rgb;
    float nw=luma(texture(texture0,uv+px*vec2(-1,1)).rgb);
    float ne=luma(texture(texture0,uv+px).rgb);
    float sw=luma(texture(texture0,uv-px).rgb);
    float se=luma(texture(texture0,uv+px*vec2(1,-1)).rgb);
    float lo=min(luma(center),min(min(nw,ne),min(sw,se)));
    float hi=max(luma(center),max(max(nw,ne),max(sw,se)));
    if(hi-lo<max(.045,hi*.14))return center;
    vec2 axis=vec2(nw+ne-sw-se,nw+sw-ne-se);
    axis/=min(abs(axis.x),abs(axis.y))+max(.01,(nw+ne+sw+se)*.03125);
    axis=px*clamp(axis,vec2(-5.),vec2(5.));
    vec3 a=.5*(texture(texture0,uv-axis/6.).rgb+texture(texture0,uv+axis/6.).rgb);
    vec3 b=.5*a+.25*(texture(texture0,uv-axis*.5).rgb+texture(texture0,uv+axis*.5).rgb);
    return mix(center,luma(b)<lo||luma(b)>hi?a:b,.85);
}
void main(){
    vec2 uv=fragTexCoord;
    vec2 px=1./vec2(textureSize(texture0,0));
    if(pass==1){
        vec3 c=vec3(0);
        for(int i=-1;i<=1;i++) for(int j=-1;j<=1;j++){
            vec3 s=texture(texture0,uv+px*vec2(i,j)*1.34).rgb;
            c+=s*smoothstep(.52,.97,max(s.r,max(s.g,s.b)));
        }
        finalColor=vec4(c/9.,1.);
    }else if(pass==2 || pass==3){
        vec2 d=pass==2 ? vec2(px.x,0.) : vec2(0.,px.y);
        vec3 c=.227027*texture(texture0,uv).rgb;
        c+=.316216*(texture(texture0,uv+d*1.384615).rgb+texture(texture0,uv-d*1.384615).rgb);
        c+=.070270*(texture(texture0,uv+d*3.230769).rgb+texture(texture0,uv-d*3.230769).rgb);
        finalColor=vec4(c,1.);
    }else{
        vec3 c=antialias(uv,px);
        vec3 light=texture(bloom,uv).rgb;
        float edge=dot(uv-.5,uv-.5);
        c=c*(.978+.1*c)+light*.64;
        c*=1.-.67*edge;
        c+=vec3(.51,.015,.04)*hit*edge*2.+flash*vec3(.35,.21,.08);
        if(slicer>0.) {
            float weight=smoothstep(0.,.09,slicer)*(1.-smoothstep(.78,.98,slicer));
            vec3 cold=vec3(.39,.61,.98)*luma(c);
            c=mix(c,cold,.78*weight*(1.-smoothstep(.4,1.,max(c.r,c.b))));
            c*=1.-weight*edge*.9;
            float split=smoothstep(.94,.985,slicer);
            vec2 q=uv-.5;
            float cut=abs(abs(q.y)-abs(q.x)*.67);
            c+=split*vec3(1.,.72,.34)*exp(-cut*120.);
        }
        finalColor=vec4(c,1.);
    }
}
