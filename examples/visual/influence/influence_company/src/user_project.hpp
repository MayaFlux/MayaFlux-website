#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/Kakshya/NDData/MeshInsertion.hpp"

void settings() { }

using MayaFlux::Nodes::Network::DeriveOperator;
using MayaFlux::Nodes::Network::DuctNetwork;
using MayaFlux::Nodes::Network::RelationNetwork;
using MayaFlux::Nodes::Network::RelationSlot;
using MayaFlux::Nodes::Network::ResonatorNetwork;
using MayaFlux::Nodes::Network::Source;
using MayaFlux::Nodes::Network::StepOperator;

// ---------------------------------------------------------------------------
// Ways of shaping: each acts on one face and leaves faces the next can act on.
// ---------------------------------------------------------------------------

struct Face {
    std::array<glm::vec3, 4> p;

    glm::vec3 at(float u, float v) const
    {
        return glm::mix(glm::mix(p[0], p[1], u), glm::mix(p[3], p[2], u), v);
    }
    glm::vec3 centre() const { return 0.25F * (p[0] + p[1] + p[2] + p[3]); }
    glm::vec3 cross() const { return glm::cross(p[2] - p[0], p[3] - p[1]); }
    glm::vec3 normal() const
    {
        const glm::vec3 c = cross();
        const float length = glm::length(c);
        return length > 1e-12F ? c / length : glm::vec3(0.0F, 1.0F, 0.0F);
    }
    float size() const { return std::sqrt(0.5F * glm::length(cross())); }
};

using Faces = std::vector<Face>;

/** The face pulled toward its centre, turned about its normal and lifted. */
inline Face lifted(
    const Face& f, float scale, float turn, float rise, glm::vec3 lean = glm::vec3(0.0F))
{
    const glm::vec3 m = f.centre();
    const glm::vec3 n = f.normal();
    const glm::mat3 spin(glm::rotate(glm::mat4(1.0F), turn, n));
    Face out;
    for (int i = 0; i < 4; ++i) {
        out.p[i] = m + scale * (spin * (f.p[i] - m)) + rise * n + lean;
    }
    return out;
}

inline void walls(const Face& from, const Face& to, Faces& out)
{
    for (int i = 0; i < 4; ++i) {
        const int k = (i + 1) % 4;
        out.push_back({ { from.p[i], from.p[k], to.p[k], to.p[i] } });
    }
}

/** A spiral that tightens as it grows, as a shell does. */
inline void spiral(const Face& f, Faces& out)
{
    const float s = f.size();
    const glm::vec3 axis = glm::normalize(f.p[1] - f.p[0]);
    const glm::vec3 drift = 0.035F * s * axis;

    Face held = f;
    glm::vec3 heading = f.normal();
    float step = 0.34F * s;
    for (int k = 0; k < 15; ++k) {
        const glm::mat3 curl(glm::rotate(glm::mat4(1.0F), 0.4F, axis));
        const glm::vec3 from = held.centre();
        const glm::vec3 to = from + step * heading + drift;
        Face next;
        for (int i = 0; i < 4; ++i) {
            next.p[i] = to + 0.91F * (curl * (held.p[i] - from));
        }
        walls(held, next, out);
        held = next;
        heading = curl * heading;
        step *= 0.93F;
    }
    out.push_back(held);
}

/** Two stalks lean apart and a thin skin is stretched between them. */
inline void membrane(const Face& f, Faces& out)
{
    out.push_back(f);
    const float s = f.size();
    const glm::vec3 n = f.normal();
    constexpr int cells = 5;

    const auto stalk = [&](float u, float away, float high, float t) {
        const glm::vec3 foot = f.at(u, 0.5F);
        const glm::vec3 lean = glm::normalize(f.at(u, 0.5F) - f.centre());
        return foot + s * (high * t * n + away * t * t * lean);
    };
    const auto skin = [&](float a, float b) {
        const glm::vec3 one = stalk(0.12F, 0.7F, 1.25F, b);
        const glm::vec3 two = stalk(0.88F, 0.55F, 0.8F, b);
        const float belly = std::sin(glm::pi<float>() * a);
        const glm::vec3 sag = 0.45F * s * belly * b * glm::normalize(f.p[3] - f.p[0]);
        return glm::mix(one, two, a) + sag - 0.3F * s * belly * b * b * n;
    };

    for (int i = 0; i < cells; ++i) {
        for (int j = 0; j < cells; ++j) {
            const float a0 = float(i) / cells;
            const float a1 = float(i + 1) / cells;
            const float b0 = float(j) / cells;
            const float b1 = float(j + 1) / cells;
            const Face front { { skin(a0, b0), skin(a1, b0), skin(a1, b1), skin(a0, b1) } };
            const glm::vec3 thick = 0.018F * s * front.normal();
            out.push_back({ { front.p[0] + thick, front.p[1] + thick, front.p[2] + thick,
                front.p[3] + thick } });
            out.push_back({ { front.p[1] - thick, front.p[0] - thick, front.p[3] - thick,
                front.p[2] - thick } });
        }
    }

    for (const float u : { 0.12F, 0.88F }) {
        const float away = u < 0.5F ? 0.7F : 0.55F;
        const float high = u < 0.5F ? 1.25F : 0.8F;
        const auto ring = [&](float t) {
            const glm::vec3 m = stalk(u, away, high, t);
            const float r = 0.07F * s * (1.0F - 0.6F * t);
            const glm::vec3 x = r * glm::normalize(f.p[1] - f.p[0]);
            const glm::vec3 y = r * glm::normalize(glm::cross(n, x));
            return Face { { m - x - y, m + x - y, m + x + y, m - x + y } };
        };
        for (int k = 0; k < cells; ++k) {
            walls(ring(float(k) / cells), ring(float(k + 1) / cells), out);
        }
    }
}

/** Cords that leave one part and arrive at another, along the way each was facing. */
inline void bridge(const Faces& faces, Faces& out)
{
    out = faces;
    std::vector<bool> taken(faces.size(), false);
    const size_t stride = std::max<size_t>(1, faces.size() / 60);

    for (size_t i = 0; i < faces.size(); i += stride) {
        if (taken[i]) {
            continue;
        }
        const Face& one = faces[i];
        const float s = one.size();
        size_t partner = i;
        float best = 1e9F;
        for (size_t j = 0; j < faces.size(); ++j) {
            const float apart = glm::distance(one.centre(), faces[j].centre());
            const float miss
                = std::abs(apart - 2.2F * s) + s * glm::dot(one.normal(), faces[j].normal());
            if (!taken[j] && j != i && apart > 0.6F * s && miss < best) {
                best = miss;
                partner = j;
            }
        }
        if (partner == i) {
            continue;
        }
        taken[i] = true;
        taken[partner] = true;

        const Face& two = faces[partner];
        const float span = glm::distance(one.centre(), two.centre());
        const glm::vec3 a = one.centre();
        const glm::vec3 b = a + 0.75F * span * one.normal();
        const glm::vec3 c = two.centre() + 0.75F * span * two.normal();
        const glm::vec3 d = two.centre();
        const auto path = [&](float t) {
            const float r = 1.0F - t;
            return r * r * r * a + 3.0F * r * r * t * b + 3.0F * r * t * t * c + t * t * t * d;
        };

        constexpr int steps = 14;
        Face held {};
        glm::vec3 side = glm::normalize(one.p[1] - one.p[0]);
        for (int k = 0; k <= steps; ++k) {
            const float t = float(k) / steps;
            const glm::vec3 tangent = glm::normalize(path(t + 0.01F) - path(t - 0.01F));
            side = glm::normalize(side - glm::dot(side, tangent) * tangent);
            const glm::vec3 other = glm::cross(tangent, side);
            const float girth = s * (0.24F - 0.18F * std::sin(glm::pi<float>() * t));
            Face ring;
            for (int q = 0; q < 4; ++q) {
                const float angle = glm::quarter_pi<float>() + glm::half_pi<float>() * q + 1.6F * t;
                ring.p[q] = path(t) + girth * (std::cos(angle) * side + std::sin(angle) * other);
            }
            if (k > 0) {
                walls(held, ring, out);
            }
            held = ring;
        }
    }
}

