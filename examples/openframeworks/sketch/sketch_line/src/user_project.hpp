#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"

void settings()
{
}

/** @brief The numbers worth changing first. */
constexpr struct {
    size_t remembered = 900; ///< Places kept, about fifteen seconds of moving
    size_t stretch = 128; ///< Places that make one tone, about two seconds
    size_t strands = 9;
    size_t joints = 36;
    float joint = 0.028F; ///< How far apart two joints keep
    size_t most = 7; ///< You, and six others
    size_t part = 240; ///< Places in the part of your path that one of them lives on
    float near = 0.45F; ///< Closer than this, two of them notice each other
} life;

/**
 * @brief A stretch of the path, read there and back as a tone.
 *
 * Across is what the left ear hears, up is what the right ear hears.
 */
struct Voice {
    using Shape = std::array<double, life.stretch>;

    std::array<std::array<std::atomic<float>, life.stretch>, 2> wave {};
    std::atomic<double> loud { 0.0 };
    std::shared_ptr<Nodes::Constant> pitch = vega.Constant(110.0);

    Voice()
    {
        std::vector<double> a, b;
        Kinesis::Discrete::one_pole(0.9997, a, b);

        for (const uint32_t ear : { 0U, 1U }) {
            auto along = vega.Phasor(vega.IIR(pitch, a, b), 0.0F);
            auto read = vega.Polynomial([this, ear, level = 0.0, now = Shape {},
                                            turn = size_t { 0 }](double t) mutable {
                level += 0.0005 * (loud - level);
                now[turn] += 0.02 * (wave[ear][turn] - now[turn]);
                turn = (turn + 1) % life.stretch;

                const double place = (1.0 - std::abs(2.0 * t - 1.0)) * (life.stretch - 1);
                const size_t near = std::min<size_t>(place, life.stretch - 2);
                return 0.25 * level * std::lerp(now[near], now[near + 1], place - near);
            });
            (along >> read) | Audio[ear];
        }
    }

    /** @brief Take these places as the wave: long ones sound low, quick ones loud. */
    void sing(std::span<const Kakshya::LineVertex> places, float share)
    {
        glm::vec3 low = places[0].position, high = low;
        float length = 0.1F;
        for (size_t i = 1; i < places.size(); ++i) {
            low = glm::min(low, places[i].position);
            high = glm::max(high, places[i].position);
            length += glm::distance(places[i].position, places[i - 1].position);
        }

        const auto middle = 0.5F * (low + high);
        const auto reach = glm::max(0.5F * (high - low), glm::vec3(0.05F));
        for (size_t i = 0; i < life.stretch; ++i) {
            const auto& place = places[i * places.size() / life.stretch];
            const auto shape = (place.position - middle) / reach;
            wave[0][i] = shape.x;
            wave[1][i] = shape.y;
        }
        pitch->set_constant(std::clamp(330.0 / length, 55.0, 440.0));
        const float speed = glm::distance(places[0].position, places[1].position);
        loud = share * std::min(1.0F, 14.0F * speed);
    }

    /** @brief Let the tone slide towards another's. */
    void lean(const Voice& other, double much)
    {
        pitch->set_constant(std::lerp(pitch->get_constant(), other.pitch->get_constant(), much));
    }

    void rest() { loud = 0.0; }
};

/** @brief A string that is plucked where the path turns sharply. */
struct String {
    std::shared_ptr<Nodes::Network::WaveguideNetwork> string;
    std::atomic<double> force { 0.0 };
    int rest = 0;

    explicit String(double pitch)
        : string(vega.WaveguideNetwork(
              Nodes::Network::WaveguideNetwork::WaveguideType::STRING, pitch))
    {
        string | Audio[{ 0, 1 }];
        string->set_output_scale(0.3);
        schedule_metro(0.004, [this] {
            if (const double now = force.exchange(0.0); now > 0.0) {
                string->pluck(0.2, now);
            }
        });
    }

    /** @brief Pluck when the path has just turned, harder the faster it went. */
    void feel(std::span<const Kakshya::LineVertex> places)
    {
        const auto came = places[4].position - places[8].position;
        const auto goes = places[0].position - places[4].position;
        const float speed = glm::length(goes);
        rest = std::max(0, rest - 1);
        if (rest > 0 || speed < 0.01F || glm::length(came) < 0.01F) {
            return;
        }
        if (glm::dot(glm::normalize(came), glm::normalize(goes)) < 0.6F) {
            force = std::min(1.0F, 0.2F + 2.0F * speed);
            rest = 12;
        }
    }
};

/** @brief Strands that hang from one place and follow it, joint after joint. */
struct Body {
    using Strand = std::vector<glm::vec3>;

    std::vector<Strand> strands { life.strands, Strand(life.joints) };
    std::vector<std::shared_ptr<Nodes::GpuSync::MeshWriterNode>> skins;
    Nexus::Influence<Nexus::InfluenceBlock>::Target light;
    glm::vec3 colour;
    float grown = 0.0F;
    float age = 0.0F;

