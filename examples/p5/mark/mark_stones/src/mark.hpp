#pragma once

/** One stroke of a hand, and the strokes it is made of. */

using Turn = std::complex<float>;

/** @brief A place on the stroke. */
struct Moment {
    glm::vec2 at;
    float wide;
    float hurry; ///< 0 where the hand lingered, 1 where it was fastest
};

constexpr struct {
    uint32_t many = 220;
    uint32_t steps = 512;
} made;

/** @brief A stroke one unit long, round its own middle, and where and how large it was drawn. */
struct Stroke {
    std::vector<Moment> line;
    glm::vec2 drawn_at { 0.0F };
    float drawn_size = 1.0F;
};

/** @brief Turns where a hand was, and how hard it pressed, into a stroke. */
inline Stroke stroke_of(const std::vector<glm::vec3>& hand)
{
    const auto through = [&hand](float t) {
        const float at = std::clamp(t, 0.0F, 1.0F) * (hand.size() - 1.0F);
        const int n = std::min(int(at), int(hand.size()) - 2);
        Eigen::MatrixXd four(3, 4);
        for (int k = 0; k < 4; ++k) {
            const auto& p = hand[std::clamp(n + k - 1, 0, int(hand.size()) - 1)];
            four.col(k) << p.x, p.y, p.z;
        }
        const Eigen::Vector3f on = Kinesis::catmull_rom_spline(four, at - n).cast<float>();
        return glm::vec3(on.x(), on.y(), on.z());
    };
    std::vector<Moment> line;
    glm::vec2 low(1e9F);
    glm::vec2 high(-1e9F);
    float fastest = 0.0F;
    for (uint32_t n = 0; n < made.steps; ++n) {
        const float t = n / (made.steps - 1.0F);
        const auto here = through(t);
        const float speed = glm::distance(glm::vec2(through(t + 0.01F)), glm::vec2(through(t - 0.01F)));
        line.push_back({ glm::vec2(here), here.z, speed });
        low = glm::min(low, glm::vec2(here));
        high = glm::max(high, glm::vec2(here));
        fastest = std::max(fastest, speed);
    }
    const float size = glm::length(high - low);
    for (auto& m : line) {
        m.at = (m.at - (low + high) * 0.5F) / size;
        m.wide /= size;
        m.hurry /= fastest;
    }
    return { .line = std::move(line), .drawn_at = (low + high) * 0.5F, .drawn_size = size };
}

/** @brief What a stroke is made of: itself, many times, each turned the way the hand went there. */
struct Made {
    std::vector<Moment> line;
    std::vector<std::pair<Turn, Turn>> parts; ///< turned and sized by the first, moved by the second
    uint32_t chosen = 0; ///< the one you go into
    Turn middle; ///< the place that is the same in all of them
};

inline Made made_of(std::vector<Moment> line)
{
    Made all { .line = std::move(line) };
    const auto heading = [&all](uint32_t n) {
        const auto on = all.line[std::min(n + 6, made.steps - 1)].at - all.line[n < 6 ? 0 : n - 6].at;
        return std::atan2(on.y, on.x);
    };
    const auto whole = all.line.back().at - all.line.front().at;
    const float own = std::atan2(whole.y, whole.x);
    float widest = 0.0F;
    for (const auto& m : all.line)
        widest = std::max(widest, m.wide);

    for (uint32_t k = 0; k < made.many; ++k) {
        const auto n = uint32_t((k + 0.5F) / made.many * made.steps);
        const auto& m = all.line[n];
        const float way = heading(n);
        const float aside = get_uniform_random(-0.85, 0.85) * m.wide;
        const glm::vec2 at = m.at + aside * glm::vec2(-std::sin(way), std::cos(way));
        const float size = glm::mix(0.030F, 0.085F, m.wide / widest) * get_uniform_random(0.75, 1.15);
        all.parts.emplace_back(std::polar(size, way - own + float(get_uniform_random(-0.35, 0.35))), Turn(at.x, at.y));
    }

    // Go into one near the widest place, and keep the others a little away from where it leads.
    for (uint32_t k = made.many / 5; k < made.many * 4 / 5; ++k)
        if (std::abs(all.parts[k].first) > std::abs(all.parts[all.chosen].first))
            all.chosen = k;
    const auto [a, b] = all.parts[all.chosen];
    all.middle = b / (1.0F - a);
    for (uint32_t k = 0; k < made.many; ++k) {
        if (k == all.chosen)
            continue;
        auto& [turned, moved] = all.parts[k];
        for (const auto& m : all.line) {
            const Turn ink = turned * Turn(m.at.x, m.at.y) + moved;
            const float room = 0.16F * std::abs(a) + std::abs(turned) * m.wide;
            const auto gap = ink - all.middle;
            if (std::abs(gap) < room)
                moved += gap / std::max(std::abs(gap), 1e-5F) * (room - std::abs(gap));
        }
    }
    return all;
}
