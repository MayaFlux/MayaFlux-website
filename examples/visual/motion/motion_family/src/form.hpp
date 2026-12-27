#pragma once

#include "MayaFlux/MayaFlux.hpp"

#include "MayaFlux/Nexus/Expanses/Hull.hpp"

/**
 * @file form.hpp
 * @brief What things are made of: the five armed body the family wears, and the one they gather
 * round, tissue that grows toward whoever sings at it and keeps its past.
 */

namespace {

/** @brief The shape of a body. */
constexpr struct {
    size_t arms = 5;
    size_t segments = 9;
    size_t most = 5;
    size_t joints = 1 + arms * segments;
    size_t longest = arms * segments;
    float segment = 0.13F;
} limb;

constexpr float frame_time = 1.0F / 60.0F;

using Palette = std::vector<glm::mat4>;

size_t joint_of(size_t arm, size_t s) { return 1 + arm * limb.segments + s; }

glm::mat4 turned(float angle, const glm::vec3& about)
{
    return glm::rotate(glm::mat4(1.0F), angle, about);
}

glm::mat4 moved(const glm::vec3& by) { return glm::translate(glm::mat4(1.0F), by); }

glm::mat4 sized(const glm::vec3& by) { return glm::scale(glm::mat4(1.0F), by); }

glm::mat4 heading(size_t arm)
{
    return turned(glm::two_pi<float>() * arm / limb.arms, { 0, 1, 0 });
}

/** The body as bound: its vertices, triangles and skin. */
struct Authored {
    std::vector<Kakshya::MeshVertex> vertices;
    std::vector<uint32_t> indices;
    Kakshya::MeshSkin skin;
};

/** Adds one beaded, flattened arm along its heading, coloured from hub to tip. */
void author_arm(size_t arm, Authored& body)
{
    constexpr size_t rings = limb.segments * 8;
    constexpr uint32_t around = 20;
    constexpr float reach = limb.segment * limb.segments, girth = 0.115F, taper = 0.65F;
    constexpr float bead = 0.22F, flat = 0.72F, lean = 0.12F;
    const glm::vec3 hub(0.10F, 0.05F, 0.09F), bone(0.75F, 0.62F, 0.45F);
    const glm::vec3 tip(0.62F, 0.09F, 0.07F), belly(0.55F, 0.20F, 0.16F);

    std::vector<glm::vec3> path(rings + 1);
    for (size_t r = 0; r <= rings; ++r) {
        path[r] = { reach * r / rings, 0.0F, 0.0F };
    }
    auto tube = vega.MeshWriterNode();
    tube->set_mesh(Kinesis::generate_tube(path, [](float t) {
        const float beads = 1.0F + bead * std::cos(glm::two_pi<float>() * t * limb.segments);
        return girth * std::pow(1.0F - t, taper) * beads + 0.002F;
    }, around));

    const glm::mat4 turn = heading(arm);
    const uint32_t base = body.vertices.size();
    for (const uint32_t index : tube->get_mesh_indices()) {
        body.indices.push_back(base + index);
    }

    for (auto vertex : tube->get_mesh_vertices()) {
        const float t = vertex.uv.y;
        const glm::vec3 out = vertex.normal;
        const glm::vec3 spot(vertex.position.x, vertex.position.y * flat, vertex.position.z);

        glm::vec3 colour = glm::mix(hub, bone, glm::smoothstep(0.02F, 0.55F, t));
        colour = glm::mix(colour, tip, glm::smoothstep(0.62F, 0.95F, t));
        colour = glm::mix(colour, belly, glm::smoothstep(0.2F, -0.6F, out.y));
        vertex.color = glm::vec4(colour, 1.0F);
        vertex.position = turn * glm::vec4(spot, 1.0F);
        vertex.normal = glm::mat3(turn) * glm::normalize(glm::vec3(lean, out.y, out.z));

        const float along = t * reach / limb.segment;
        const size_t lower = std::min<size_t>(along, limb.segments - 1);
        const size_t upper = std::min(lower + 1, limb.segments - 1);
        const float share = std::clamp(along - lower, 0.0F, 1.0F);
        const std::array<std::pair<uint32_t, float>, 2> held { {
            { joint_of(arm, lower), 1.0F - share },
            { joint_of(arm, upper), share },
        } };
        body.skin.add_vertex(held);
        body.vertices.push_back(vertex);
    }
}

/** The whole body: five arms from one hub. */
Authored author_body()
{
    Authored body;
    body.skin.inverse_bind.emplace_back(1.0F);
    for (size_t arm = 0; arm < limb.arms; ++arm) {
        for (size_t s = 0; s < limb.segments; ++s) {
            const glm::mat4 bound = heading(arm) * moved({ limb.segment * s, 0, 0 });
            body.skin.inverse_bind.push_back(glm::inverse(bound));
        }
    }
    for (size_t arm = 0; arm < limb.arms; ++arm) {
        author_arm(arm, body);
    }
    return body;
}

/**
 * @brief A closed sheet of tissue that decides its own fates and grows into them.
 *
 * Every vertex is a patch of cells. It carries a two chemical reaction that runs over the
 * surface itself, a place on the body axis inherited from the cells it split from, and the
 * fate it has committed to: an organiser that pushes out and splits, a stiff rib, or a membrane
 * with more surface than room. Which one is drawn from a table of what may follow what, read
 * from a committed neighbour where there is one and from the place on the axis where there is
 * none. The table is the body's heredity, and turning back in time rewrites a few of its cells.
 *
 * A Tissue is copied to keep it as it was. Vertices are only ever appended, so vertex i of an
 * earlier copy is vertex i of every later one, which is what lets a past body be scarred by a
 * future it gave up.
 */
class Tissue {
public:
    static constexpr float spacing = 0.06F;
    static constexpr size_t first_budget = 7000;
    static constexpr size_t last_budget = 14000;

