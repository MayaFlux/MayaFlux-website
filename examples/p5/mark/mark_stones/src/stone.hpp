#pragma once

/** One crystal, and the pieces it will break into. A solid is what the cuts have left of it. */

/** @brief A flat cut: what lies further along normal than far is gone. */
struct Cut {
    glm::vec3 normal;
    float far;
};

struct Solid {
    std::vector<Cut> cuts;
    std::vector<std::vector<glm::vec3>> faces; ///< the corners of each, in order, one face for every cut

    /** @brief Cuts a piece off, and closes the solid where it was. */
    void cut(const Cut& by)
    {
        std::vector<glm::vec3> rim;
        for (auto& face : faces) {
            std::vector<glm::vec3> left;
            for (size_t n = 0; n < face.size(); ++n) {
                const auto a = face[n];
                const auto b = face[(n + 1) % face.size()];
                const float from = glm::dot(a, by.normal) - by.far;
                const float to = glm::dot(b, by.normal) - by.far;
                if (from <= 0.0F)
                    left.push_back(a);
                if (from * to < 0.0F) {
                    left.push_back(glm::mix(a, b, from / (from - to)));
                    rim.push_back(left.back());
                }
            }
            face = std::move(left);
        }
        if (rim.size() < 3)
            return;
        glm::vec3 middle(0.0F);
        for (const auto& p : rim)
            middle += p / float(rim.size());
        const auto side = glm::normalize(rim.front() - middle);
        const auto other = glm::cross(by.normal, side);
        std::ranges::sort(rim, {}, [&](const glm::vec3& p) {
            return std::atan2(glm::dot(p - middle, other), glm::dot(p - middle, side)); });
        cuts.push_back(by);
        faces.push_back(std::move(rim));
    }

    /** @brief Forgets the faces that nothing is left of. */
    void tidy()
    {
        for (size_t n = faces.size(); n-- > 0;)
            if (faces[n].size() < 3) {
                faces.erase(faces.begin() + n);
                cuts.erase(cuts.begin() + n);
            }
    }

    /** @brief Puts its middle at the origin, and says where that was. */
    glm::vec3 centre()
    {
        glm::vec3 middle(0.0F);
        float corners = 0.0F;
        for (const auto& face : faces)
            for (const auto& p : face) {
                middle += p;
                corners += 1.0F;
            }
        middle /= corners;
        for (auto& c : cuts)
            c.far -= glm::dot(c.normal, middle);
        for (auto& face : faces)
            for (auto& p : face)
                p -= middle;
        return middle;
    }
};

inline float any(float low, float high) { return float(get_uniform_random(low, high)); }

/** @brief Six sides and a point, one long, standing up. */
inline Solid crystal()
{
    Solid stone;
    const auto box = [&stone](glm::vec3 n, glm::vec3 u) {
        const auto v = glm::cross(n, u);
        stone.cuts.push_back({ n, 1.0F });
        stone.faces.push_back({ n - u - v, n + u - v, n + u + v, n - u + v });
    };
    for (const float s : { -1.0F, 1.0F }) {
        box({ s, 0, 0 }, { 0, 1, 0 });
        box({ 0, s, 0 }, { 0, 0, 1 });
        box({ 0, 0, s }, { 1, 0, 0 });
    }
    const float wide = any(0.13F, 0.21F);
    const float turned = any(0.0F, 1.0F);
    for (int n = 0; n < 6; ++n) {
        const float a = turned + glm::two_pi<float>() * n / 6.0F;
        const glm::vec3 out { std::cos(a), 0.0F, std::sin(a) };
        stone.cut({ glm::normalize(out + glm::vec3(0.0F, 0.06F, 0.0F)), wide * any(0.85F, 1.15F) });
        const auto tip = glm::normalize(out + glm::vec3(0.0F, any(0.55F, 0.8F), 0.0F));
        stone.cut({ tip, any(0.30F, 0.36F) });
    }
    for (int n = 0; n < 3; ++n) {
        const float a = turned + 2.1F * n;
        const glm::vec3 under { 0.5F * std::cos(a), -1.0F, 0.5F * std::sin(a) };
        stone.cut({ glm::normalize(under), any(0.36F, 0.44F) });
    }
    stone.tidy();
    return stone;
}

/** @brief Breaks it: every piece is what lies nearer to its own seed than to any other. */
inline std::vector<Solid> broken(const Solid& stone, int into)
{
    std::vector<glm::vec3> seeds;
    while (int(seeds.size()) < into) {
        const glm::vec3 p { any(-0.25F, 0.25F), any(-0.5F, 0.5F), any(-0.25F, 0.25F) };
        if (std::ranges::all_of(stone.cuts, [&p](const Cut& c) { return glm::dot(p, c.normal) < c.far; }))
            seeds.push_back(p);
    }
    std::vector<Solid> pieces;
    for (const auto& mine : seeds) {
        Solid piece = stone;
        for (const auto& other : seeds) {
            if (other == mine)
                continue;
            const auto way = glm::normalize(other - mine);
            piece.cut({ way, glm::dot(way, (mine + other) * 0.5F) });
        }
        piece.tidy();
        if (piece.faces.size() > 3)
            pieces.push_back(std::move(piece));
    }
    return pieces;
}