    Body(const std::shared_ptr<Core::Window>& window, const Kinesis::ViewTransform& view,
        glm::vec3 hue)
        : colour(hue)
    {
        StructureConfig::Model model;
        for (size_t s = 0; s < life.strands; ++s) {
            skins.push_back(vega.MeshWriterNode());
            model.components.push_back({ .writer = skins.back() });
        }
        follow(glm::vec3(0.0F));

        model.render = { .target_window = window, .fragment_shader = "triangle_lit.frag.spv" };
        auto form = vega.mint(model);
        form->get_render_processor()->set_view_transform(view);
        light = Nexus::bind_influence_block(form->get_render_processor());
    }

    const glm::vec3& head() const { return strands[0][0]; }

    /** @brief Lead with the head. Every joint keeps its distance to the one before it. */
    void follow(const glm::vec3& goal)
    {
        age += 1.0F / 60.0F;
        const auto now = glm::mix(head(), goal, 0.15F);
        for (size_t s = 0; s < strands.size(); ++s) {
            const float turn = glm::two_pi<float>() * s / strands.size();
            const glm::vec3 side(std::cos(turn), 0.5F * std::sin(turn), std::sin(turn));

            auto& strand = strands[s];
            strand[0] = now;
            auto along = side + glm::vec3(0.0F, 0.6F, 0.0F);
            for (size_t i = 1; i < strand.size(); ++i) {
                const float sway = 0.0016F * std::sin(1.7F * age + turn - 0.25F * i);
                const auto pulled = strand[i] + sway * side - glm::vec3(0.0F, 0.0018F, 0.0F);
                const auto away = (pulled - strand[i - 1]) / life.joint;
                along = glm::normalize(glm::mix(away, along, i < 6 ? 0.45F : 0.12F));
                strand[i] = strand[i - 1] + life.joint * grown * along + glm::vec3(1e-6F);
            }

            skins[s]->set_mesh(Kinesis::generate_tube(strand, [this](float t) {
                const float bud = 0.044F * std::exp(-60.0F * (t - 0.12F) * (t - 0.12F));
                const float width = bud + 0.011F * (1.0F - t);
                return 0.0015F + grown * std::min(1.0F, 14.0F * t) * width;
            }, 10));
        }
    }
};

/** @brief A body with a voice and a string, and the part of your path that it lives on. */
struct Life {
    Body body;
    Voice voice;
    String string;
    glm::vec3 home;
    float pace;
    float along = 0.0F;
    size_t from = 0;
    int settled = 0;

    Life(const std::shared_ptr<Core::Window>& window, const Kinesis::ViewTransform& view, size_t i)
        : body(window, view, 0.5F + 0.45F * glm::cos(0.9F * i + glm::vec3(0.0F, 1.6F, 3.4F)))
        , string(82.5 * std::exp2(0.37 * i))
        , home(0.33F * std::sqrt(1.0F * i)
              * glm::vec3(1.5F * std::sin(2.4F * i), 0.8F * std::cos(2.4F * i), -0.6F))
        , pace(0.55F + 0.13F * i)
    {
    }

    /** @brief How far back on the path it is now. It goes over its part, there and back. */
    size_t back() const { return from + std::min(along, 2.0F * life.part - along); }

    /** @brief One step along its part. */
    void walk() { along = std::fmod(along + pace, 2.0F * life.part); }
};