    enum Fate : uint8_t {
        Naive,
        Organiser,
        Rib,
        Membrane
    };

    explicit Tissue(uint32_t seed)
        : m_random(Kinesis::Stochastic::Algorithm::UNIFORM, seed)
        , m_line(seed)
    {
        m_heredity = {
            { 0.82, 0.13, 0.05 },
            { 0.06, 0.84, 0.10 },
            { 0.04, 0.12, 0.84 },
            { 0.975, 0.02, 0.005 },
            { 0.015, 0.97, 0.015 },
            { 0.005, 0.02, 0.975 },
            { 0.0, 0.7, 0.3 }
        };
        make_bud(4, 0.62F);
        found_clones(36);
        connect();
        sow(14);
    }

    /** @brief Someone singing at the body: from which side and how loudly. */
    struct Song {
        glm::vec3 from { 0.0F };
        float loud {};
    };

    /**
     * @brief Tissue facing a song is pushed toward it, and the body
     * may spend more while sung to.
     */
    void hear(std::vector<Song> songs) { m_songs = std::move(songs); }

    /** @brief The fate of the tissue that stands furthest out on a side. */
    [[nodiscard]] Fate fate_toward(const glm::vec3& side) const
    {
        size_t furthest = 0;
        for (size_t i = 1; i < m_at.size(); ++i) {
            if (glm::dot(m_at[i], side) > glm::dot(m_at[furthest], side)) {
                furthest = i;
            }
        }
        return static_cast<Fate>(m_fate[furthest]);
    }

    void step()
    {
        for (int i = 0; i < 14; ++i) {
            react();
        }
        differentiate();
        move();
        if (!m_songs.empty()) {
            m_budget = std::min(last_budget, m_budget + 2 * m_songs.size());
        }
        if (++m_steps % 2 == 0 && m_at.size() < m_budget) {
            split();
            connect();
            flip();
            connect();
        }
    }

    [[nodiscard]] size_t size() const { return m_at.size(); }

    [[nodiscard]] uint64_t steps() const { return m_steps; }

    /** @brief A copy to return to later, without the working memory of a step. */
    [[nodiscard]] std::shared_ptr<const Tissue> snapshot() const
    {
        auto held = std::make_shared<Tissue>(*this);
        held->m_cells = {};
        held->m_lap = {};
        held->m_wide = {};
        held->m_force = {};
        held->m_u_next = {};
        held->m_v_next = {};
        return held;
    }

    /**
     * @brief How much of an abandoned future stays in vertex i, from what it was there.
     * @param depth 0 for no time given up to 1 for a great deal.
     */
    [[nodiscard]] static float residue(const Kakshya::MeshVertex& was, float depth)
    {
        return depth * std::clamp(0.06F + 0.55F * was.uv.y + 0.2F * was.weight, 0.0F, 0.7F);
    }

    /** @brief Keep the stumps and ash of a future this body is turning back from. */
    void scar(std::span<const Kakshya::MeshVertex> departed, const Tissue& abandoned,
        float depth, uint32_t seed)
    {
        std::array<size_t, 3> given {};
        for (size_t i = m_fate.size(); i < abandoned.m_fate.size(); ++i) {
            if (abandoned.m_fate[i] != Naive) {
                ++given[abandoned.m_fate[i] - 1];
            }
        }
        const auto most = std::ranges::max_element(given);
        if (*most > 0) {
            const size_t column = most - given.begin();
            for (size_t r = 0; r < rows; ++r) {
                m_heredity(r, column) = m_heredity.get(r, column) * (1.0 - 0.75 * depth);
                m_heredity.normalize_row(r);
            }
        }

        const size_t shared = std::min(departed.size(), m_at.size());
        glm::vec3 drift(0.0F);
        for (size_t i = 0; i < shared; ++i) {
            drift += departed[i].position - m_at[i];
        }
        drift /= std::max<size_t>(shared, 1);
        for (size_t i = 0; i < shared; ++i) {
            const float held = residue(departed[i], depth);
            m_at[i] += (departed[i].position - drift - m_at[i]) * held;
            m_scar[i] = std::min(1.0F, m_scar[i] + held * 1.8F);
        }
        m_random.seed(seed);
        rewrite(1);
        sow(6);
        m_budget = std::min(last_budget, std::max(m_budget, m_at.size() + 2000));
    }

    [[nodiscard]] float radius() const
    {
        float furthest = 0.0F;
        for (const auto& p : m_at) {
            furthest = std::max(furthest, glm::dot(p, p));
        }
        return std::sqrt(furthest);
    }

