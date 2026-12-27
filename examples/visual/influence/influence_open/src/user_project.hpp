#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/Nexus/Pheme/FieldTargets.hpp"

void settings()
{
}

/** Where the function is at a moment: a loop that sways and rises and falls. */
glm::vec3 wander(float t)
{
    return { 0.8F * std::cos(t), 0.5F * std::sin(1.7F * t), 0.55F + 0.25F * std::sin(0.6F * t) };
}

/** Takes the numbers of the function and hands them to one picture. */
using Picture = std::shared_ptr<Buffers::TextureBuffer>;
using Reader = std::function<void(const Nexus::InfluenceBlock&)>;

/** How much of each read the picture takes up. */
struct Reads {
    float shade = 0.0F;
    float tint = 1.0F;
    float bulge = 0.0F;
    float depth = 0.0F;
};

void compose()
{
    /** @brief The size of the window. */
    constexpr struct {
        uint32_t width = 960;
        uint32_t height = 540;
    } frame_size;

    /** @brief The one function: how strong, how far it reaches and how it moves. */
    constexpr struct {
        float strength = 8.0F;
        float reach = 1.3F;
        float speed = 0.02F;
        float hover = 0.55F;
    } drive;

    auto window = create_window({ "Influence", frame_size.width, frame_size.height });

    auto& pictures = make_persistent(std::vector<Picture> {});
    auto& readers = make_persistent(std::vector<Reader> {});
    for (int i = 0; i < 3; ++i) {
        auto picture = choose_image() | Graphics;
        picture->setup_rendering({
            .target_window = window,
            .fragment_shader = "influence.frag.spv",
        });
        auto renderer = picture->get_render_processor();
        renderer->set_visible(pictures.empty(), picture);
        readers.push_back(Nexus::bind_influence_block(renderer));
        pictures.push_back(picture);
    }

    auto& shown = make_persistent(0U);
    on_key_pressed(window, IO::Keys::Tab, [&] {
        pictures[shown]->get_render_processor()->set_visible(false, pictures[shown]);
        shown = (shown + 1) % pictures.size();
        pictures[shown]->get_render_processor()->set_visible(true, pictures[shown]);
    });

    auto& mouse = make_persistent(glm::vec2(0.0F));
    auto& follow = make_persistent(false);
    on_mouse_move(window, [&](double x, double y) {
        mouse = glm::vec2(2 * x / frame_size.width - 1, 1 - 2 * y / frame_size.height);
    });
    on_key_pressed(window, IO::Keys::Space, [&] { follow = !follow; });

    auto& reads = make_persistent(Reads {});
    on_key_pressed(window, IO::Keys::N1, [&] { reads.shade = 1.0F - reads.shade; });
    on_key_pressed(window, IO::Keys::N2, [&] { reads.tint = 1.0F - reads.tint; });
    on_key_pressed(window, IO::Keys::N3, [&] { reads.bulge = 1.0F - reads.bulge; });
    on_key_pressed(window, IO::Keys::N4, [&] { reads.depth = 1.0F - reads.depth; });

    auto& turn = make_persistent(0.0F);
    schedule_metro(1.0 / 60.0, [&] {
        turn += drive.speed;
        const glm::vec3 warm { 1.0F, 0.55F, 0.3F };
        const auto influence = Nexus::InfluenceBlock::from({
            .position = follow ? glm::vec3(mouse, drive.hover) : wander(turn),
            .intensity = drive.strength * reads.shade,
            .radius = drive.reach,
            .color = glm::mix(glm::vec3(1.0F), warm, reads.tint),
            .size = reads.bulge,
            .extent = glm::vec2(reads.depth, 0.0F),
        });
        for (const auto& read : readers) {
            read(influence);
        }
    },
        "influence", Vruta::ProcessingToken::FRAME_ACCURATE);

    window->show();
}