/** A vessel standing off the face, open at the neck and wider inside than its mouth. */
inline void hollow(const Face& f, Faces& out)
{
    const float s = f.size();
    constexpr std::array<std::pair<float, float>, 7> profile { { { 0.96F, 0.34F }, { 0.46F, 0.72F },
        { 0.7F, 0.9F }, { 0.56F, 0.88F }, { 0.34F, 0.7F }, { 0.8F, 0.34F }, { 0.5F, 0.05F } } };

    Face held = f;
    for (size_t k = 0; k < profile.size(); ++k) {
        const Face next
            = lifted(f, profile[k].first, 0.2F * std::min(k, size_t { 2 }), profile[k].second * s);
        walls(held, next, out);
        held = next;
    }
    out.push_back(held);
}

/** A thin blade drawn out of the middle of the face, curling over. */
inline void ribbon(const Face& f, Faces& out)
{
    const auto strip = [&](float a, float b) {
        return Face { { f.at(a, 0.0F), f.at(b, 0.0F), f.at(b, 1.0F), f.at(a, 1.0F) } };
    };
    out.push_back(strip(0.0F, 0.42F));
    out.push_back(strip(0.58F, 1.0F));

    Face held = strip(0.42F, 0.58F);
    const glm::vec3 m = held.centre();
    const glm::vec3 along = glm::normalize(held.p[3] - held.p[0]);
    glm::vec3 heading = f.normal();
    glm::vec3 at = m;
    const float step = 0.3F * f.size();
    for (int k = 1; k <= 8; ++k) {
        const glm::mat3 curl(glm::rotate(glm::mat4(1.0F), 0.36F * k, along));
        const glm::mat3 turn(glm::rotate(glm::mat4(1.0F), 0.09F * k, f.normal()));
        at += step * (turn * (curl * heading));
        Face next;
        for (int i = 0; i < 4; ++i) {
            next.p[i] = at + (1.0F - 0.1F * k) * (turn * (curl * (strip(0.42F, 0.58F).p[i] - m)));
        }
        walls(held, next, out);
        held = next;
    }
    out.push_back(held);
}

/** A cord that leaves the face, turns on itself and returns to it. */
inline void knot(const Face& f, Faces& out)
{
    out.push_back(f);
    const glm::vec3 n = f.normal();
    const glm::vec3 from = f.at(0.2F, 0.2F);
    const glm::vec3 to = f.at(0.8F, 0.8F);
    const glm::vec3 along = to - from;
    const glm::vec3 side = glm::normalize(glm::cross(n, along));
    const float s = f.size();
    constexpr int steps = 18;

    const auto path = [&](float t) {
        const float loop = glm::two_pi<float>() * t;
        return from + t * along
            + s * (1.1F * std::sin(glm::pi<float>() * t) * n + 0.34F * std::sin(loop) * side)
            - 0.3F * std::sin(loop) * along;
    };

    std::array<glm::vec3, 4> held {};
    for (int k = 0; k <= steps; ++k) {
        const float t = k / float(steps);
        const glm::vec3 tangent = glm::normalize(path(t + 0.01F) - path(t - 0.01F));
        const glm::vec3 e1 = glm::normalize(side - glm::dot(side, tangent) * tangent);
        const glm::vec3 e2 = glm::cross(tangent, e1);
        std::array<glm::vec3, 4> ring {};
        for (int i = 0; i < 4; ++i) {
            const float a
                = glm::quarter_pi<float>() + glm::half_pi<float>() * i + glm::pi<float>() * t;
            ring[i] = path(t) + 0.13F * s * (std::cos(a) * e1 + std::sin(a) * e2);
        }
        if (k > 0) {
            for (int i = 0; i < 4; ++i) {
                const int j = (i + 1) % 4;
                out.push_back({ { held[i], held[j], ring[j], ring[i] } });
            }
        }
        held = ring;
    }
}

inline Faces cube()
{
    const auto v = [](float x, float y, float z) { return 0.5F * glm::vec3(x, y, z); };
    return {
        { { v(-1, -1, 1), v(1, -1, 1), v(1, 1, 1), v(-1, 1, 1) } },
        { { v(1, -1, -1), v(-1, -1, -1), v(-1, 1, -1), v(1, 1, -1) } },
        { { v(1, -1, 1), v(1, -1, -1), v(1, 1, -1), v(1, 1, 1) } },
        { { v(-1, -1, -1), v(-1, -1, 1), v(-1, 1, 1), v(-1, 1, -1) } },
        { { v(-1, 1, 1), v(1, 1, 1), v(1, 1, -1), v(-1, 1, -1) } },
        { { v(-1, -1, -1), v(1, -1, -1), v(1, -1, 1), v(-1, -1, 1) } },
    };
}

inline void apply(char word, const Face& f, Faces& out)
{
    switch (word) {
    case 'P':
        spiral(f, out);
        break;
    case 'M':
        membrane(f, out);
        break;
    case 'H':
        hollow(f, out);
        break;
    case 'R':
        ribbon(f, out);
        break;
    case 'K':
        knot(f, out);
        break;
    default:
        out.push_back(f);
    }
}

/** One gesture, on the faces that look toward a side, drawn out of them as far as it has grown. */
inline void teach(Faces& faces, char word, const glm::vec3& side, float grown)
{
    constexpr size_t most = 16000;
    Faces rest;
    Faces chosen;
    for (const auto& f : faces) {
        const bool facing = glm::dot(glm::normalize(f.centre()), side) > 0.55F && f.size() > 0.07F;
        (facing ? chosen : rest).push_back(f);
    }

    if (word == 'B') {
        Faces joined;
        bridge(chosen, joined);
        const size_t cords = grown * (joined.size() - chosen.size());
        joined.resize(chosen.size() + cords);
        rest.insert(rest.end(), joined.begin(), joined.end());
        faces = std::move(rest);
        return;
    }

    Faces next = std::move(rest);
    for (const auto& f : chosen) {
        if (next.size() > most) {
            next.push_back(f);
            continue;
        }
        const size_t first = next.size();
        apply(word, f, next);
        if (grown >= 1.0F) {
            continue;
        }
        const glm::vec3 root = f.centre();
        for (size_t i = first; i < next.size(); ++i) {
            for (auto& p : next[i].p) {
                p = glm::mix(root, p, grown);
            }
        }
        next.push_back(f);
    }
    faces = std::move(next);
}