    [[nodiscard]] std::shared_ptr<const Kakshya::MeshData> surface()
    {
        normals();
        std::vector<Kakshya::MeshVertex> vertices(m_at.size());
        for (size_t i = 0; i < m_at.size(); ++i) {
            const glm::vec3 lap = mean_of(m_at, i) - m_at[i];
            const float hollow = std::clamp(glm::dot(lap, m_normal[i]) / spacing * 2.2F,
                -1.0F, 1.0F);
            vertices[i].position = m_at[i];
            vertices[i].normal = m_normal[i];
            vertices[i].color = glm::vec4(pigment(i), 1.0F);
            vertices[i].weight = m_membrane[i];
            vertices[i].uv = { hollow, m_organiser[i] };
        }
        const auto indices = corners();
        auto mesh = Kakshya::MeshData::from_vertices(vertices, std::span<const uint32_t>(indices));
        return mesh ? std::make_shared<const Kakshya::MeshData>(std::move(*mesh)) : nullptr;
    }

private:
    static constexpr size_t rows = 7;

    Kinesis::Stochastic::Stochastic m_random;
    Kinesis::Stochastic::Weights m_heredity { rows, 3 };
    std::vector<uint8_t> m_fate;
    std::vector<Song> m_songs;
    std::vector<uint16_t> m_clone;
    uint32_t m_line;
    uint64_t m_steps {};
    size_t m_budget { first_budget };
    float m_head_edge { 0.63F };
    float m_tail_edge { 0.35F };
    float m_feed_shift {};

    std::vector<glm::vec3> m_at;
    std::vector<glm::vec3> m_normal;
    std::vector<glm::uvec3> m_triangles;

    std::vector<float> m_u, m_v;
    std::vector<float> m_axis;
    std::vector<float> m_commit;
    std::vector<float> m_age;
    std::vector<float> m_rest;
    std::vector<float> m_stiff;
    std::vector<float> m_push;
    std::vector<float> m_organiser, m_rib, m_membrane;
    std::vector<float> m_spent;
    std::vector<float> m_scar;

    std::vector<uint32_t> m_first;
    std::vector<uint32_t> m_near;

    std::vector<float> m_u_next, m_v_next;
    std::vector<glm::vec3> m_lap, m_wide, m_force;
    std::unordered_map<uint64_t, std::vector<uint32_t>> m_cells;

    float chance() { return m_random.unit(); }

    /** Changes a few cells of the table, each by up to a few times either way. */
    void rewrite(int cells)
    {
        for (int k = 0; k < cells; ++k) {
            const size_t r = m_random.index(rows);
            const size_t c = m_random.index(3);
            const double scaled = std::exp(m_random(-1.8, 1.8));
            const double added = m_random(0.0, 0.08);
            m_heredity(r, c) = m_heredity.get(r, c) * scaled + added;
            m_heredity.normalize_row(r);
        }
    }

    /**
     * The fate the table gives a patch: read from the row of what most of its committed
     * neighbours are, or of its place where none is. The draw is its clone's, not its own, so
     * a whole clone answers alike and a rewritten cell turns a whole domain.
     */
    [[nodiscard]] uint8_t fate_of(size_t i) const
    {
        std::array<int, 4> around {};
        for (const uint32_t j : near(i)) {
            ++around[m_fate[j]];
        }
        size_t row = m_axis[i] > m_head_edge ? 0 : (m_axis[i] < m_tail_edge ? 2 : 1);
        const auto most = std::max_element(around.begin() + 1, around.end());
        if (*most > 0) {
            row = 2 + (most - around.begin());
        }
        return read_row(row, m_clone[i], Rib);
    }

    [[nodiscard]] uint8_t read_row(size_t row, uint16_t clone, uint8_t otherwise) const
    {
        const auto weights = m_heredity.row(row);
        double left = Kinesis::Stochastic::hashed_unit(clone, m_line)
            * (weights[0] + weights[1] + weights[2]);
        for (size_t c = 0; c < 3; ++c) {
            left -= weights[c];
            if (left < 0.0) {
                return c + 1;
            }
        }
        return otherwise;
    }

    void grow_attributes(uint32_t a, uint32_t b)
    {
        const auto mid = [a, b](auto& values) { values.push_back((values[a] + values[b]) * 0.5F); };
        mid(m_at);
        mid(m_u);
        mid(m_v);
        mid(m_axis);
        mid(m_commit);
        mid(m_rest);
        mid(m_stiff);
        mid(m_push);
        mid(m_organiser);
        mid(m_rib);
        mid(m_membrane);
        mid(m_spent);
        mid(m_scar);
        m_fate.push_back(m_commit[a] >= m_commit[b] ? m_fate[a] : m_fate[b]);
        m_clone.push_back(m_clone[a]);
        m_age.push_back(0.0F);
    }

