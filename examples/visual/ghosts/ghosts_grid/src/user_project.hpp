#include "MayaFlux/Kakshya/Source/TextureCollection.hpp"
#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/Portal/Graphics/SamplerForge.hpp"

void settings()
{
}

void compose()
{
    constexpr uint32_t width = 640;
    constexpr uint32_t height = 360;
    constexpr uint32_t moments = 32;

    auto window = create_window({ "Ghosts", 960, 540 });

    auto io = get_io_manager();
    auto [film, sound] = choose_video({ .target_width = width, .target_height = height });
    film->set_looping(true);
    auto frames = io->hook_video_container_to_buffer(film);

    auto past = std::make_shared<Kakshya::TextureCollection>(
        Kakshya::TextureCollectionSpec { .width = width, .height = height, .ring_layers = 360 });

    auto builder = create_chimera(
        { .width = width, .height = height, .ring_frames = moments },
        { .target_window = window, .fragment_shader = "grid.frag", .default_sampler = Portal::Graphics::SamplerPresets::mirrored() });

    builder.record(Kriya::BufferOperation::capture_to_collection(frames, past));

    builder.layer().from(past).lag(0.0).params({ 0.0F, 0.0F, 0.0F, 0.0F });
    for (uint32_t i = 1; i < moments; ++i) {
        builder.layer().from(past).lag(0.04 * std::pow(1.17, i));
    }

    auto clock = std::make_shared<double>(0.0);
    builder.every(1.0 / 60.0, [clock](Kriya::Chimera& set) {
        *clock += 1.0 / 60.0;
        set.params(0, glm::vec4(static_cast<float>(*clock), 0.0F, 0.0F, 0.0F));
    });

    store(builder.start());
    window->show();
}
