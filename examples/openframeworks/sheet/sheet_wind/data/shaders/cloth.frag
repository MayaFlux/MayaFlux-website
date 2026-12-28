#version 460

layout(location = 0) in vec3 in_place;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec2 in_grid;
layout(location = 3) in vec4 in_rift;
layout(location = 4) in vec2 in_strain;
layout(location = 0) out vec4 out_color;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise(vec2 p)
{
    vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}

void main()
{
    // Between the two sides of a tear there is nothing.
    if (in_rift.y > 0.999 && abs(in_rift.x) < 0.999) discard;

    float near = abs(in_rift.z);
    vec3 facet = normalize(cross(dFdx(in_place), dFdy(in_place)));
    if (near < 2.0 && abs(facet.z) < 0.4 * abs(normalize(in_normal).z)) discard; // stretched across a tear

    const float threads = 6.0; // to a cell
    vec2 t = in_grid * threads;

    // Threads at an edge end where they like, so the edge is hairy and not cut.
    float edge = abs(in_rift.z);
    float strand = t.x;
    float reach = 0.10 + 0.55 * pow(hash(vec2(floor(strand), in_rift.x)), 5.0) + 0.10 * noise(vec2(strand * 0.15, 3.0));
    float loose = 1.0 - smoothstep(0.0, 0.62, edge);
    float lone = abs(fract(strand) - 0.5);
    if (edge < 0.62 - reach && lone > 0.16) discard;
    if (edge < 0.02) discard;

    // Over and under.
    vec2 f = fract(t) - 0.5;
    bool over = mod(floor(t.x) + floor(t.y), 2.0) < 1.0;
    vec2 bend = over ? vec2(f.x, 0.35 * f.y) : vec2(0.35 * f.x, f.y);
    float far = 1.0 - smoothstep(0.22, 0.55, max(fwidth(t.x), fwidth(t.y)));
    vec3 n = normalize(in_normal + far * 0.55 * vec3(bend.x, -bend.y, 0.0));
    float hole = far * smoothstep(0.36, 0.5, abs(f.x)) * smoothstep(0.36, 0.5, abs(f.y));

    vec3 eye = normalize(vec3(0.35, -0.5, 3.1) - in_place);
    if (dot(n, eye) < 0.0) n = -n;

    float slub = 0.82 + 0.3 * noise(vec2(t.x * 0.06, floor(t.y))) * noise(vec2(floor(t.x), t.y * 0.06) + 7.0);
    vec3 linen = vec3(0.78, 0.70, 0.58) * slub;

    vec3 front = normalize(vec3(-0.85, 0.5, 0.32));
    vec3 lamp = vec3(0.5, 0.35, -1.5) - in_place; // behind it
    float through = pow(max(dot(normalize(lamp), -normalize(vec3(in_normal.xy, abs(in_normal.z)))), 0.0), 3.0) / (0.25 + 0.55 * dot(lamp, lamp));
    float lit = max(dot(n, front), 0.0);
    float gleam = pow(max(dot(n, normalize(front + eye)), 0.0), 28.0);

    vec3 c = linen * (vec3(0.012, 0.018, 0.035) + vec3(0.30, 0.38, 0.52) * lit * lit);
    c += vec3(1.0, 0.48, 0.16) * linen * through * (0.75 + 1.6 * hole + 0.6 * loose);
    c += vec3(0.9, 0.95, 1.0) * gleam * 0.12;
    // Where it was sewn: the cloth puckers, and one red thread goes back and forth.
    float seam = abs(in_rift.w);
    if (seam < 1.2) {
        c *= 0.62 + 0.38 * smoothstep(0.0, 1.2, seam + 0.25 * abs(sin(4.0 * in_grid.x)));
        float across = abs(fract(in_grid.x * 0.9) - 0.5) * 2.0 - 0.5;
        float stitch = smoothstep(0.17, 0.10, abs(in_rift.w - 1.1 * across) * 0.55);
        c = mix(c, vec3(0.62, 0.05, 0.04) * (0.25 + 1.3 * lit + 0.6 * through), stitch * step(seam, 0.62));
    }

    out_color = vec4(c / (1.0 + 0.35 * c), 1.0);
}