    void make_bud(int levels, float size)
    {
        const float g = (1.0F + std::sqrt(5.0F)) * 0.5F;
        const std::vector<glm::vec3> seed { { -1, g, 0 }, { 1, g, 0 }, { -1, -g, 0 }, { 1, -g, 0 },
            { 0, -1, g }, { 0, 1, g }, { 0, -1, -g }, { 0, 1, -g },
            { g, 0, -1 }, { g, 0, 1 }, { -g, 0, -1 }, { -g, 0, 1 } };
        const Kakshya::FaceList faces {
            .sizes = std::vector<uint32_t>(20, 3),
            .corners = { 0, 11, 5, 0, 5, 1, 0, 1, 7, 0, 7, 10, 0, 10, 11,
                1, 5, 9, 5, 11, 4, 11, 10, 2, 10, 7, 6, 7, 1, 8,
                3, 9, 4, 3, 4, 2, 3, 2, 6, 3, 6, 8, 3, 8, 9,
                4, 9, 5, 2, 4, 11, 6, 2, 10, 8, 6, 7, 9, 8, 1 }
        };
        const auto fine = Kinesis::subdivide_faces(
            faces, seed.size(), { .scheme = Kinesis::SubdivisionScheme::Loop }, levels);

        m_at.resize(fine->vertices.size());
        for (size_t i = 0; i < m_at.size(); ++i) {
            m_at[i] = glm::normalize(fine->vertices.blend(std::span<const glm::vec3>(seed), i));
        }
        const auto& made = fine->faces.corners;
        for (size_t c = 0; c < made.size(); c += 3) {
            m_triangles.emplace_back(made[c], made[c + 1], made[c + 2]);
        }

        for (auto& p : m_at) {
            m_axis.push_back(p.y * 0.5F + 0.5F);
            p *= size * glm::vec3(0.8F, 1.25F, 0.8F);
        }
        const size_t n = m_at.size();
        m_u.assign(n, 1.0F);
        m_v.assign(n, 0.0F);
        m_commit.assign(n, 0.0F);
        m_age.assign(n, 0.0F);
        m_rest.assign(n, 1.0F);
        m_stiff.assign(n, 0.5F);
        m_push.assign(n, 0.0F);
        m_organiser.assign(n, 0.0F);
        m_rib.assign(n, 0.0F);
        m_membrane.assign(n, 0.0F);
        m_spent.assign(n, 0.0F);
        m_scar.assign(n, 0.0F);
        m_fate.assign(n, Naive);
    }

    /** Every cell belongs to the founder nearest it, and so do all its daughters. */
    void found_clones(int count)
    {
        std::vector<glm::vec3> founders(count);
        for (auto& founder : founders) {
            founder = m_at[m_random.index(m_at.size())];
        }
        m_clone.resize(m_at.size());
        for (size_t i = 0; i < m_at.size(); ++i) {
            const auto nearest = std::ranges::min_element(
                founders, {}, [this, i](const glm::vec3& founder) {
                    return glm::distance(m_at[i], founder); });
            m_clone[i] = nearest - founders.begin();
        }
    }

    void sow(int patches)
    {
        for (int k = 0; k < patches; ++k) {
            const float last = m_at.size() - 1;
            const size_t picked = chance() * last;
            const glm::vec3 centre = m_at[picked];
            for (size_t i = 0; i < m_at.size(); ++i) {
                if (glm::distance(m_at[i], centre) < spacing * 2.2F) {
                    m_u[i] = 0.5F;
                    m_v[i] = 0.25F + 0.1F * chance();
                }
            }
        }
    }

    static uint64_t key(uint32_t a, uint32_t b)
    {
        return (static_cast<uint64_t>(std::min(a, b)) << 32U) | std::max(a, b);
    }

    [[nodiscard]] std::span<const uint32_t> near(size_t i) const
    {
        return std::span(m_near).subspan(m_first[i], m_first[i + 1] - m_first[i]);
    }

    template <typename T>
    [[nodiscard]] T mean_of(const std::vector<T>& values, size_t i) const
    {
        T sum {};
        const auto around = near(i);
        for (const uint32_t j : around) {
            sum += values[j];
        }
        const float count = around.size();
        return around.empty() ? values[i] : sum / count;
    }

    /** The corners of every triangle, one after another. */
    [[nodiscard]] std::vector<uint32_t> corners() const
    {
        std::vector<uint32_t> all;
        all.reserve(m_triangles.size() * 3);
        for (const auto& t : m_triangles) {
            all.insert(all.end(), { t.x, t.y, t.z });
        }
        return all;
    }

    void connect()
    {
        const auto all = corners();
        const std::vector<uint32_t> sizes(m_triangles.size(), 3);
        const auto around = Kinesis::Incidence::create(sizes, all, m_at.size())->vertex_corners();
        m_first = around.offsets;
        m_near.resize(around.corners.size());
        std::ranges::transform(around.corners, m_near.begin(),
            [&all](uint32_t c) { return all[c - c % 3 + (c + 1) % 3]; });
    }

    void normals()
    {
        const auto all = corners();
        const std::vector<uint32_t> sizes(m_triangles.size(), 3);
        const auto incidence = Kinesis::Incidence::create(sizes, all, m_at.size());
        m_normal = *Kinesis::weighted_vertex_normals(
            m_at, *incidence, Kinesis::NormalWeighting::Area);
    }

