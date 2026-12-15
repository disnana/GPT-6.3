#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 lightVP;
out vec3 pos;
out vec3 normal;
out vec3 pigment;
out vec3 shadowUV;
void main() {
    // rlgl bakes each local transform into its immediate-mode stream.
    pos=vertexPosition;
    normal=vertexNormal;
    pigment=vertexColor.rgb;
    shadowUV=(lightVP*vec4(pos,1.)).xyz*.5+.5;
    gl_Position=mvp*vec4(pos,1.);
}
