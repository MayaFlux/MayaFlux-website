// What stands on the land, and where. The land needs to know as well, for the shade under it.

const ivec2 THINGS = ivec2(160, 80); // one for every eighty cells
const int NOTHING = -1, TREE = 0, CYPRESS = 1, UNDERGROWTH = 2, HOUSE = 3, TOWER = 4;

/** The cell a thing stands on. */
uvec2 stands_on(int thing)
{
    uint seed = uint(thing) * 31u;
    return uvec2(
        (vec2(thing % THINGS.x, thing / THINGS.x) + vec2(chance(seed + 2u), chance(seed + 3u)))
        * vec2(8.0, 10.0));
}

/** Woods in one place, a village in the next, and clearings between them. */
int kind_of(int thing, vec3 way, float land)
{
    uint seed = uint(thing) * 31u;
    vec3 q = way * 6.5;
    float settled =
        sin(q.x * 1.3 + 2.0 * sin(q.y * 0.9)) + sin(q.y * 1.7 + 1.5 * sin(q.x * 1.1 + 2.0));
    float pick = chance(seed + 5u);
    if (abs(settled - 0.15) < 0.16)
        return pick < 0.7 ? UNDERGROWTH : NOTHING;
    if (settled > 0.15 && land > 0.22)
        return land > 0.45 && pick > 0.90 ? TOWER
            : pick > 0.52                 ? HOUSE
            : pick > 0.30                 ? UNDERGROWTH
            : pick > 0.16                 ? CYPRESS
                                          : TREE;
    return pick < 0.24 ? UNDERGROWTH : pick < 0.90 ? TREE : CYPRESS;
}

/** How much of it there is, by how well its cell knows you. */
float grown_by(int thing, float trust)
{
    return clamp(
        smoothstep(0.50, 0.86, trust) * 1.5 - 0.5 * chance(uint(thing) * 31u + 4u), 0.0, 1.0);
}

float large(int thing, int kind)
{
    float c = chance(uint(thing) * 31u + 7u);
    return kind <= CYPRESS ? mix(0.60, 1.45, c * c) : mix(0.85, 1.20, c);
}

/** Where a way out of the body meets the land, seen from above. */
vec2 from_above(vec3 way) { return vec2(way.x, -way.y) * 1.6 / way.z; }