    void react()
    {
        const size_t n = m_at.size();
        m_u_next.resize(n);
        m_v_next.resize(n);
        for (size_t i = 0; i < n; ++i) {
            const float head = glm::smoothstep(m_head_edge - 0.07F, m_head_edge + 0.07F, m_axis[i]);
            const float tail = 1.0F - glm::smoothstep(m_tail_edge - 0.07F,
                m_tail_edge + 0.07F, m_axis[i]);
            const float middle = std::max(0.0F, 1.0F - head - tail);
            const float feed = head * 0.0367F + middle * 0.042F + tail * 0.0545F + m_feed_shift;
            const float kill = head * 0.0649F + middle * 0.0610F + tail * 0.0620F;
            const float u = m_u[i];
            const float v = m_v[i];
            const float eaten = u * v * v;
            m_u_next[i] = std::clamp(u + (mean_of(m_u, i) - u) - eaten + feed * (1.0F - u),
                0.0F, 1.0F);
            m_v_next[i] = std::clamp(v + 0.5F * (mean_of(m_v, i) - v) + eaten - (feed + kill) * v,
                0.0F, 1.0F);
        }
        m_u.swap(m_u_next);
        m_v.swap(m_v_next);
    }

    void differentiate()
    {
        for (size_t i = 0; i < m_at.size(); ++i) {
            m_age[i] += 1.0F;
            const float signal = glm::smoothstep(0.12F, 0.26F, m_v[i]);
            m_commit[i] = std::clamp(m_commit[i] + 0.02F * (signal - 0.3F), 0.0F, 1.0F);

            const float head = glm::smoothstep(m_head_edge - 0.07F, m_head_edge + 0.07F, m_axis[i]);
            const float tail = 1.0F - glm::smoothstep(m_tail_edge - 0.07F,
                m_tail_edge + 0.07F, m_axis[i]);
            const float middle = std::max(0.0F, 1.0F - head - tail);
            const float committed = m_commit[i];
            if (committed <= 0.0F) {
                m_fate[i] = Naive;
            } else if (committed > 0.3F && m_fate[i] == Naive) {
                m_fate[i] = fate_of(i);
            } else if (m_fate[i] == Organiser && m_spent[i] > 0.85F) {
                m_fate[i] = read_row(6, m_clone[i], Organiser);
            }
            const float young = 1.0F - glm::smoothstep(250.0F, 900.0F, m_age[i]);

            m_organiser[i] = (m_fate[i] == Organiser ? signal * committed : 0.0F)
                * (1.0F - glm::smoothstep(0.55F, 1.0F, m_spent[i]));
            m_spent[i] = std::min(1.0F, m_spent[i] + 0.0016F * m_organiser[i]);
            m_rib[i] = m_fate[i] == Rib ? committed : 0.0F;
            m_membrane[i] = m_fate[i] == Membrane ? committed : 0.0F;

            const float flank = head * (1.0F - signal);
            const float taken = m_steps;
            const float onset = glm::smoothstep(30.0F, 500.0F, taken);
            const float rest = 1.0F + onset
                    * (m_organiser[i] * 0.45F
                        - m_rib[i] * 0.2F
                        + middle * (1.0F - committed) * 0.3F * (0.3F + 0.7F * young)
                        + m_membrane[i] * 0.42F * (0.3F + 0.7F * young));
            m_rest[i] += (rest - m_rest[i]) * 0.03F;
            m_rest[i] -= m_scar[i] * 0.004F;
            m_stiff[i] = m_scar[i] * 0.25F + 0.8F + m_rib[i] * 0.2F + flank * 0.15F
                - m_organiser[i] * 0.45F - m_membrane[i] * 0.3F;
            m_push[i] = onset
                * (m_organiser[i] * 0.24F + middle * (1.0F - committed) * 0.018F * young
                    - m_rib[i] * 0.02F);
            const glm::vec3 side = glm::normalize(m_at[i] + glm::vec3(1e-5F));
            for (const auto& song : m_songs) {
                const float facing = std::pow(std::max(glm::dot(side, song.from), 0.0F), 8.0F);
                m_push[i] += facing * song.loud * 0.07F;
                m_rest[i] += facing * song.loud * 0.012F;
            }
        }
    }

    [[nodiscard]] static uint64_t cell(const glm::ivec3& c)
    {
        constexpr uint64_t mask = (1U << 21U) - 1U;
        return ((static_cast<uint64_t>(c.x) & mask) << 42U)
            | ((static_cast<uint64_t>(c.y) & mask) << 21U)
            | (static_cast<uint64_t>(c.z) & mask);
    }

