#version 460

#extension GL_EXT_buffer_reference : require

layout(location = 0) in vec2 fragTexCoord;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 1) uniform sampler2DArray textureArray;

layout(set = 1, binding = 0) readonly buffer LayerData {
    vec4 layerData[];
};

layout(buffer_reference, std430) readonly buffer LayerWeights {
    float value[];
};

layout(push_constant) uniform PC {
    LayerWeights weights;
    uint layer_count;
    uint mode;
} pc;

/** The layers' params, as the program's pack() orders them. */
const int PARTS = 6;
const int FRAME_SLOT = 0;
const int CLOCK_SLOT = 1;
const int PART_SLOT = 2;
const int JOIN_SLOT = 8;

const float ASPECT = 16.0 / 9.0;
const float RADIUS = 0.27;
const float REST = 0.42;
const float SNAP = 0.78;
const float MOMENT_GAP = 0.1;
const float PI = 3.14159265;

const int SWEEP = 0;
const int TWIRL = 1;
const int PETALS = 2;
const int RIPPLE = 3;
const int PRINT = 4;
const int MOVED = 5;

const float SWEEP_SECONDS = 2.0;
const float TWIST = 3.2;
const float TWIST_SWAY = 0.6;
const float WEDGE = PI / 6.0;
const float PETAL_SPIN = 0.15;
const float RIPPLE_HEIGHT = 0.04;
const float RIPPLE_WAVES = 32.0;
const float RIPPLE_SPEED = 4.0;
const float LOOK_BACK = 0.2;

/** How dark and how bright a place must be to leave the ink, and to stay paper. */
const vec2 PRINT_SHADE = vec2(0.24, 0.30);
const vec2 PRINT_LIGHT = vec2(0.50, 0.56);
const vec2 PRINT_LINE = vec2(0.07, 0.2);
const vec2 STIR = vec2(0.03, 0.16);

const float OUTSIDE = 0.34;
const float BLEND = 0.16;
const float BEVEL = 0.09;
const float EDGE = 0.004;
const vec2 SHADOW = vec2(-0.045, 0.06);
const vec2 LAMP = vec2(-0.6, 0.8);

/** A print and a look back each need more than one reading of what is before them. */
const int READINGS = 10;
const vec2 STENCIL[5] = vec2[](
    vec2(0.0), vec2(0.006, 0.0), vec2(-0.006, 0.0), vec2(0.0, 0.006), vec2(0.0, -0.006));

const vec3 HUES[PARTS] = vec3[](
    vec3(0.98, 0.72, 0.25),
    vec3(0.93, 0.38, 0.45),
    vec3(0.66, 0.55, 0.98),
    vec3(0.30, 0.78, 0.95),
    vec3(0.95, 0.92, 0.84),
    vec3(0.45, 0.90, 0.55));

const vec3 INK = vec3(0.07, 0.09, 0.26);
const vec3 RED = vec3(0.80, 0.22, 0.14);
const vec3 PAPER = vec3(0.93, 0.88, 0.76);

/** One thing done to the film: what, where it is centred and how far it reaches. */
struct Work {
    vec2 centre;
    int kind;
    float reach;
};

vec4 slot(int i)
{
    return layerData[2 * i];
}

/** A part's place, kind and body, in the order the parts work. */
vec4 part(int i)
{
    return slot(PART_SLOT + i);
}

float clock()
{
    return slot(CLOCK_SLOT).z;
}

float light(vec3 colour)
{
    return dot(colour, vec3(0.299, 0.587, 0.114));
}

vec3 decoded(vec3 encoded)
{
    vec3 low = encoded / 12.92;
    vec3 high = pow(max((encoded + 0.055) / 1.055, vec3(0.0)), vec3(2.4));
    return mix(high, low, lessThanEqual(encoded, vec3(0.04045)));
}

/** The film at a place in the window and so many seconds ago, mirrored past its edges. */
vec3 film(vec2 p, float seconds)
{
    vec2 uv = vec2(0.5 + 0.5 * p.x / ASPECT, 0.5 - 0.5 * p.y);
    uv = 1.0 - abs(1.0 - mod(uv, 2.0));

    float last = float(pc.layer_count - 1u);
    float at = clamp(seconds / MOMENT_GAP, 0.0, last);
    float newer = floor(at);
    return mix(textureLod(textureArray, vec3(uv, newer), 0.0).rgb,
        textureLod(textureArray, vec3(uv, min(newer + 1.0, last)), 0.0).rgb, at - newer);
}