/** Flat faces at a fixed scale, darkened where much matter is near. */
inline Kakshya::MeshData flesh(const Faces& faces, float scale, float kind)
{
    constexpr float half = 2.0F;
    constexpr int cells = 48;
    std::vector<float> matter(cells * cells * cells, 0.0F);
    const auto cell = [&](const glm::vec3& p) {
        const glm::ivec3 c = glm::clamp(glm::ivec3((p / half * 0.5F + 0.5F) * float(cells)),
            glm::ivec3(0), glm::ivec3(cells - 1));
        return c.x + cells * (c.y + cells * c.z);
    };
    for (const auto& f : faces) {
        const float side = f.size() / half * cells * 0.5F;
        matter[cell(f.centre())] += side * side;
    }

    const auto corner_key = [](const glm::vec3& p) {
        const glm::ivec3 q = glm::ivec3(glm::round(p * 400.0F)) + glm::ivec3(1 << 15);
        return (uint64_t(q.x) << 42) | (uint64_t(q.y) << 21) | uint64_t(q.z);
    };
    std::unordered_map<uint64_t, std::vector<glm::vec3>> meeting;
    meeting.reserve(faces.size() * 2);
    for (const auto& f : faces) {
        const glm::vec3 n = f.normal();
        for (const auto& corner : f.p) {
            meeting[corner_key(corner)].push_back(n);
        }
    }

    std::vector<Kakshya::MeshVertex> vertices;
    std::vector<uint32_t> indices;
    vertices.reserve(faces.size() * 4);
    indices.reserve(faces.size() * 6);
    const auto soft = [&](const glm::vec3& corner, const glm::vec3& n) {
        glm::vec3 sum(0.0F);
        for (const auto& other : meeting[corner_key(corner)]) {
            if (glm::dot(other, n) > 0.55F) {
                sum += other;
            }
        }
        return glm::length(sum) > 1e-4F ? glm::normalize(sum) : n;
    };
    for (const auto& f : faces) {
        const glm::vec3 n = f.normal();
        const uint32_t first = vertices.size();
        for (const auto& corner : f.p) {
            float near = 0.0F;
            for (const float out : { 0.1F, 0.22F, 0.4F }) {
                near += std::min(matter[cell(corner + out * n)], 1.5F);
            }
            vertices.push_back({
                .position = scale * corner,
                .color = glm::vec4(corner, 1.0F),
                .uv = glm::vec2(kind, std::max(1.0F - 0.25F * near, 0.18F)),
                .normal = soft(corner, n),
            });
        }
        for (const uint32_t i : { 0U, 1U, 2U, 0U, 2U, 3U }) {
            indices.push_back(first + i);
        }
    }

    auto data = Kakshya::MeshData::empty();
    Kakshya::MeshInsertion into(data.vertex_variant, data.index_variant);
    const auto layout = Kakshya::VertexLayout::for_meshes(sizeof(Kakshya::MeshVertex));
    into.insert_flat(std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(vertices.data()),
                         vertices.size() * sizeof(Kakshya::MeshVertex)),
        std::span<const uint32_t>(indices), layout);
    data.layout = layout;
    data.layout.vertex_count = vertices.size();
    return data;
}

// ---------------------------------------------------------------------------
// The score: where the company gathers, where you look from, and what is due when.
// ---------------------------------------------------------------------------

/** @brief Who is in the piece and how long it runs. */
constexpr struct {
    uint32_t count = 6;
    float length = 168.0F;
    /** The piece begins this far in, which shortens the time the first body is alone. */
    float opens = 2.0F;
    uint32_t others = count + 1; // the other bodies, and you
    float step_time = 1.0F / 60.0F;
    float body_radius = 0.36F;
    size_t remembered = 3;
} troupe;

using Road = Kinesis::TimedValues<glm::vec3>;

/** A smooth road through keys at their times. */
Road road(const std::vector<double>& at, const std::vector<glm::vec3>& keys)
{
    std::vector<glm::vec3> slope(keys.size(), glm::vec3(0.0F));
    for (size_t k = 1; k + 1 < keys.size(); ++k) {
        const float seconds = at[k + 1] - at[k - 1];
        slope[k] = (keys[k + 1] - keys[k - 1]) / seconds;
    }
    return *Road::create({ .times = *Kinesis::TimeSampling::acyclic(at),
        .values = keys,
        .in_tangents = slope,
        .out_tangents = slope,
        .default_mode = Kinesis::KeyInterpolation::CubicSpline });
}

/** How far the close camera has taken over: eases in once everyone is here, then out. */
Kinesis::TimedValues<float> closeness()
{
    const std::vector<float> flat(4, 0.0F);
    return *Kinesis::TimedValues<float>::create(
        { .times = *Kinesis::TimeSampling::acyclic({ 101.0, 108.0, 127.0, 134.0 }),
            .values = { 0.0F, 1.0F, 1.0F, 0.0F },
            .in_tangents = flat,
            .out_tangents = flat,
            .default_mode = Kinesis::KeyInterpolation::CubicSpline });
}

/** How the first body stands while it is alone: a little turned, so its frills have depth. */
glm::quat first_pose()
{
    return glm::angleAxis(glm::radians(-18.0F), glm::vec3(1.0F, 0.0F, 0.0F))
        * glm::angleAxis(glm::radians(34.0F), glm::vec3(0.0F, 1.0F, 0.0F));
}

struct Place {
    bool present;
    glm::vec3 offset;
};

/** Behind the membrane, far enough apart that nothing is near anything. */
glm::vec3 wings(uint32_t i)
{
    const std::array<glm::vec2, troupe.count> spot { { { -4.0F, 2.0F }, { 0.0F, 2.8F }, { 4.0F, 2.0F },
        { -4.0F, -2.0F }, { 0.0F, -2.8F }, { 4.0F, -2.0F } } };
    return { spot[i], -4.6F };
}

glm::vec3 ring(float radius, float angle)
{
    return { radius * std::cos(angle), 0.72F * radius * std::sin(angle),
        0.3F * radius * std::sin(2.0F * angle) };
}

/** Each body's place in the formation of the moment. */
Place place(uint32_t i, float t)
{
    constexpr float turn = 6.2831853F;
    const Place away { false, glm::vec3(0.0F) };
    const auto round = [&](float radius, float speed, uint32_t of) {
        return Place { true, ring(radius, speed * t + turn * i / of) };
    };

    if (t < 20.0F) {
        return i == 0 ? Place { true, glm::vec3(0.0F) } : away;
    }
    if (t < 44.0F) {
        return i < 2 ? round(0.52F, 0.22F, 2) : away;
    }
    if (t < 72.0F) {
        return i < 3 ? round(0.66F, 0.17F, 3) : away;
    }
    if (t < 100.0F) {
        return i < 3 ? round(0.56F, -0.3F, 3) : away;
    }
    if (t < 130.0F) {
        return round(i % 2 == 0 ? 0.75F : 1.3F, 0.2F, troupe.count);
    }
    if (t < 146.0F) {
        return round(2.5F, 0.07F, troupe.count);
    }
    return i == 2 ? Place { true, glm::vec3(0.0F) } : away;
}