    void move()
    {
        normals();
        const size_t n = m_at.size();
        constexpr float reach = spacing * 1.35F;

        m_lap.resize(n);
        for (size_t i = 0; i < n; ++i) {
            m_lap[i] = mean_of(m_at, i) - m_at[i];
        }

        m_wide.resize(n);
        for (size_t i = 0; i < n; ++i) {
            m_wide[i] = mean_of(m_lap, i) - m_lap[i];
        }

        for (auto& [_, held] : m_cells) {
            held.clear();
        }
        for (size_t i = 0; i < n; ++i) {
            m_cells[cell(glm::ivec3(glm::floor(m_at[i] / reach)))].push_back(i);
        }

        m_force.assign(n, glm::vec3(0.0F));
        for (size_t i = 0; i < n; ++i) {
            const glm::vec3 p = m_at[i];
            const auto around = near(i);
            glm::vec3 force(0.0F);

            for (const uint32_t j : around) {
                const glm::vec3 d = m_at[j] - p;
                const float length = glm::length(d);
                if (length > 1e-6F) {
                    const float rest = spacing * 0.5F * (m_rest[i] + m_rest[j]);
                    const float shared = around.size();
                    force += d * (0.55F * (length - rest) / (length * shared));
                }
            }

            const glm::vec3 lap = m_lap[i];
            const glm::vec3 tangent = lap - m_normal[i] * glm::dot(lap, m_normal[i]);
            force += tangent * 0.12F;
            force -= (mean_of(m_wide, i) - m_wide[i]) * (-0.22F * m_stiff[i]);
            force -= (mean_of(m_lap, i) - lap) * (0.2F * m_stiff[i]);
            force += m_normal[i] * (spacing * m_push[i]);

            const glm::ivec3 home(glm::floor(p / reach));
            for (int x = -1; x <= 1; ++x) {
                for (int y = -1; y <= 1; ++y) {
                    for (int z = -1; z <= 1; ++z) {
                        const auto found = m_cells.find(cell(home + glm::ivec3(x, y, z)));
                        if (found == m_cells.end()) {
                            continue;
                        }
                        for (const uint32_t j : found->second) {
                            const glm::vec3 d = p - m_at[j];
                            const float squared = glm::dot(d, d);
                            if (j == i || squared >= reach * reach || squared < 1e-12F
                                || std::ranges::find(around, j) != around.end()) {
                                continue;
                            }
                            const float length = std::sqrt(squared);
                            force += d * (0.22F * (reach - length) / length);
                        }
                    }
                }
            }
            m_force[i] = force;
        }

        for (size_t i = 0; i < n; ++i) {
            const float length = glm::length(m_force[i]);
            const float limit = spacing * 0.18F;
            m_at[i] += length > limit ? m_force[i] * (limit / length) : m_force[i];
        }

        glm::vec3 low = m_at.front();
        glm::vec3 high = low;
        for (const auto& p : m_at) {
            low = glm::min(low, p);
            high = glm::max(high, p);
        }
        const glm::vec3 centre = (low + high) * 0.5F;
        for (auto& p : m_at) {
            p -= centre;
        }
    }

    void split()
    {
        struct Edge {
            float length;
            uint64_t key;
        };
        std::unordered_map<uint64_t, std::array<int, 2>> faces;
        faces.reserve(m_triangles.size() * 2);
        std::vector<Edge> long_edges;
        for (int f = 0; f < std::ssize(m_triangles); ++f) {
            const auto& t = m_triangles[f];
            for (int k = 0; k < 3; ++k) {
                const uint32_t a = t[k];
                const uint32_t b = t[(k + 1) % 3];
                const auto [it, fresh] = faces.try_emplace(key(a, b), std::array<int, 2> { f, -1 });
                if (!fresh) {
                    it->second[1] = f;
                } else if (const float length = glm::distance(m_at[a], m_at[b]);
                    length > spacing * 1.38F) {
                    long_edges.push_back({ .length = length, .key = key(a, b) });
                }
            }
        }
        m_random.shuffle(std::span(long_edges));

        std::vector<bool> used(m_triangles.size(), false);
        size_t room = std::max<size_t>(8, m_at.size() / 320);
        for (const auto& edge : long_edges) {
            if (room == 0 || m_at.size() >= m_budget) {
                return;
            }
            const auto [f, g] = faces[edge.key];
            if (g < 0 || used[f] || used[g]) {
                continue;
            }
            used[f] = used[g] = true;
            --room;
            const uint32_t a = edge.key >> 32U;
            const uint32_t b = edge.key;
            const uint32_t middle = m_at.size();
            grow_attributes(a, b);
            for (const int face : { f, g }) {
                const glm::uvec3 t = m_triangles[face];
                for (int k = 0; k < 3; ++k) {
                    if (key(t[k], t[(k + 1) % 3]) == edge.key) {
                        const uint32_t x = t[k];
                        const uint32_t y = t[(k + 1) % 3];
                        const uint32_t z = t[(k + 2) % 3];
                        m_triangles[face] = { x, middle, z };
                        m_triangles.emplace_back(middle, y, z);
                        break;
                    }
                }
            }
        }
    }

