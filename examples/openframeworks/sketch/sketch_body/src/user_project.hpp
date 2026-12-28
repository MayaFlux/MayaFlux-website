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
    void sing(std::span<const Kakshya::LineVertex> places)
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
        loud = std::min(1.0F, 14.0F * glm::distance(places[0].position, places[1].position));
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

void compose()
{
    const glm::vec4 amber(1.0F, 0.6F, 0.2F, 1.0F);

    auto window = create_window({ .title = "It has a body", .width = 1280, .height = 720 });
    window->show();

    const auto view = Kinesis::look_at_perspective({ 0.0F, 0.0F, 2.414F }, glm::vec3(0.0F),
        glm::radians(45.0F), aspect_ratio(window), 0.1F, 100.0F);

    auto path = vega.PathGeneratorNode(Kinesis::InterpolationMode::LINEAR, 2, life.remembered);
    auto line = vega.GeometryBuffer(path | Graphics) | Graphics;
    line->setup_rendering({ .target_window = window });
    line->get_render_processor()->set_view_transform(view);

    auto dots = vega.PointCollectionNode();
    dots->add_point({ .color = amber, .size = 14.0F });
    dots->add_point({ .position = { 9.0F, 0.0F, 0.0F }, .size = 20.0F }); // out of sight at first

    auto drawn = vega.GeometryBuffer(dots | Graphics) | Graphics;
    drawn->setup_rendering({ .target_window = window });
    drawn->get_render_processor()->set_view_transform(view);

    on_mouse_move(window, [dots, window, amber](double x, double y) {
        const auto hand = normalize_coords_aspect(x, y, window);
        dots->update_point(0, { .position = hand, .color = amber, .size = 14.0F });
    });

    auto& before = make_persistent(glm::vec3(0.0F));
    auto& back = make_persistent(size_t { 0 });
    auto& yours = make_persistent<Voice>();
    auto& answer = make_persistent<Voice>();
    auto& string = make_persistent<String>(110.0);
    auto& body = make_persistent<Body>(window, view, glm::vec3(1.0F, 0.6F, 0.25F));

    schedule_metro(1.0 / 60.0, [path, dots, amber,
                                   &before, &back, &yours, &answer, &string, &body] {
        const auto hand = dots->get_point(0).position;
        const bool moving = glm::distance(hand, before) > 0.002F;
        if (moving) {
            path->add_control_point(
                { .position = hand, .color = 0.15F * amber, .thickness = 0.8F });
            before = hand;
            ++back;
        }

        body.grown = glm::mix(body.grown, 1.0F, 0.03F);
        body.follow(hand);
        body.light(Nexus::InfluenceBlock::from({
            .position = hand + glm::vec3(0.0F, 0.35F, 0.25F),
            .intensity = 1.6F,
            .radius = 4.0F,
            .color = body.colour,
        }));

        const auto places = path->get_control_points();
        const std::span all(places);
        if (moving && places.size() > 8) {
            yours.sing(all.first(std::min(places.size(), life.stretch)));
            string.feel(all);
        } else {
            yours.rest();
        }

        if (places.size() <= life.stretch) {
            return;
        }

        const size_t oldest = places.size() - life.stretch;
        back = back == 0 ? oldest : std::min(back - 1, oldest);
        const auto then = places[back].position + glm::vec3(0.0F, 0.0F, 0.02F); // over the line
        dots->update_point(1, { .position = then, .size = 20.0F });
        answer.sing(all.subspan(back, life.stretch));
    }, "living", Vruta::ProcessingToken::FRAME_ACCURATE);
}