/** What a body is doing: it decides how it moves and how its pipe is played. */
enum Temper { Drift, Dart, Cling, Recoil, Hold };

struct Cue {
    float t;
    uint32_t body;
    Temper temper;
};

const std::vector<Cue> cues {
    { 0.5F, 0, Hold }, { 11, 0, Drift }, { 20, 1, Dart }, { 24, 0, Cling }, { 27, 1, Cling },
    { 37, 0, Hold }, { 39, 1, Hold }, { 44, 2, Dart }, { 48, 0, Drift }, { 50, 1, Drift },
    { 53, 2, Cling }, { 64, 0, Recoil }, { 67, 1, Dart }, { 72, 0, Cling }, { 72.2F, 1, Cling },
    { 72.4F, 2, Cling }, { 94, 2, Hold }, { 100, 3, Dart }, { 102, 4, Dart }, { 104, 5, Dart },
    { 106, 0, Dart }, { 110, 1, Recoil }, { 112, 3, Cling }, { 116, 4, Cling },
    { 121, 5, Cling }, { 130, 0, Recoil }, { 130.2F, 1, Recoil }, { 130.4F, 2, Recoil },
    { 130.6F, 3, Recoil }, { 130.8F, 4, Recoil }, { 131, 5, Recoil }, { 137, 2, Drift },
    { 146, 2, Hold }, { 158, 2, Drift }
};

struct Lesson {
    float t;
    uint32_t pupil;
    uint32_t giver;
};

/** The order gestures travel in, so the last has what the first was born with. */
const std::vector<Lesson> lessons { { 32, 1, 0 }, { 75, 2, 1 }, { 81, 0, 2 }, { 88, 1, 2 },
    { 108, 3, 2 }, { 114, 4, 3 }, { 120, 5, 4 }, { 148, 2, 5 } };

// ---------------------------------------------------------------------------
// The company
// ---------------------------------------------------------------------------

constexpr uint32_t near_of(uint32_t i, uint32_t j) { return i * troupe.others + j; }
constexpr uint32_t gives_of(uint32_t i, uint32_t j) { return troupe.count * troupe.others + i * troupe.others + j; }
constexpr uint32_t trio_of(uint32_t i) { return 2 * troupe.count * troupe.others + i; }
constexpr uint32_t breath_of(uint32_t i) { return 2 * troupe.count * troupe.others + troupe.count + i; }
constexpr uint32_t murmur_of(uint32_t i) { return 2 * troupe.count * troupe.others + 2 * troupe.count + i; }
constexpr uint32_t slot_total = 2 * troupe.count * troupe.others + 3 * troupe.count;

struct Taught {
    char word;
    glm::vec3 side;
    float grown;
};

struct Body {
    std::shared_ptr<Nexus::Presence> agent;
    std::shared_ptr<Buffers::MeshBuffer> mesh;
    std::shared_ptr<Nexus::InfluenceList> reached;
    std::shared_ptr<DuctNetwork> pipe;
    std::shared_ptr<ResonatorNetwork> mouth;
    std::vector<Taught> taught;
    glm::vec3 at;
    glm::vec3 velocity { 0.0F };
    glm::vec3 spin { 0.0F };
    glm::quat facing { 1.0F, 0.0F, 0.0F, 0.0F };
    glm::vec3 colour;
    Temper temper = Drift;
    double pitch;
    double length;
    double accent = 0.0;
    float size;
    float kind;
    char born;
};

/** @brief The membrane behind them. */
constexpr struct {
    uint32_t wide = 144;
    uint32_t tall = 84;
    glm::vec2 span { 24.0F, 15.0F };
    float depth = -2.4F;
} sheet;

struct World {
    std::array<Body, troupe.count> bodies;
    std::shared_ptr<RelationNetwork> relation;
    std::shared_ptr<Nexus::Locus> eye;
    std::shared_ptr<Nexus::Expanse> stage;
    std::shared_ptr<Buffers::MeshBuffer> membrane;
    std::shared_ptr<Nexus::InfluenceList> behind;
    std::vector<Nexus::Influence<Nexus::InfluenceBlock>::Target> night;
    std::vector<float> height;
    std::vector<float> speed;
    std::optional<Road> stage_road;
    std::optional<Road> eye_road;
    std::optional<Road> close_road;
    std::optional<Kinesis::TimedValues<float>> close;
    std::shared_ptr<Memory::OwnedCell<Kinesis::Viewpoint>> view;
    Memory::OwnedCell<Kinesis::Viewpoint>::Driver composer = 0;
    Memory::OwnedCell<Kinesis::Viewpoint>::Driver hand = 0;
    Kinesis::Stochastic::Stochastic chance { Kinesis::Stochastic::Algorithm::UNIFORM, 7 };
    glm::vec3 gaze { 0.0F };
    double started = 0.0;
    float played = troupe.opens;
    uint32_t frame = 0;
};

float level(const World& w, uint32_t slot) { return w.relation->get_slot(slot).level; }

/** Seconds on the frame clock. */
double seconds_now()
{
    constexpr auto clock = Vruta::ProcessingToken::FRAME_ACCURATE;
    const double units = get_scheduler()->current_units(clock);
    return units / get_scheduler()->get_rate(clock);
}

/** Its own gesture, then whatever it was taught, each on the side it was reached from. */
Kakshya::MeshData grow(const Body& b)
{
    Faces faces;
    for (const auto& f : cube()) {
        apply(b.born, f, faces);
    }
    if (b.born == 'B') {
        Faces joined;
        bridge(faces, joined);
        faces = std::move(joined);
    }
    /* The first body arrives already frilled on the side you meet it from. */
    if (b.born == 'P') {
        const glm::vec3 front = glm::inverse(first_pose()) * glm::vec3(0.0F, 0.0F, 1.0F);
        teach(faces, 'R', front, 1.0F);
    }
    for (const auto& lesson : b.taught) {
        teach(faces, lesson.word, lesson.side, lesson.grown);
    }
    return flesh(faces, b.size, b.kind);
}

void reshape(Body& b) { b.mesh->write_frame(std::make_shared<const Kakshya::MeshData>(grow(b))); }

/** Press into the membrane where something is, seen from the front. */
void strike(World& w, const glm::vec3& at, float force)
{
    const glm::vec2 on((at.x / sheet.span.x + 0.5F) * sheet.wide, (0.5F - at.y / sheet.span.y) * sheet.tall);
    for (int y = int(on.y) - 3; y <= int(on.y) + 3; ++y) {
        for (int x = int(on.x) - 3; x <= int(on.x) + 3; ++x) {
            if (x < 1 || y < 1 || x >= int(sheet.wide) - 1 || y >= int(sheet.tall) - 1) {
                continue;
            }
            const float d = glm::distance(on, glm::vec2(x, y)) / 3.0F;
            w.speed[y * sheet.wide + x] += force * std::max(0.0F, 1.0F - d * d);
        }
    }
}