    /** Turns an edge where that leaves its four corners nearer six neighbours each. */
    void flip()
    {
        std::unordered_map<uint64_t, std::array<int, 2>> faces;
        faces.reserve(m_triangles.size() * 2);
        for (int f = 0; f < std::ssize(m_triangles); ++f) {
            const auto& t = m_triangles[f];
            for (int k = 0; k < 3; ++k) {
                const auto [it, fresh] = faces.try_emplace(key(t[k], t[(k + 1) % 3]),
                    std::array<int, 2> { f, -1 });
                if (!fresh) {
                    it->second[1] = f;
                }
            }
        }
        std::vector<int> valence(m_at.size());
        for (size_t i = 0; i < m_at.size(); ++i) {
            valence[i] = m_first[i + 1] - m_first[i];
        }

        std::vector<bool> used(m_triangles.size(), false);
        for (const auto& [edge, pair] : faces) {
            const auto [f, g] = pair;
            if (g < 0 || used[f] || used[g]) {
                continue;
            }
            const glm::uvec3 t = m_triangles[f];
            int k = 0;
            while (k < 3 && key(t[k], t[(k + 1) % 3]) != edge) {
                ++k;
            }
            if (k == 3) {
                continue;
            }
            const uint32_t a = t[k];
            const uint32_t b = t[(k + 1) % 3];
            const uint32_t c = t[(k + 2) % 3];
            const glm::uvec3 s = m_triangles[g];
            const uint32_t d = s.x + s.y + s.z - a - b;
            if (c == d || faces.contains(key(c, d))) {
                continue;
            }
            const auto off = [](int v) { return std::abs(v - 6); };
            const int before = off(valence[a]) + off(valence[b])
                + off(valence[c]) + off(valence[d]);
            const int after = off(valence[a] - 1) + off(valence[b] - 1)
                + off(valence[c] + 1) + off(valence[d] + 1);
            const glm::vec3 old = glm::cross(m_at[b] - m_at[a], m_at[c] - m_at[a]);
            const glm::vec3 one = glm::cross(m_at[d] - m_at[a], m_at[c] - m_at[a]);
            const glm::vec3 two = glm::cross(m_at[b] - m_at[d], m_at[c] - m_at[d]);
            if (after >= before || glm::dot(one, old) <= 0.0F || glm::dot(two, old) <= 0.0F) {
                continue;
            }
            m_triangles[f] = { a, d, c };
            m_triangles[g] = { d, b, c };
            --valence[a];
            --valence[b];
            ++valence[c];
            ++valence[d];
            used[f] = used[g] = true;
        }
    }

    [[nodiscard]] glm::vec3 pigment(size_t i) const
    {
        const glm::vec3 young(0.20F, 0.10F, 0.11F);
        const glm::vec3 old(0.035F, 0.045F, 0.075F);
        const glm::vec3 bone(0.66F, 0.55F, 0.39F);
        const glm::vec3 blood(0.34F, 0.018F, 0.035F);
        const glm::vec3 pale(0.72F, 0.30F, 0.22F);
        const glm::vec3 ember(0.95F, 0.36F, 0.045F);

        glm::vec3 colour = glm::mix(young, old, glm::smoothstep(40.0F, 700.0F, m_age[i]));
        colour = glm::mix(colour, bone, glm::smoothstep(0.2F, 0.9F, m_rib[i]));
        colour = glm::mix(colour, glm::mix(blood, pale, glm::smoothstep(0.18F, 0.36F, m_v[i])),
            m_membrane[i]);
        colour = glm::mix(colour, ember, glm::smoothstep(0.15F, 0.8F, m_organiser[i]));
        return glm::mix(colour, glm::vec3(0.36F, 0.37F, 0.35F), m_scar[i] * 0.85F);
    }
};

/**
 * @brief One moment a body passed through: what it looked like and all it was.
 */
struct Moment {
    double time {};
    std::shared_ptr<const Kakshya::MeshData> shown;
    std::shared_ptr<const Tissue> state;
};

std::span<const Kakshya::MeshVertex> vertices_of(const Kakshya::MeshData& mesh)
{
    const auto& bytes = std::get<std::vector<uint8_t>>(mesh.vertex_variant);
    return { reinterpret_cast<const Kakshya::MeshVertex*>(bytes.data()),
        bytes.size() / sizeof(Kakshya::MeshVertex) };
}

/**
 * @brief The life of the tissue as frames for any time, which a Course reads in either direction.
 *
 * Between two moments the vertices they have in common are carried from one place to the
 * other, so time runs smoothly both ways.
 */
class Life final : public Kakshya::SampledFrames<Kakshya::MeshData> {
public:
    std::vector<Moment> moments;

    /** @brief Add a moment, in place of the newest where it is of the same time. */
    void record(Moment moment)
    {
        if (!moments.empty() && moments.back().time == moment.time) {
            moments.back() = std::move(moment);
        } else {
            moments.push_back(std::move(moment));
        }
        m_frame.reset();
    }

    [[nodiscard]] std::pair<double, double> extent() const override
    {
        return moments.empty() ? std::pair { 0.0, 0.0 }
            : std::pair { moments.front().time, moments.back().time };
    }

    [[nodiscard]] std::shared_ptr<const Kakshya::MeshData> sample(double time) const override
    {
        if (moments.empty()) {
            return nullptr;
        }
        if (time == m_time && moments.size() == m_count && m_frame) {
            return m_frame;
        }
        const auto after = std::ranges::upper_bound(moments, time, {}, &Moment::time);
        const auto& from = after == moments.begin() ? moments.front() : *std::prev(after);
        m_time = time;
        m_count = moments.size();
        if (after == moments.begin() || after == moments.end() || time <= from.time) {
            m_frame = from.shown;
            return m_frame;
        }

        const float along = (time - from.time) / (after->time - from.time);
        auto between = std::make_shared<Kakshya::MeshData>(*from.shown);
        auto& bytes = std::get<std::vector<uint8_t>>(between->vertex_variant);
        auto* vertex = reinterpret_cast<Kakshya::MeshVertex*>(bytes.data());
        const auto next = vertices_of(*after->shown);
        for (size_t i = 0; i < std::min(next.size(), bytes.size() / sizeof(Kakshya::MeshVertex));
            ++i) {
            vertex[i].position = glm::mix(vertex[i].position, next[i].position, along);
            vertex[i].color = glm::mix(vertex[i].color, next[i].color, along);
            vertex[i].normal = glm::mix(vertex[i].normal, next[i].normal, along);
            vertex[i].uv = glm::mix(vertex[i].uv, next[i].uv, along);
            vertex[i].weight = glm::mix(vertex[i].weight, next[i].weight, along);
        }
        m_frame = std::move(between);
        return m_frame;
    }

