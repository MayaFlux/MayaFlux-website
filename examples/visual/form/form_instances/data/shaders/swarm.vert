#version 460

layout(set = 0, binding = 0) uniform RenderTransformBlock {
    mat4 view;
    mat4 projection;
    mat4 geometry;
} vt;

layout(set = 0, binding = 1) readonly buffer InstanceTransforms {
    mat4 transforms[];
};

struct InstancePayload {
    vec3 tint;
    float scalar;
    uint texture;
    uint pad0;
    uint pad1;
    uint pad2;
};

layout(std430, set = 0, binding = 8) readonly buffer InstancePayloads {
    InstancePayload payloads[];
};

layout(push_constant) uniform Swarm {
    vec4 where;
    float time;
    float since;
    float epoch;
    float images;
    vec4 hand;
} pc;

layout(location = 0) in vec3 in_position;
layout(location = 1) in vec3 in_color;
layout(location = 2) in float in_weight;
layout(location = 3) in vec2 in_uv;
layout(location = 4) in vec3 in_normal;
layout(location = 5) in vec4 in_tangent;
layout(location = 6) in uint in_group;

layout(location = 0) out vec3 out_color;
layout(location = 1) out vec2 out_uv;
layout(location = 4) flat out uint out_texture;
layout(location = 5) flat out float out_scalar;
layout(location = 9) out vec4 out_map_uv0;
layout(location = 10) out vec4 out_map_uv1;

const float TAU = 6.28318530718;
const float PI = 3.14159265;

// The flat card: half its width; the program's card_size is twice this across
const float CARD_HALF_WIDTH = 0.72;

// The five forms a card folds into
const int FORMS = 5;
const float DISC_SPREAD = 0.5;
const float DISC_BULGE = 0.3;
const float SCROLL_TURNS = 7.5;
const float SCROLL_INNER = 0.05;
const float SCROLL_GROWTH = 0.015;
const float GLOBE_RADIUS = 0.9;
const float PLEAT_WIDTH = 0.4;
const float PLEATS = 5.0;
const float PLEAT_DEPTH = 0.2;

// How the wall lets go and how each card drifts between forms
const float LOOSEN_RATE = 0.06;
const float FORM_RATE = 0.07;
const float FORM_RATE_LOW = 0.6;
const float FORM_RATE_SPREAD = 0.8;
const float FORM_SETTLE = 0.5;
const float LOOSE_SHARE = 0.5;
const float HELD_SHARE = 0.25;
const float HAND_REACH = 0.012;
const float TWIST = 1.2;
const float TWIST_RATE = 0.13;
const float TUMBLE = 0.9;
const float TUMBLE_RATE = 0.31;
const float GROWTH = 0.6;
const float HELD_SWELL = 0.2;

// The wave a cue sends across the wall
const float WAVE_DELAY = 0.07;
const float LUCK_DELAY = 0.4;
const float TURN_SECONDS = 2.2;
const float TURN_BULGE = 0.5;
const float NEW_PICTURE_AT = 0.25;

// The drift of the whole wall
const float FLOW = 4.5;
const float FLOW_DEPTH = 1.2;
const vec3 FLOW_SCALE = vec3(0.21, 0.17, 0.19);
const vec3 FLOW_SPEED = vec3(0.31, 0.27, 0.23);

// The glow near a cue
const float NEAR_FALLOFF = 0.015;
const float GLOW_BASE = 0.9;
const float GLOW_NEAR = 0.3;

float hash(uint n)
{
    n = (n ^ 61u) ^ (n >> 16);
    n *= 9u;
    n ^= n >> 4;
    n *= 0x27d4eb2du;
    n ^= n >> 15;
    return float(n) / 4294967295.0;
}

uint pick(uint card, float epoch)
{
    uint images = max(uint(pc.images), 1u);
    return uint(hash(card * 131u + uint(epoch) * 977u) * float(images)) % images;
}

mat3 axis_angle(vec3 axis, float angle)
{
    vec3 a = normalize(axis);
    float c = cos(angle), s = sin(angle), t = 1.0 - c;
    return mat3(
        t * a.x * a.x + c, t * a.x * a.y + s * a.z, t * a.x * a.z - s * a.y,
        t * a.x * a.y - s * a.z, t * a.y * a.y + c, t * a.y * a.z + s * a.x,
        t * a.x * a.z + s * a.y, t * a.y * a.z - s * a.x, t * a.z * a.z + c);
}

