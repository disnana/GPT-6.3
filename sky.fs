#version 330

in vec2 fragTexCoord;
out vec4 finalColor;
uniform float time;
uniform float stage;

// Coordinates for the sky are in units of screen height, increasing down.
float hash21(vec2 p) {
    vec3 q = fract(p.xyx * vec3(.1031, .1030, .0973));
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}
float mist(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2(1, 0)), f.x),
               mix(hash21(i + vec2(0, 1)), hash21(i + vec2(1)), f.x), f.y);
}
float cloud(vec2 p) {
    const mat2 turn = mat2(1.65, 1.26, -1.26, 1.65);
    float value = 0.0, weight = .52;
    for (int i = 0; i < 5; i++) {
        value += weight * mist(p);
        p = turn * p + 14.17;
        weight *= .5;
    }
    return value;
}
float stars(vec2 p, float t, float aa) {
    vec2 id = floor(p);
    float key = hash21(id);
    if (key < .69) return 0.0;
    vec2 d = fract(p) - (.14 + .72 * vec2(hash21(id+3.1), hash21(id-7.6)));
    float intensity = pow((key - .69) / .31, 4.0);
    float radius = max(aa, .012 + intensity * .032);
    float core = 1.0 - smoothstep(0.0, radius, length(d));
    float halo = .055 * intensity / (1.0 + dot(d,d) * 145.0);
    return (core + halo) * (.12 + intensity) * (.78 + .22*sin(t + key*437.0));
}
void main() {
    vec2 p = fragTexCoord * vec2(1.77777778, 1.0);
    float aa = max(fwidth(p.y), .0005);
    float heat = .5 - .5*cos(.76 * (stage-1.0));
    vec3 cold = mix(vec3(.065,.49,.59), vec3(.27,.29,.57), heat);
    vec3 fire = mix(vec3(1.0,.62,.25), vec3(1.0,.39,.19), heat);
    float t = time * .009;
    vec2 drift = vec2(t,-t*.55);
    vec2 q = vec2(p.x, p.y - .14 + .14*sin(p.x*2.6-.65));
    float billow = cloud(q * vec2(3.1,5.4) + drift);
    float lace = cloud(q * vec2(8.1,19.0) + vec2(1.0,2.0)*billow - drift);
    float scar = q.y + (billow-.5)*.34 + (lace-.5)*.074;
    float band = exp(-6.8*abs(scar));
    float veil = smoothstep(.24,.84, billow*.62 + lace*.38);
    vec3 sky = vec3(.007,.018,.048) + cold*(.038 + .16*veil);
    sky += cold * band * (.088 + 1.05*veil*veil);
    sky += mix(cold,fire,.34) * exp(-64.0*abs(scar)) * lace * veil * .84;
    sky += vec3(.75,.89,1.0) * (1.0-.76*veil) *
        (.61*stars(p*64.0, time*.94, aa*78.0) +
         .9*stars(p*23.0+71.2, time*1.37, aa*31.0));
    sky += cold * .2 * smoothstep(.21,.68,p.y);

    // Occulted sun. Sample the corona in Cartesian space to avoid a seam.
    vec2 d = p - vec2(.311,.186);
    float r = length(d);
    const float radius = .071;
    float limb = r - radius;
    vec2 n = d / max(r, .00001);
    float spokes = mist(n*12.0 + drift*3.0)*.7 + mist(n*41.0-drift)*.3;
    float rim = exp(-max(0.0,limb)*90.0);
    sky += fire * (exp(-r*7.0)*.40 +
           exp(-max(0.0,limb)*19.0)*(.12 + .62*spokes*spokes));
    sky += vec3(1.0,.82,.52) * (rim*(.26 + spokes*.78) +
           .8*exp(-abs(limb)*410.0));
    vec3 umbra = vec3(.006,.011,.027) + cold * .043*billow;
    umbra += fire * .14*exp(-abs(limb)*180.0);
    sky = mix(umbra,sky,smoothstep(-aa,aa,limb));
    // The foreground cloud bank also crosses the solar disc.
    float bank = smoothstep(.48,.87, cloud(p*vec2(3.3,13.2)-drift*1.8+34.0));
    sky = mix(sky, vec3(.014,.045,.072) + fire*.23*exp(-9.0*r), bank*.73);
    sky += (hash21(gl_FragCoord.xy)-.5)/255.0;
    finalColor = vec4(sky,1.0);
}