/** The membrane is a wave: what presses it travels on, crosses and returns. */
Kakshya::MeshData ripple(World& w)
{
    for (int pass = 0; pass < 2; ++pass) {
        for (uint32_t y = 1; y < sheet.tall - 1; ++y) {
            for (uint32_t x = 1; x < sheet.wide - 1; ++x) {
                const uint32_t i = y * sheet.wide + x;
                const float around
                    = w.height[i - 1] + w.height[i + 1] + w.height[i - sheet.wide] + w.height[i + sheet.wide];
                w.speed[i] = 0.994F * (w.speed[i] + 0.24F * (around - 4.0F * w.height[i]));
            }
        }
        for (size_t i = 0; i < w.height.size(); ++i) {
            w.height[i] = 0.999F * (w.height[i] + w.speed[i]);
        }
    }
    return Kinesis::generate_explicit_surface(w.height, sheet.wide, sheet.tall, sheet.span, 0.6F);
}

/** Chance with a seed, so every performance takes the same turns. */
glm::vec3 somewhere(World& w)
{
    const float x = w.chance(-1.0, 1.0);
    const float y = w.chance(-1.0, 1.0);
    const float z = w.chance(-0.5, 0.5);
    return glm::normalize(glm::vec3(x, y, z) + glm::vec3(1e-4F));
}

/** A new temper, and what entering it does at once. */
void take_up(World& w, uint32_t i, Temper temper)
{
    Body& b = w.bodies[i];
    if (b.temper == temper) {
        return;
    }
    b.temper = temper;
    if (temper == Dart || temper == Recoil) {
        b.accent = 1.0;
        b.velocity += (temper == Dart ? 1.3F : 0.9F) * somewhere(w);
        b.spin += 4.0F * somewhere(w);
        strike(w, b.at, temper == Dart ? -0.4F : 0.3F);
    }
}

/** A body writes into itself something of the other's that it does not yet have. */
void learn(World& w, uint32_t i, uint32_t j)
{
    Body& pupil = w.bodies[i];
    const Body& giver = w.bodies[j];

    std::string offered;
    for (const auto& lesson : giver.taught) {
        offered.insert(offered.begin(), lesson.word);
    }
    offered.push_back(giver.born);

    std::string known(1, pupil.born);
    for (const auto& lesson : pupil.taught) {
        known.push_back(lesson.word);
    }

    const size_t fresh = offered.find_first_not_of(known);
    if (fresh == std::string::npos) {
        return;
    }
    if (pupil.taught.size() == troupe.remembered) {
        pupil.taught.erase(pupil.taught.begin());
    }
    pupil.taught.push_back({ offered[fresh], glm::normalize(giver.at - pupil.at), 0.04F });
    pupil.accent = 1.0;
    if (!pupil.pipe->set_length(pupil.length * (1.0 + 0.17 * pupil.taught.size()))) {
        MF_WARN(Journal::Component::USER, Journal::Context::UserCode, "body {} keeps its voice", i);
    }
}

/** The cues and lessons as one sequence, each step waiting for the gap since the one before. */
void perform(World& w)
{
    std::vector<std::pair<double, std::function<void()>>> timed;
    for (const auto& cue : cues) {
        timed.emplace_back(cue.t, [&w, cue] { take_up(w, cue.body, cue.temper); });
    }
    for (const auto& lesson : lessons) {
        timed.emplace_back(lesson.t, [&w, lesson] { learn(w, lesson.pupil, lesson.giver); });
    }
    std::ranges::stable_sort(timed, {}, [](const auto& step) { return step.first; });

    double before = troupe.opens;
    for (auto& [at, action] : timed) {
        const double gap = std::max(at - before, 0.0);
        before = std::max(at, before);
        at = gap;
    }
    schedule_sequence(std::move(timed), "", Vruta::ProcessingToken::FRAME_ACCURATE);
    w.started = seconds_now();
}

/** Back to the beginning: everyone forgets, and the same things happen again. */
void begin(World& w)
{
    w.played = troupe.opens;
    w.chance.seed(7);
    for (auto& b : w.bodies) {
        b.taught.clear();
        if (!b.pipe->set_length(b.length)) {
            MF_WARN(Journal::Component::USER, Journal::Context::UserCode, "a body keeps its voice");
        }
        reshape(b);
    }
    perform(w);
}

/** Drawn to its place in the formation, and on the way there as erratic as its temper. */
void move(World& w)
{
    const float t = w.played;
    const glm::vec3 stage = *w.stage_road->sample(t);
    for (uint32_t i = 0; i < troupe.count; ++i) {
        Body& b = w.bodies[i];
        const Place here = place(i, t);
        const glm::vec3 target = here.present ? stage + here.offset : wings(i);
        const glm::vec3 p = b.at;

        const float pull
            = !here.present ? 1.6F : (b.temper == Cling ? 3.4F : (b.temper == Dart ? 1.2F : 2.1F));
        glm::vec3 push = pull * (target - p);

        const float wild = b.temper == Hold ? 0.08F : (b.temper == Cling ? 0.2F : 0.55F);
        push += wild
            * glm::vec3(std::sin(1.7F * p.y + 0.7F * t + i) + std::cos(2.3F * p.z - 1.4F * t),
                std::sin(2.1F * p.z + 1.1F * t) + std::cos(1.9F * p.x + 0.9F * t + 2.0F * i),
                0.6F * (std::sin(1.6F * p.x - 1.3F * t) + std::cos(2.6F * p.y + 0.8F * t)));

        for (uint32_t j = 0; j < troupe.count; ++j) {
            if (i == j) {
                continue;
            }
            const glm::vec3 to = w.bodies[j].at - p;
            const float d = std::max(glm::length(to), 1e-3F);
            const glm::vec3 aim = to / d;
            const float near = level(w, near_of(i, j));
            if (b.temper == Cling) {
                push += 1.4F * near * glm::cross(aim, glm::vec3(0.0F, 0.0F, 1.0F));
            } else if (b.temper == Recoil) {
                push -= 2.0F * near * aim;
            }
            push -= 9.0F * std::max(0.9F - d, 0.0F) * aim;
        }

        const float damping = b.temper == Hold ? 0.93F : (b.temper == Dart ? 0.972F : 0.958F);
        b.velocity = damping * b.velocity + troupe.step_time * push;
        const float speed = glm::length(b.velocity);
        if (speed > 2.6F) {
            b.velocity *= 2.6F / speed;
        }
        b.at += troupe.step_time * b.velocity;

        if (i == 0 && t < 11.0F) {
            b.spin = glm::vec3(0.0F);
            b.facing = first_pose();
        }
        b.spin *= b.temper == Hold ? 0.9F : 0.965F;
        const float turn = glm::length(b.spin);
        if (turn > 1e-3F) {
            b.facing = glm::normalize(glm::angleAxis(turn * troupe.step_time, b.spin / turn) * b.facing);
        }
        b.agent->set(Nexus::PlacementControls { .position = b.at, .orientation = b.facing });

        if ((p.z - sheet.depth) * (b.at.z - sheet.depth) < 0.0F) {
            strike(w, b.at, b.at.z > sheet.depth ? 0.6F : -0.5F);
        }
        if (speed > 0.9F) {
            strike(w, b.at, -0.02F * speed);
        }
        if (level(w, breath_of(i)) > 0.2F) {
            strike(w, b.at, 0.04F * std::sin(14.0F * t));
        }
    }

    const glm::vec3 half(1.6F, 1.1F, 0.9F);
    w.stage->set(Nexus::ExpanseControls {
        .bounds = Kinesis::AABB3D { .min = stage - half, .max = stage + half } });
}