vec3 printed(vec3 here, vec3 right, vec3 left, vec3 up, vec3 down)
{
    vec2 slope = vec2(light(right) - light(left), light(up) - light(down));
    float line = smoothstep(PRINT_LINE.x, PRINT_LINE.y, length(slope));
    vec3 plate = mix(INK, RED, smoothstep(PRINT_SHADE.x, PRINT_SHADE.y, light(here)));
    plate = mix(plate, PAPER, smoothstep(PRINT_LIGHT.x, PRINT_LIGHT.y, light(here)));
    return mix(plate, INK, line);
}

/** Only what moved stays. */
vec3 moving(vec3 now, vec3 before)
{
    float change = dot(abs(now - before), vec3(1.0 / 3.0));
    vec3 glow = 0.5 + 0.5 * cos(2.0 * PI * (light(now) + vec3(0.0, 0.33, 0.67)));
    return mix(now * 0.08, mix(now, glow, 0.7) * 1.3, smoothstep(STIR.x, STIR.y, change));
}

/** Change where, or when, a reading is taken. */
void shift(Work work, inout vec2 q, inout float back)
{
    vec2 d = q - work.centre;
    float r = length(d);

    if (work.kind == SWEEP) {
        back += SWEEP_SECONDS * clamp(0.5 + d.x / (3.0 * work.reach), 0.0, 1.0);
    } else if (work.kind == TWIRL) {
        float falloff = exp(-r * r / (2.0 * work.reach * work.reach));
        float angle = TWIST * falloff * (0.7 + 0.3 * sin(TWIST_SWAY * clock()));
        float c = cos(angle);
        float s = sin(angle);
        q = work.centre + mat2(c, s, -s, c) * d;
    } else if (work.kind == PETALS) {
        float a = atan(d.y, d.x + 1.0e-6) + PETAL_SPIN * clock();
        a = abs(mod(a, 2.0 * WEDGE) - WEDGE);
        q = work.centre + r * vec2(cos(a), sin(a));
    } else if (work.kind == RIPPLE) {
        float size = sqrt(work.reach / RADIUS);
        float wave = sin(RIPPLE_WAVES / size * r - RIPPLE_SPEED * clock());
        q += d / max(r, 1.0e-4) * RIPPLE_HEIGHT * size * wave;
    }
}

/**
 * The film with a chain of work done to it, the first entry first.
 *
 * The chain is walked from its end to find where and when to read: a shift
 * moves every reading, a print or a look back splits each reading into several.
 * The readings are then gathered from the start of the chain to its end, so
 * each step works on what all the steps before it made.
 */
vec3 worked(vec2 p, Work chain[PARTS], int count)
{
    vec2 at[READINGS];
    float back[READINGS];
    vec3 seen[READINGS];
    at[0] = p;
    back[0] = 0.0;
    int n = 1;

    for (int k = count - 1; k >= 0; --k) {
        int kind = chain[k].kind;
        if (kind == PRINT || kind == MOVED) {
            int fan = kind == PRINT ? 5 : 2;
            for (int j = n - 1; j >= 0; --j) {
                vec2 q = at[j];
                float t = back[j];
                for (int v = 0; v < fan; ++v) {
                    at[j * fan + v] = q + (kind == PRINT ? STENCIL[v] : vec2(0.0));
                    back[j * fan + v] = t + (kind == MOVED && v == 1 ? LOOK_BACK : 0.0);
                }
            }
            n *= fan;
        } else {
            for (int j = 0; j < n; ++j) {
                shift(chain[k], at[j], back[j]);
            }
        }
    }

    for (int j = 0; j < n; ++j) {
        seen[j] = film(at[j], back[j]);
    }

    for (int k = 0; k < count; ++k) {
        int kind = chain[k].kind;
        if (kind == PRINT) {
            n /= 5;
            for (int j = 0; j < n; ++j) {
                int c = 5 * j;
                seen[j] = printed(seen[c], seen[c + 1], seen[c + 2], seen[c + 3], seen[c + 4]);
            }
        } else if (kind == MOVED) {
            n /= 2;
            for (int j = 0; j < n; ++j) {
                seen[j] = moving(seen[2 * j], seen[2 * j + 1]);
            }
        }
    }
    return seen[0];
}

float smooth_min(float a, float b)
{
    float h = clamp(0.5 + 0.5 * (b - a) / BLEND, 0.0, 1.0);
    return mix(b, a, h) - BLEND * h * (1.0 - h);
}

float disc(vec2 p, vec2 centre)
{
    vec2 d = p - centre;
    float wobble = 1.0 + 0.03 * sin(3.0 * atan(d.y, d.x + 1.0e-6) + 1.4 * clock() + 7.0 * centre.x);
    return length(d) - RADIUS * wobble;
}