    /** @brief The state to grow again from: the last one kept at or before a time. */
    [[nodiscard]] const Tissue& state_before(double time) const
    {
        auto at = std::ranges::upper_bound(moments, time, {}, &Moment::time);
        while (at != moments.begin()) {
            if ((--at)->state) {
                return *at->state;
            }
        }
        return *moments.front().state;
    }

private:
    mutable double m_time { -1.0 };
    mutable size_t m_count {};
    mutable std::shared_ptr<const Kakshya::MeshData> m_frame;
};

constexpr uint64_t moment_every = 20, state_every = 100;

/** What a past frame shows of the future that was given up for it. */
std::shared_ptr<const Kakshya::MeshData> haunted(
    const Kakshya::MeshData& past, const Kakshya::MeshData& departed, float depth)
{
    auto frame = std::make_shared<Kakshya::MeshData>(past);
    auto& bytes = std::get<std::vector<uint8_t>>(frame->vertex_variant);
    auto* vertex = reinterpret_cast<Kakshya::MeshVertex*>(bytes.data());
    const auto gone = vertices_of(departed);
    const size_t shared = std::min(gone.size(), bytes.size() / sizeof(Kakshya::MeshVertex));

    glm::vec3 drift(0.0F);
    for (size_t i = 0; i < shared; ++i) {
        drift += gone[i].position - vertex[i].position;
    }
    drift /= std::max<size_t>(shared, 1);
    const glm::vec4 ash(0.36F, 0.37F, 0.35F, 1.0F);
    for (size_t i = 0; i < shared; ++i) {
        const float held = Tissue::residue(gone[i], depth);
        vertex[i].position += (gone[i].position - drift - vertex[i].position) * held;
        vertex[i].color = glm::mix(vertex[i].color, ash, std::min(1.0F, held * 1.5F));
    }
    return frame;
}

float depth_of(double given_up) { return glm::smoothstep(0.0, 14.0, given_up); }

/**
 * The one the family gathers round: tissue that grows toward whoever sings at it
 * and keeps its past.
 */
struct Centre {
    std::shared_ptr<Life> life;
    std::unique_ptr<Tissue> tissue;
    std::shared_ptr<Kriya::Course> course;
    std::shared_ptr<const Kakshya::MeshData> departed;
    std::shared_ptr<Nexus::Hull> hull;
    double left_from {};
    double shown {};
    float fit { 0.02F };
    uint32_t seed { 7 };
    bool was_back {};

    bool here() const { return tissue != nullptr; }

    double seconds() const { return tissue->steps() / 60.0; }

    void remember(bool keep_state)
    {
        auto shown = tissue->surface();
        life->record({ .time = seconds(), .shown = std::move(shown),
            .state = keep_state ? tissue->snapshot() : nullptr });
    }

    void show(double time)
    {
        const auto [from, to] = life->extent();
        shown = std::clamp(time, from, to);
        course->range(from, std::max(to, from + 0.001));
        course->seek(shown);
    }

    /** Trails the newest moment by one, so there is always a later one to move toward. */
    void follow()
    {
        constexpr double behind = moment_every / 60.0;
        show(std::max(shown + 1.0 / 120.0, life->extent().second - behind));
    }

    void arrive()
    {
        tissue = std::make_unique<Tissue>(seed);
        remember(true);
        follow();
    }

    /**
     * Back in time it regresses; let go and it grows again from there,
     * scarred by what it gave up.
     */
    void run(bool back, bool growing, bool stepping)
    {
        if (back) {
            if (!was_back) {
                if (life->moments.back().time < seconds()) {
                    remember(false);
                }
                show(shown);
                departed = life->moments.back().shown;
                left_from = seconds();
                course->speed(-2.5);
            }
        } else if (was_back) {
            const double reached = course->time();
            const double given_up = left_from - reached;
            course->speed(0.0);
            if (given_up > 1.0) {
                auto again = std::make_unique<Tissue>(life->state_before(reached));
                again->scar(vertices_of(*departed), *tissue, depth_of(given_up), ++seed);
                std::erase_if(life->moments, [&again](const Moment& moment) {
                    return moment.time > again->steps() / 60.0;
                });
                tissue = std::move(again);
                remember(true);
            }
            departed.reset();
            show(reached);
        } else if (growing) {
            if (stepping) {
                tissue->step();
                if (tissue->steps() % moment_every == 0) {
                    remember(tissue->steps() % state_every == 0);
                }
            }
            follow();
        }
        was_back = back;
    }
};

/** The note each kind of tissue answers with: ribs low, membrane between, limbs high. */
double note_of(Tissue::Fate fate)
{
    switch (fate) {
    case Tissue::Organiser:
        return 7.0;
    case Tissue::Membrane:
        return 4.0;
    case Tissue::Rib:
        return 1.0;
    default:
        return 0.0;
    }
}

}
