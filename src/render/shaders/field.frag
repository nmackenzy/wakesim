#version 450 core

layout(std430, binding = 0) readonly buffer Output { vec4 cells[]; };   // ux, uy, dye, id
layout(std430, binding = 1) readonly buffer Palette { vec4 palette[]; };

layout(location = 0) uniform ivec2 uGrid;
layout(location = 1) uniform vec4  uRect;   // x, y, w, h, bottom-left origin
layout(location = 2) uniform int   uMode;   // 0 vorticity, 1 speed, 2 dye
layout(location = 3) uniform float uU;
layout(location = 4) uniform float uGain;
layout(location = 5) uniform vec3  uCw;
layout(location = 6) uniform vec3  uNeutral;
layout(location = 7) uniform vec3  uCcw;
layout(location = 8) uniform vec3  uSlow;
layout(location = 9) uniform vec3  uFast;
layout(location = 10) uniform vec3 uDye;
layout(location = 11) uniform vec3 uFluid;

out vec4 oColor;

vec4 cellAt(ivec2 c) {
    c = clamp(c, ivec2(0), uGrid - 1);
    return cells[c.y * uGrid.x + c.x];
}

// central differences, one-sided at edges
float vorticity(ivec2 c) {
    c = clamp(c, ivec2(0), uGrid - 1);
    ivec2 xm = ivec2(max(c.x - 1, 0), c.y);
    ivec2 xp = ivec2(min(c.x + 1, uGrid.x - 1), c.y);
    ivec2 ym = ivec2(c.x, max(c.y - 1, 0));
    ivec2 yp = ivec2(c.x, min(c.y + 1, uGrid.y - 1));
    float dvdx = (cellAt(xp).y - cellAt(xm).y) / float(max(xp.x - xm.x, 1));
    float dudy = (cellAt(yp).x - cellAt(ym).x) / float(max(yp.y - ym.y, 1));
    return dvdx - dudy;
}

void main() {
    vec2 uv = (gl_FragCoord.xy - uRect.xy) / uRect.zw;
    vec2 gpos = uv * vec2(uGrid);

    // solids
    ivec2 nearest = clamp(ivec2(floor(gpos)), ivec2(0), uGrid - 1);
    float id = cellAt(nearest).w;
    if (id > 0.5) {
        oColor = vec4(palette[int(id + 0.5)].rgb, 1.0);
        return;
    }

    // bilinear
    vec2 g = gpos - 0.5;
    ivec2 c0 = ivec2(floor(g));
    vec2 f = g - vec2(c0);
    ivec2 c1 = c0 + ivec2(1, 0), c2 = c0 + ivec2(0, 1), c3 = c0 + ivec2(1, 1);
    vec4 a = cellAt(c0), b = cellAt(c1), c = cellAt(c2), d = cellAt(c3);
    vec4 s = mix(mix(a, b, f.x), mix(c, d, f.x), f.y);

    vec3 col;
    if (uMode == 0) {
        float w = mix(mix(vorticity(c0), vorticity(c1), f.x), mix(vorticity(c2), vorticity(c3), f.x), f.y);
        float lref = 0.125 * float(uGrid.y);
        float wn = clamp(w * lref / uU * uGain, -1.0, 1.0);
        col = wn < 0.0 ? mix(uNeutral, uCw, -wn) : mix(uNeutral, uCcw, wn);
    } else if (uMode == 1) {
        float t = clamp(length(s.xy) / (1.5 * uU), 0.0, 1.0);
        col = mix(uSlow, uFast, t);
    } else {
        col = mix(uFluid, uDye, clamp(s.z, 0.0, 1.0));
    }
    oColor = vec4(col, 1.0);
}