/** The composed camera: along its own road, always looking at whoever is on the stage. */
void look(World& w)
{
    const glm::vec3 stage = *w.stage_road->sample(w.played);
    glm::vec3 centre(0.0F);
    float held = 0.0F;
    for (uint32_t i = 0; i < troupe.count; ++i) {
        if (place(i, w.played).present) {
            centre += w.bodies[i].at;
            held += 1.0F;
        }
    }
    /* Close in, the eye moves from one body to the next instead of holding them all. */
    const float close = *w.close->sample(w.played);
    const size_t turn = w.played / 2.6F;
    glm::vec3 wanted = held > 0.0F ? centre / held : stage;
    wanted = glm::mix(wanted, w.bodies[turn % troupe.count].at, 0.65F * close);
    w.gaze = glm::mix(w.gaze, wanted, glm::mix(0.035F, 0.06F, close));

    const glm::vec3 wide_eye = 1.5F * *w.eye_road->sample(w.played);
    glm::vec3 eye = stage + glm::mix(wide_eye, *w.close_road->sample(w.played), close);
    for (const auto& b : w.bodies) {
        const glm::vec3 away = eye - b.at;
        const float d = glm::length(away);
        const float room = 0.95F * close;
        if (d < room && d > 1e-3F) {
            eye = b.at + away * (room / d);
        }
    }

    w.view->write(w.composer,
        { glm::inverse(glm::lookAt(eye, w.gaze, glm::vec3(0.0F, 1.0F, 0.0F))),
            Kinesis::frustum_from_fov(glm::radians(52.0), 16.0 / 9.0, 0.05, 60.0) });
}

/** Once a frame: the company moves, the camera follows, and what changed is drawn again. */
void live(World& w)
{
    w.played = troupe.opens + seconds_now() - w.started;
    ++w.frame;
    if (w.played >= troupe.length) {
        begin(w);
    }

    move(w);
    look(w);
    if (w.frame % 2 == 0) {
        w.membrane->write_frame(std::make_shared<const Kakshya::MeshData>(ripple(w)));
    }
    for (uint32_t i = 0; i < troupe.count; ++i) {
        Body& b = w.bodies[i];
        if (!b.taught.empty() && b.taught.back().grown < 1.0F && w.frame % troupe.count == i) {
            const float grown = b.taught.back().grown + troupe.count * troupe.step_time / 4.0F;
            b.taught.back().grown = std::min(1.0F, grown);
            reshape(b);
        }
    }
}

// ---------------------------------------------------------------------------
// What each is to each: the relation computes it, a frame at a time.
// ---------------------------------------------------------------------------

void relate(World& w)
{
    auto& n = w.relation;
    for (uint32_t i = 0; i < slot_total; ++i) {
        n->add_slot({ .active = false });
    }

    for (uint32_t i = 0; i < troupe.count; ++i) {
        std::vector<size_t> company;
        for (uint32_t j = 0; j < troupe.others; ++j) {
            if (i == j) {
                continue;
            }
            n->add<DeriveOperator>(gives_of(i, j),
                std::vector<size_t> { near_of(i, j), gives_of(i, j) },
                [](std::span<const double> in) { return in[1] + 0.04 * (in[0] - in[1]); });
            company.push_back(gives_of(i, j));
        }

        n->add<DeriveOperator>(
            trio_of(i), company,
            [](const std::vector<double>& in, std::span<double>) {
                return std::ranges::count_if(in, [](double v) { return v > 0.3; }) >= 3;
            },
            std::vector<double> {});

        n->add<DeriveOperator>(breath_of(i), std::vector<size_t> { trio_of(i), breath_of(i) },
            [](std::span<const double> in) {
                return in[1] + (in[0] > 0.5 ? 0.012 : 0.025) * (in[0] - in[1]);
            });

        std::vector<size_t> pair = company;
        pair.push_back(murmur_of(i));
        n->add<DeriveOperator>(murmur_of(i), pair, [](std::span<const double> in) {
            double first = 0.0;
            double second = 0.0;
            for (size_t k = 0; k + 1 < in.size(); ++k) {
                second = std::max(second, std::min(first, in[k]));
                first = std::max(first, in[k]);
            }
            return in.back() + 0.045 * (std::max(second, 0.75 * first) - in.back());
        });
    }

    n->add<StepOperator>(
        [&w](const std::shared_ptr<StepOperator>&, std::span<RelationSlot>, uint32_t) { live(w); });
}

/** Company blows the pipe, closeness presses the lip, and what a body is doing shapes the note. */
void sound(World& w)
{
    auto voices = vega.RelationNetwork() | Audio[0];
    auto step = voices->add<StepOperator>(
        [&w, time = 0.0](const std::shared_ptr<StepOperator>& self, std::span<RelationSlot>,
            uint32_t frames) mutable {
            const double rate_hz = Config::get_sample_rate();
            const double passed = frames / rate_hz;
            time += passed;
            for (uint32_t i = 0; i < troupe.count; ++i) {
                Body& b = w.bodies[i];
                const double trio = self->parameter("breath" + std::to_string(i));
                const double murmur = self->parameter("murmur" + std::to_string(i));
                const double here = place(i, w.played).present ? 1.0 : 0.0;
                const double alone = here * (0.3 + 0.16 * std::sin(0.55 * time + 1.7 * i));
                const double blown = std::clamp(std::max({ 1.2 * murmur, trio, alone }), 0.0, 1.0);

                const Temper temper = b.temper;
                const double lip
                    = std::clamp(murmur, 0.0, 1.0) * (temper == Cling ? 1.0 : 0.45);
                const double closing = 2600.0 * (1.0 + 0.12 * lip);
                const double rate = temper == Cling ? 4.6 : (temper == Recoil ? 9.0 : 2.3);
                const double swing = temper == Hold ? 0.003 : (temper == Cling ? 0.035 : 0.014);
                const double vibrato = swing * std::sin(glm::two_pi<double>() * rate * time + i);
                b.accent *= std::exp(-passed / 0.35);
                const double fraction
                    = blown < 0.12 ? 0.0 : std::min(0.66, 0.34 + 0.2 * blown + 0.14 * b.accent);

                b.pipe->set({ .pressure = closing * fraction * (1.0 + vibrato),
                    .resonance = 2100.0 + 700.0 * lip,
                    .reed_damping
                    = temper == Recoil ? 4800.0 : 9000.0 + 3000.0 * std::sin(0.31 * time + i),
                    .lip = lip,
                    .closing_pressure = closing });

                for (size_t k = 0; k < 3; ++k) {
                    const double formant = b.pitch * (2.0 + k * (1.0 + 1.4 * lip));
                    b.mouth->set_resonator_gain(k, 0.35 * blown / (1.0 + 2.0 * k));
                    b.mouth->retune(k, formant * (1.0 + 0.04 * std::sin(1.3 * time + 2.0 * k + i)));
                }
            }
        });
    for (uint32_t i = 0; i < troupe.count; ++i) {
        step->map("breath" + std::to_string(i), Source(w.relation, breath_of(i)));
        step->map("murmur" + std::to_string(i), Source(w.relation, murmur_of(i)));
    }
}

