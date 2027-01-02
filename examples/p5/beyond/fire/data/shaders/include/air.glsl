// What every stage of the air knows. In what burns, x is heat, y smoke, z what is left to burn, and w light.

const uvec3 AIR = uvec3(128u, 192u, 128u);
const vec3 LOWEST = vec3(-1.0, 0.0, -1.0);
const float CELL = 2.0 / 128.0;

uint at(ivec3 c)
{
    uvec3 k = uvec3(clamp(c, ivec3(0), ivec3(AIR) - 1));
    return (k.z * AIR.y + k.y) * AIR.x + k.x;
}

float corner(ivec3 c)
{
    uint n = uint(c.x + 512) * 7919u + uint(c.y + 512) * 104729u + uint(c.z + 512) * 1299709u;
    n = (n ^ 61u) ^ (n >> 16u);
    n *= 9u;
    n ^= n >> 4u;
    n *= 0x27d4eb2du;
    n ^= n >> 15u;
    return float(n) / 4294967295.0;
}

float rough(vec3 p)
{
    ivec3 c = ivec3(floor(p));
    vec3 f = p - vec3(c);
    f = f * f * (3.0 - 2.0 * f);
    vec4 low = vec4(corner(c), corner(c + ivec3(1, 0, 0)), corner(c + ivec3(0, 1, 0)), corner(c + ivec3(1, 1, 0)));
    vec4 high = vec4(corner(c + ivec3(0, 0, 1)), corner(c + ivec3(1, 0, 1)), corner(c + ivec3(0, 1, 1)), corner(c + ivec3(1, 1, 1)));
    vec4 m = mix(low, high, f.z);
    return mix(mix(m.x, m.y, f.x), mix(m.z, m.w, f.x), f.y);
}