/** The skin between two joined parts, thinner the further it is stretched. */
float neck(vec2 p, vec2 a, vec2 b)
{
    vec2 along = b - a;
    float u = clamp(dot(p - a, along) / max(dot(along, along), 1.0e-6), 0.0, 1.0);
    float stretch = clamp((length(along) - REST) / (SNAP - REST), 0.0, 1.0);
    float waist = mix(0.7, 0.04, sqrt(stretch));
    return length(p - a - along * u) - RADIUS * mix(0.8, waist, sin(PI * u));
}

float field(vec2 p, int body)
{
    float d = 10.0;
    for (int i = 0; i < PARTS; ++i) {
        if (int(part(i).w) == body) {
            d = smooth_min(d, disc(p, part(i).xy));
        }
    }
    for (int k = 0; k < int(slot(CLOCK_SLOT).y); ++k) {
        vec2 ends = slot(JOIN_SLOT + k).xy;
        vec4 a = part(int(ends.x));
        vec4 b = part(int(ends.y));
        if (int(a.w) == body) {
            d = smooth_min(d, neck(p, a.xy, b.xy));
        }
    }
    return d;
}

/** The loose body nearest a place, or none. */
float nearest(vec2 p, out int body)
{
    float best = 10.0;
    body = -1;
    for (int i = 0; i < PARTS; ++i) {
        int other = int(part(i).w);
        if (other < 0) {
            continue;
        }
        float d = field(p, other);
        if (d < best) {
            best = d;
            body = other;
        }
    }
    return best;
}

/** Signed distance to the frame, negative inside. */
float framed(vec2 p, vec4 frame)
{
    vec2 away = abs(p - 0.5 * (frame.xy + frame.zw)) - 0.5 * (frame.zw - frame.xy);
    return length(max(away, 0.0)) + min(max(away.x, away.y), 0.0);
}

/** The film left as it is, dim and nearly grey, so the frame stands out from it. */
vec3 outside(vec2 p)
{
    vec3 plain = film(p, 0.0);
    return mix(vec3(light(plain)), plain, 0.2) * OUTSIDE;
}

/** The film with the frame's chain done to it, centred on the frame and sized to it. */
vec3 within_frame(vec2 p, vec4 frame)
{
    vec2 centre = 0.5 * (frame.xy + frame.zw);
    float reach = (frame.z - frame.x) / 3.0;

    Work chain[PARTS];
    int steps = 0;
    for (int left = int(slot(CLOCK_SLOT).x); left > 0; left /= PARTS + 1) {
        chain[steps++] = Work(centre, left % (PARTS + 1) - 1, reach);
    }
    return worked(p, chain, steps);
}

/**
 * The inside of a loose body: the film with its parts' work, bent at the rim as
 * through a lens, lit from one side and edged in the parts' colours.
 */
vec3 within_body(vec2 p, int body, float d)
{
    const vec2 e = vec2(0.004, 0.0);
    vec2 slope = vec2(field(p + e.xy, body) - field(p - e.xy, body),
        field(p + e.yx, body) - field(p - e.yx, body));
    vec2 outward = slope / max(length(slope), 1.0e-6);
    float steep = 1.0 - clamp(-d / BEVEL, 0.0, 1.0);

    Work chain[PARTS];
    int members = 0;
    vec3 hue = vec3(0.0);
    float total = 0.0;
    for (int i = 0; i < PARTS; ++i) {
        vec4 one = part(i);
        if (int(one.w) != body) {
            continue;
        }
        chain[members++] = Work(one.xy, int(one.z), RADIUS);
        float weight = exp(-14.0 * length(p - one.xy));
        hue += weight * HUES[int(one.z)];
        total += weight;
    }

    vec3 colour = worked(p - outward * BEVEL * steep * steep, chain, members);
    float facing = max(dot(outward, normalize(LAMP)), 0.0);
    colour += 0.5 * steep * steep * pow(facing, 6.0);
    return mix(colour, hue / max(total, 1.0e-6), 0.9 * smoothstep(-0.022, -0.006, d));
}

void main()
{
    vec2 p = vec2((2.0 * fragTexCoord.x - 1.0) * ASPECT, 1.0 - 2.0 * fragTexCoord.y);

    vec4 frame = slot(FRAME_SLOT);
    float edge = framed(p, frame);
    vec3 colour = edge < 0.0 ? within_frame(p, frame) : outside(p);
    colour = mix(colour, vec3(0.9), 0.7 * (1.0 - smoothstep(0.003, 0.009, abs(edge))));

    int under;
    float shadow = nearest(p + SHADOW, under);
    colour *= 1.0 - 0.6 * (1.0 - smoothstep(-0.05, 0.1, shadow));

    int body;
    float d = nearest(p, body);
    float cover = 1.0 - smoothstep(-EDGE, EDGE, d);
    if (cover > 0.0) {
        colour = mix(colour, within_body(p, body, d), cover);
    }

    outColor = vec4(decoded(colour), 1.0);
}