void compose()
{
    const glm::vec4 amber(1.0F, 0.6F, 0.2F, 1.0F);

    auto window = create_window({ .title = "It keeps going", .width = 1280, .height = 720 });
    window->show();

    const auto view = Kinesis::look_at_perspective({ 0.0F, 0.0F, 2.414F }, glm::vec3(0.0F),
        glm::radians(45.0F), aspect_ratio(window), 0.1F, 100.0F);

    auto desk = create_window({ .title = "The line they live on", .width = 1280, .height = 720 });
    desk->show();

    auto path = vega.PathGeneratorNode(Kinesis::InterpolationMode::LINEAR, 2, life.remembered);
    auto line = vega.GeometryBuffer(path | Graphics) | Graphics;
    line->setup_rendering({ .target_window = desk });
    line->get_render_processor()->set_view_transform(view);

    auto dots = vega.PointCollectionNode();
    dots->add_point({ .color = amber, .size = 14.0F });

    auto drawn = vega.GeometryBuffer(dots | Graphics) | Graphics;
    drawn->setup_rendering({ .target_window = window });
    drawn->get_render_processor()->set_view_transform(view);

    on_mouse_move(window, [dots, window, amber](double x, double y) {
        const auto hand = normalize_coords_aspect(x, y, window);
        dots->update_point(0, { .position = hand, .color = amber, .size = 14.0F });
    });

    auto& before = make_persistent(glm::vec3(0.0F));
    auto& still = make_persistent(0);
    auto& awake = make_persistent(size_t { 1 });
    auto& all = make_persistent(std::deque<Life> {});
    for (size_t i = 0; i < life.most; ++i) {
        all.emplace_back(window, view, i);
    }

    schedule_metro(3.0, [path, &all, &awake] {
        const size_t kept = path->get_control_point_count();
        const size_t needed = life.part + life.stretch;
        if (awake < all.size() && kept > needed) {
            all[awake].from = get_uniform_random(0.0, kept - needed);
            ++awake;
        }
    }, "births", Vruta::ProcessingToken::FRAME_ACCURATE);

    schedule_metro(1.0 / 60.0, [path, dots, amber, &before, &all, &awake, &still] {
        const auto hand = dots->get_point(0).position;
        const bool moving = glm::distance(hand, before) > 0.002F;
        if (moving) {
            path->add_control_point(
                { .position = hand, .color = 0.3F * amber, .thickness = 0.8F });
            before = hand;
        }

        const auto places = path->get_control_points();
        const std::span line(places);
        still = moving ? 0 : still + 1;
        const bool let_go = still > 90 && places.size() > life.part + life.stretch;

        for (size_t i = 0; i < awake; ++i) {
            auto& one = all[i];
            const bool led = i == 0 && !let_go;
            auto goal = hand;
            size_t back = 0;
            if (!led) {
                one.walk();
                back = std::min(one.back(), places.size() - life.stretch);
                goal = one.home + 0.6F * places[back].position;
            }

            Life* other = nullptr;
            float nearest = life.near;
            for (size_t k = 0; k < awake; ++k) {
                const float away = glm::distance(one.body.head(), all[k].body.head());
                if (k != i && away < nearest) {
                    nearest = away;
                    other = &all[k];
                }
            }

            const float close = 1.0F - nearest / life.near;
            auto lamp = hand + glm::vec3(0.0F, 0.35F, 0.25F);
            auto shine = one.body.colour;
            if (other) {
                goal = glm::mix(goal, other->body.head(), 0.35F * close);
                lamp = glm::mix(lamp, other->body.head() + glm::vec3(0.0F, 0.1F, 0.2F), close);
                shine = glm::mix(shine, other->body.colour, 0.7F * close);
            }

            one.body.grown = glm::mix(one.body.grown, 1.0F + 0.5F * close, 0.03F);
            one.body.follow(goal);
            one.body.light(Nexus::InfluenceBlock::from({
                .position = lamp,
                .intensity = 1.6F + 1.2F * close,
                .radius = 4.0F,
                .color = shine,
            }));

            if (places.size() <= 8 || (led && !moving)) {
                one.voice.rest();
                continue;
            }
            const auto part = line.subspan(back, std::min(places.size(), life.stretch));
            one.voice.sing(part, 0.7F + 0.5F * close);
            one.string.feel(part);
            if (other) {
                one.voice.lean(other->voice, 0.8F * close);
            }

            one.settled = std::max(0, one.settled - 1);
            if (let_go && other && close > 0.4F && one.settled + other->settled == 0) {
                std::swap(one.from, other->from);
                one.settled = other->settled = 360;
            }
        }
    }, "living", Vruta::ProcessingToken::FRAME_ACCURATE);

    auto marks = vega.PointCollectionNode();
    for (const auto& one : all) {
        marks->add_point({ .position = { 9.0F, 0.0F, 0.0F },
            .color = glm::vec4(one.body.colour, 1.0F),
            .size = 18.0F });
    }

    auto readers = vega.GeometryBuffer(marks | Graphics) | Graphics;
    readers->setup_rendering({ .target_window = desk });
    readers->get_render_processor()->set_view_transform(view);

    schedule_metro(1.0 / 60.0, [path, marks, &all, &awake] {
        const size_t kept = path->get_control_point_count();
        for (size_t i = 0; i < awake && kept > life.stretch; ++i) {
            auto mark = marks->get_point(i);
            const size_t back = std::min(all[i].back(), kept - life.stretch);
            mark.position = path->get_control_point(back).position;
            mark.position.z = 0.02F; // over the line
            marks->update_point(i, mark);
        }
    }, "marks", Vruta::ProcessingToken::FRAME_ACCURATE);

    auto& held = make_persistent(size_t { 0 });

    const auto pull = [path, desk, &held](double x, double y) {
        auto places = path->get_control_points();
        if (places.empty()) {
            return;
        }
        const auto by = normalize_coords_aspect(x, y, desk) - places[held].position;
        for (size_t i = 0; i < places.size(); ++i) {
            const float away = (1.0F * i - 1.0F * held) / 35.0F;
            places[i].position += std::exp(-away * away) * by;
        }
        path->set_control_points(places);
    };

    const auto take = [path, desk, &held](double x, double y) {
        const auto touched = normalize_coords_aspect(x, y, desk);
        const auto places = path->get_control_points();
        float nearest = 9.0F;
        for (size_t i = 0; i < places.size(); ++i) {
            const float away = glm::distance(touched, places[i].position);
            if (away < nearest) {
                nearest = away;
                held = i;
            }
        }
    };

    on_mouse_drag(desk, IO::MouseButtons::Left, pull, take);
}