vec3 form(int kind, vec2 uv, vec2 q)
{
    if (kind == 1) {
        vec2 disc = q * sqrt(max(vec2(1.0) - 0.5 * q.yx * q.yx, 0.0));
        return vec3(DISC_SPREAD * disc, DISC_BULGE * dot(q, q));
    }
    if (kind == 2) {
        float theta = SCROLL_TURNS * uv.x;
        float radius = SCROLL_INNER + SCROLL_GROWTH * theta;
        return vec3(radius * cos(theta), q.y, radius * sin(theta));
    }
    if (kind == 3) {
        float theta = TAU * uv.x;
        float phi = PI * uv.y;
        return GLOBE_RADIUS * vec3(sin(phi) * cos(theta), -cos(phi), sin(phi) * sin(theta));
    }
    if (kind == 4) {
        return vec3(PLEAT_WIDTH * q.x, q.y, PLEAT_DEPTH * (abs(fract(uv.x * PLEATS) * 2.0 - 1.0) * 2.0 - 1.0));
    }
    return vec3(CARD_HALF_WIDTH * q.x, q.y, 0.0);
}

void main()
{
    uint card = uint(gl_InstanceIndex);
    vec3 at = transforms[gl_InstanceIndex][3].xyz;
    InstancePayload payload = payloads[gl_InstanceIndex];

    float luck = hash(card);
    float luck2 = hash(card * 7919u + 17u);
    float luck3 = hash(card * 104729u + 3u);
    float t = pc.time;
    float loose = 1.0 - exp(-LOOSEN_RATE * t);

    vec2 q = 2.0 * in_uv - 1.0;
    vec3 local = in_position;

    float cycle = luck * float(FORMS) + t * FORM_RATE * (FORM_RATE_LOW + FORM_RATE_SPREAD * luck2);
    int kind = int(floor(cycle)) % FORMS;
    float into = smoothstep(FORM_SETTLE, 1.0, fract(cycle));
    vec3 shaped = mix(form(kind, in_uv, q), form((kind + 1) % FORMS, in_uv, q), into);
    vec2 away = at.xy - pc.hand.xy;
    float held = pc.hand.z * exp(-HAND_REACH * dot(away, away));
    local = mix(local, shaped, clamp(LOOSE_SHARE * loose + HELD_SHARE * held, 0.0, 1.0));

    float twist = loose * TWIST * sin(TWIST_RATE * t + TAU * luck3) * q.y;
    local.xz = mat2(cos(twist), sin(twist), -sin(twist), cos(twist)) * local.xz;

    float reach = distance(at, pc.where.xyz);
    float raw = clamp((pc.since - WAVE_DELAY * reach - LUCK_DELAY * luck) / TURN_SECONDS, 0.0, 1.0);
    float turned = smoothstep(0.0, 1.0, raw);
    float swing = TAU * turned;
    local.z += TURN_BULGE * sin(PI * turned) * q.x * q.x;
    local = axis_angle(vec3(0.0, 1.0, 0.0), swing) * local;

    local = axis_angle(vec3(luck - 0.5, luck2 - 0.5, 1.0), loose * TUMBLE * sin(TUMBLE_RATE * t + TAU * luck2)) * local;
    local *= mix(1.0, 1.0 + GROWTH * luck3, loose) * (1.0 + HELD_SWELL * held);

    vec3 flow = FLOW * vec3(
        sin(FLOW_SCALE.x * at.y + FLOW_SPEED.x * t + TAU * luck),
        sin(FLOW_SCALE.y * at.x + FLOW_SPEED.y * t + TAU * luck2),
        FLOW_DEPTH * sin(FLOW_SCALE.z * (at.x + at.y) + FLOW_SPEED.z * t + TAU * luck3));

    vec4 placed = vt.geometry * vec4(at + loose * flow + local, 1.0);
    gl_Position = vt.projection * vt.view * placed;

    float near = exp(-NEAR_FALLOFF * reach * reach);
    out_color = in_color * payload.tint * (GLOW_BASE + GLOW_NEAR * near);
    out_uv = vec2(cos(swing) < 0.0 ? 1.0 - in_uv.x : in_uv.x, 1.0 - in_uv.y);
    out_texture = pick(card, turned < NEW_PICTURE_AT ? max(pc.epoch - 1.0, 0.0) : pc.epoch);
    out_scalar = payload.scalar;
    out_map_uv0 = vec4(in_uv, in_uv);
    out_map_uv1 = vec4(0.0);
}