// ---------------------------------------------------------------------------
// Who is near: each Presence tells the relation how strongly each neighbour is here.
// ---------------------------------------------------------------------------

/** Whoever has left the reach is no longer near: a Presence only speaks of those still in it. */
void forget(World& w, uint32_t i, const Nexus::PerceptionContext& ctx)
{
    std::array<bool, troupe.others> here {};
    for (const auto& hit : ctx.spatial_results) {
        if (hit.distance_sq > 4.0F) {
            continue;
        }
        here[troupe.count] = here[troupe.count] || hit.id == w.eye->id();
        for (uint32_t j = 0; j < troupe.count; ++j) {
            here[j] = here[j] || w.bodies[j].agent->id() == hit.id;
        }
    }
    for (uint32_t j = 0; j < troupe.others; ++j) {
        if (!here[j]) {
            w.relation->get_slot(near_of(i, j)).level = 0.0;
        }
    }
}

void feel(World& w, uint32_t i, uint32_t id, float weight)
{
    const double near = std::min(1.0F, 1.7F * weight);
    if (id == w.eye->id()) {
        w.relation->get_slot(near_of(i, troupe.count)).level = near;
    }
    for (uint32_t j = 0; j < troupe.count; ++j) {
        if (j != i && w.bodies[j].agent->id() == id) {
            if (near > 0.4 && w.relation->get_slot(near_of(i, j)).level <= 0.4) {
                w.bodies[i].spin += 1.5F * somewhere(w);
            }
            w.relation->get_slot(near_of(i, j)).level = near;
        }
    }
}

// ---------------------------------------------------------------------------

/** Six instruments: each its own colour, gesture, pipe and size. */
void found(World& w)
{
    const std::array<glm::vec3, troupe.count> colours { { { 1.0F, 0.45F, 0.18F }, { 0.2F, 0.7F, 1.0F },
        { 1.0F, 0.22F, 0.55F }, { 0.35F, 1.0F, 0.5F }, { 1.0F, 0.82F, 0.28F },
        { 0.58F, 0.38F, 1.0F } } };
    const std::array<char, troupe.count> born { 'P', 'M', 'R', 'K', 'H', 'B' };
    const std::array<double, troupe.count> pitch { 196.0, 220.0, 261.6, 293.7, 329.6, 392.0 };
    const std::array<double, troupe.count> tube { 0.44, 0.39, 0.33, 0.29, 0.26, 0.22 };
    const std::array<float, troupe.count> size { 0.36F, 0.25F, 0.31F, 0.22F, 0.4F, 0.27F };
    const std::array<std::vector<double>, troupe.count> bore { { { 0.0075, 0.0075 }, { 0.006, 0.019 },
        { 0.0075, 0.008, 0.012, 0.03 }, { 0.0075, 0.0075, 0.015, 0.015, 0.0075 },
        { 0.0075, 0.011 }, { 0.009, 0.006, 0.014 } } };
    const double rate = Config::get_sample_rate();

    for (uint32_t i = 0; i < troupe.count; ++i) {
        Body& b = w.bodies[i];
        b.colour = colours[i];
        b.born = born[i];
        const Place opening = place(i, 0.0F);
        b.at = opening.present ? opening.offset : wings(i);
        b.pitch = pitch[i];
        b.length = tube[i];
        b.size = size[i];
        b.kind = i;

        b.pipe = vega.DuctNetwork(tube[i], bore[i], rate) | Audio[i % 2];
        b.pipe->set({ .scale = 19.8,
            .smoothing = 0.09,
            .resonance = 2400.0,
            .reed_damping = 9000.0,
            .noise = 0.002,
            .reed_area = 1.46e-4 });

        const std::vector<double> formants { 2.0 * b.pitch, 3.0 * b.pitch, 5.0 * b.pitch };
        const std::vector<double> sharpness { 30.0, 45.0, 60.0 };
        b.mouth = vega.ResonatorNetwork(formants, sharpness) | Audio[(i + 1) % 2];
        b.mouth->set_exciter(vega.Phasor(b.pitch, 0.6F));
        b.mouth->set_output_scale(0.045);
        for (size_t k = 0; k < 3; ++k) {
            b.mouth->set_resonator_gain(k, 0.0);
        }
    }
}

/** The bodies and the membrane behind them, each with its own list of what reaches it. */
void dress(World& w, const std::shared_ptr<Core::Window>& window)
{
    for (auto& b : w.bodies) {
        b.mesh = vega.MeshBuffer(grow(b)) | Graphics;
        b.mesh->setup_rendering({ .target_window = window, .fragment_shader = "body.frag.spv" });
        b.reached = make_persistent_shared<Nexus::InfluenceList>();
        b.reached->bind(b.mesh->get_render_processor());

        Nexus::InfluenceBlock faint;
        faint.shape = std::to_underlying(Nexus::SourceShape::Directional);
        faint.direction = glm::normalize(glm::vec3(0.5F, -0.6F, -0.6F));
        faint.intensity = 1.7F;
        faint.color = glm::vec3(0.75F, 0.82F, 1.0F);
        w.night.push_back(b.reached->target());
        w.night.back()(faint);
        faint.direction = glm::normalize(glm::vec3(-0.7F, 0.3F, -0.4F));
        faint.intensity = 0.55F;
        faint.color = glm::vec3(0.8F, 0.55F, 0.75F);
        w.night.push_back(b.reached->target());
        w.night.back()(faint);
    }

    w.height.assign(sheet.wide * sheet.tall, 0.0F);
    w.speed.assign(sheet.wide * sheet.tall, 0.0F);
    w.membrane = vega.MeshBuffer(ripple(w)) | Graphics;
    w.membrane->setup_rendering(
        { .target_window = window, .fragment_shader = "membrane.frag.spv" });
    w.membrane->get_render_processor()->set_geometry_transform(
        glm::translate(glm::mat4(1.0F), glm::vec3(0.0F, 0.0F, sheet.depth))
        * glm::rotate(glm::mat4(1.0F), glm::half_pi<float>(), glm::vec3(1.0F, 0.0F, 0.0F)));
    w.behind = make_persistent_shared<Nexus::InfluenceList>();
    w.behind->bind(w.membrane->get_render_processor());
}

