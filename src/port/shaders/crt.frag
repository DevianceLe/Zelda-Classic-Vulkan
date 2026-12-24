#version 450
// The game frame as an old television's picture tube shows it (Settings > Video Settings, "CRT filter"):
// rows drawn by a beam that is wider where the picture is bright, the tube's red, green and blue stripes,
// and, when asked for, the bulge of the glass with its rounded corners. Written for the port.
layout(set = 0, binding = 0) uniform sampler2D frame;       // (nearest or linear: both work)
layout(push_constant) uniform PushConstants
{
    layout(offset = 16) vec2 cells;     // the picture's size in the game's own pixels (320 x 240)
    float cell_h;                       // how many of the window's pixels one of its rows gets
    float curve;                        // 0: flat
} pc;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;

const float GAMMA_IN = 2.4;
const float GAMMA_OUT = 2.2;

vec3 cell(vec2 c)
{
    c = clamp(c, vec2(0.0), pc.cells - 1.0);
    return pow(texture(frame, (c + 0.5) / pc.cells).rgb, vec3(GAMMA_IN));
}

// One row at the column x: neighbours run into each other over about a third of a pixel.
vec3 row_at(float x, float row)
{
    float c = floor(x);
    float f = smoothstep(0.3, 0.7, x - c);
    return mix(cell(vec2(c, row)), cell(vec2(c + 1.0, row)), f);
}

// How much light a beam leaves d rows from its middle.
vec3 beam(vec3 light, float d)
{
    vec3 wide = mix(vec3(0.30), vec3(0.46), sqrt(light));
    vec3 k = d / wide;
    return exp(-0.5 * k * k) * (0.44 / wide);
}

void main()
{
    vec2 p = uv;
    float edge = 1.0;

    if(pc.curve > 0.0)
    {
        vec2 c = p * 2.0 - 1.0;
        c *= 1.0 + pc.curve * vec2(0.032, 0.042) * (c.yx * c.yx);
        p = c * 0.5 + 0.5;
        // rounded corners, a soft edge
        vec2 q = abs(c) - vec2(1.0 - 0.06);
        float d = length(max(q, 0.0)) - 0.06;
        edge = clamp(0.5 - d * 160.0, 0.0, 1.0);
    }

    vec2 at = p * pc.cells - 0.5;
    float row = floor(at.y);
    float d = at.y - row;
    vec3 a = row_at(at.x, row);
    vec3 b = row_at(at.x, row + 1.0);
    vec3 lines = a * beam(a, d) + b * beam(b, 1.0 - d);
    // under three window pixels to a row there is no room for the dark between two rows
    vec3 plain = mix(a, b, smoothstep(0.3, 0.7, d));
    float room = clamp((pc.cell_h - 1.5) / 1.5, 0.0, 1.0);
    vec3 light = mix(plain, lines, room);

    // the stripes: one window pixel each, or two on a very fine screen
    float wide = pc.cell_h >= 7.0 ? 2.0 : 1.0;
    float s = mod(floor(gl_FragCoord.x / wide), 3.0);
    vec3 mask = vec3(s == 0.0 ? 1.0 : 0.72, s == 1.0 ? 1.0 : 0.72, s == 2.0 ? 1.0 : 0.72);
    light *= mix(vec3(1.0), mask, room) * mix(1.0, 1.28, room);

    color = vec4(pow(clamp(light, 0.0, 1.0), vec3(1.0 / GAMMA_OUT)) * edge, 1.0);
}