/** The composed camera holds the view; F hands it to you, and back. */
std::shared_ptr<Memory::OwnedCell<Kinesis::Viewpoint>> camera_of(
    World& w, const std::shared_ptr<Core::Window>& window, const Kinesis::NavigationConfig& config)
{
    w.stage_road = road({ 0, 16, 30, 46, 62, 76, 90, 104, 124, 140, 156, 168 },
        { { 0.0F, 0.0F, 0.0F }, { -0.2F, 0.0F, 0.1F }, { -0.9F, 0.2F, 0.0F },
            { -0.5F, -0.2F, 0.3F }, { 0.4F, 0.1F, 0.1F }, { 1.1F, 0.3F, -0.2F },
            { 0.8F, -0.3F, 0.2F }, { 0.0F, 0.0F, 0.0F }, { -0.6F, 0.2F, -0.3F },
            { 0.0F, 0.0F, -0.4F }, { 0.3F, 0.0F, 0.2F }, { 0.0F, 0.0F, 0.0F } });
    w.eye_road = road({ 0, 16, 30, 46, 62, 76, 90, 104, 124, 140, 156, 168 },
        { { 0.2F, 0.1F, 2.8F }, { -0.3F, 0.0F, 1.35F }, { 1.5F, 0.5F, 2.2F },
            { 0.2F, -0.4F, 3.1F }, { -2.1F, 0.7F, 2.1F }, { -0.9F, 0.2F, 1.8F },
            { 1.3F, -0.5F, 1.9F }, { 0.4F, 1.3F, 3.6F }, { -1.9F, 0.3F, 3.5F },
            { 0.0F, 0.2F, 5.4F }, { 0.8F, 0.3F, 1.7F }, { 0.2F, 0.1F, 2.8F } });
    w.close_road = road({ 100, 104, 108, 112, 116, 120, 124, 128, 134 },
        { { 0.4F, 0.3F, 3.4F }, { 0.3F, 0.3F, 2.5F }, { -2.0F, 0.9F, 1.4F },
            { -0.8F, -1.0F, 1.7F }, { 1.8F, -0.3F, 1.4F }, { 1.3F, 1.1F, 1.5F },
            { -0.3F, 0.1F, 1.8F }, { -1.9F, -0.5F, 1.6F }, { 0.0F, 0.4F, 3.6F } });
    w.close = closeness();

    auto binding = bind_fly_preset(window, config);
    w.view = binding.first;
    w.hand = binding.second;
    w.composer = w.view->join();
    w.view->hand_to(w.composer);
    on_key_pressed(window, IO::Keys::F,
        [&w]() { w.view->hand_to(w.view->drives(w.composer) ? w.hand : w.composer); });
    return binding.first;
}

void compose()
{
    Core::WindowCreateInfo info { "Company", 960, 540 };
    info.clear_color = { 0.0015F, 0.0018F, 0.0033F, 1.0F };
    auto window = create_window(info);

    auto& w = make_persistent(World {});
    w.relation = vega.RelationNetwork();
    w.relation->set_output_mode(Nodes::Network::OutputMode::GRAPHICS_BIND);
    found(w);
    relate(w);
    dress(w, window);

    const Kinesis::NavigationConfig camera {
        .initial_eye = glm::vec3(0.0F, 0.2F, 3.9F),
        .initial_target = glm::vec3(0.0F),
        .move_speed = 0.8F,
    };
    const auto view = camera_of(w, window, camera);
    for (auto& b : w.bodies) {
        b.mesh->get_render_processor()->set_cull_mode(Portal::Graphics::CullMode::NONE);
    }
    w.membrane->get_render_processor()->set_cull_mode(Portal::Graphics::CullMode::NONE);

    auto fabric = store(create_fabric("company"));
    w.eye = make_persistent_shared<Nexus::Locus>(
        camera, 8.0F, [](const Nexus::PerceptionContext&) { },
        [](const Nexus::InfluenceContext&) { });
    w.eye->follow(view);
    fabric->wire(w.eye).finalise();

    for (uint32_t i = 0; i < troupe.count; ++i) {
        Body& b = w.bodies[i];
        b.agent = make_persistent_shared<Nexus::Presence>(
            8.0F, [&w, i](const Nexus::PerceptionContext& ctx) { forget(w, i, ctx); },
            [](const Nexus::InfluenceContext&) { },
            [&w, i](uint32_t id, float weight) { feel(w, i, id, weight); });
        b.agent->set(Nexus::PresenceControls { .falloff_radius = 2.0F });
        b.agent->set_falloff_curve(Nexus::Presence::FalloffCurve::Cosine);
        b.agent->set(Nexus::PlacementControls { .position = b.at, .orientation = b.facing });
        b.agent->attach(b.mesh, { .on_move = Nexus::AttachConfig::OnMove::Carry });
    }

    /* The stage is a region that travels: arriving in it is an event. */
    const Kinesis::AABB3D room { .min = glm::vec3(-1.0F), .max = glm::vec3(1.0F) };
    w.stage = make_persistent_shared<Nexus::Expanse>(room);
    w.stage->add_entry<uint32_t>([](const Nexus::CrossingContext& ctx) { return ctx.entity; })
        ->add_target([&w](const uint32_t& id) {
            for (auto& b : w.bodies) {
                if (b.agent->id() == id) {
                    b.accent = 1.0;
                    b.spin += 3.0F * somewhere(w);
                    strike(w, b.at, 0.5F);
                }
            }
        });
    fabric->add_expanse(w.stage);

    /* What one is to another: a light from its facing side, as strong as the relation says. */
    for (uint32_t to = 0; to < troupe.count; ++to) {
        for (uint32_t from = 0; from < troupe.count; ++from) {
            if (from == to) {
                continue;
            }
            auto influence = w.bodies[from].agent->add_influence<Nexus::InfluenceBlock>(
                [&w, from, to](const Nexus::InfluenceContext&) {
                    const Body& giver = w.bodies[from];
                    Nexus::InfluenceBlock block;
                    block.position
                        = giver.at + troupe.body_radius * glm::normalize(w.bodies[to].at - giver.at);
                    block.color = giver.colour;
                    block.intensity = 2.6F * level(w, gives_of(to, from));
                    block.radius = 2.4F;
                    return block;
                });
            influence->add_target(w.bodies[to].reached->target());
        }
        auto yours = w.eye->add_influence<Nexus::InfluenceBlock>(
            [&w, to](const Nexus::InfluenceContext& ctx) {
                Nexus::InfluenceBlock block;
                block.position = ctx.position;
                block.color = glm::vec3(0.92F, 0.95F, 1.0F);
                block.intensity = 0.8F * level(w, gives_of(to, troupe.count));
                block.radius = 3.0F;
                return block;
            });
        yours->add_target(w.bodies[to].reached->target());
        auto trace = w.bodies[to].agent->add_influence<Nexus::InfluenceBlock>(
            [&w, to](const Nexus::InfluenceContext&) {
                const Body& b = w.bodies[to];
                Nexus::InfluenceBlock block;
                block.position = b.at + glm::vec3(0.0F, 0.0F, -0.25F);
                block.color = b.colour;
                block.intensity = 0.55F + 0.8F * std::min(glm::length(b.velocity), 1.5F);
                block.radius = 1.7F;
                return block;
            });
        trace->add_target(w.behind->target());
    }
    for (auto& b : w.bodies) {
        fabric->wire(b.agent).finalise();
    }

    perform(w);
    w.relation | Graphics;
    sound(w);
    fabric->commit_every(troupe.step_time, Vruta::ProcessingToken::FRAME_ACCURATE);

    window->show();
}
