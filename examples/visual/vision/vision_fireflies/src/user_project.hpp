#pragma once

#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"
#include "MayaFlux/WorkflowIncludes.hpp"

void settings()
{
}

namespace swarm {

constexpr uint32_t moments = 8;
constexpr double gap = 0.4;
constexpr double settle = 1.0;

/**
 * What the shaders are told. Every number is a plain value
 * that a key, the mouse or the clock writes.
 */
struct State {
    float since = 0.0F;
    float swarm_zero = 1.0e9F;
    float held = 0.0F;
    float epoch = 0.0F;
    glm::vec2 mouse { 0.0F };
    glm::vec2 pulse { 0.0F };
    float pull = 0.0F;
    float pulse_age = -1.0F;
    float palette = 0.0F;
    float stiffness = 1.0F;
    float temperature = 1.0F;
    float gravity = 0.0F;

    [[nodiscard]] float swarm_time() const { return since - swarm_zero; }
};

}

/**
 * A person held still for a few seconds on a key, cut into crystal facets,
 * and the facets let go as fireflies that fall into step
 * and answer the mouse and keys.
 */
void compose()
{
    using namespace Kinesis::Vision;
    using namespace swarm;
    using Grid = Buffers::RelaxationGridBuffer;
    using Packed = Kakshya::GpuValue;

    static auto vision = create_vision_workflow();

    auto window = create_window({ .title = "Swarm", .width = 1280, .height = 720 });
    auto camera = choose_camera();

    Kakshya::TextureCollectionSpec spec { .width = 640, .height = 360, .ring_layers = 64 };
    auto people = std::make_shared<Kakshya::TextureCollection>(spec);
    spec.format = Portal::Graphics::ImageFormat::RGBA32F;
    auto flows = std::make_shared<Kakshya::TextureCollection>(spec);

    VisionQuery query;
    query.intents = VisionIntent::FindElements | VisionIntent::EstimateMotion;
    query.find_elements = FindElementsParams {
        .components = { .export_label_buffer = true },
        .contours = { .min_area = 0.002F },
        .segmentation = {
            .space = SegmentationSpace::ClassMask,
            .method = ThresholdParams { .value = 0.5F },
            .classes = { .vocabulary = LabelVocabulary::Voc2012, .classes = { 15 } },
        },
    };
    query.estimate_motion = EstimateMotionParams { .flow = { .eigen_threshold = 3.0e-4F } };

    auto matrix = Yantra::Vision::VisionMatrix::create(
        query, Yantra::VisionExtractMode::SelectElement);
    auto config = matrix->analyzer()->config<Yantra::VisionAnalyzerConfig>();
    config.model_side = 336;
    matrix->analyzer()->set_config(config);

    auto stream = vision->process_to_stream({
        .source = camera,
        .matrix = matrix,
        .layers = {
            .width = spec.width,
            .height = spec.height,
            .format = spec.format,
            .ring_frames = 2 * moments,
        },
        .fit = Portal::Graphics::FitMode::STRETCH,
        .record = {
            { flows, [](Yantra::Vision::VisionMatrix& m) {
                 const auto lane = m.result(VisionIntent::EstimateMotion);
                 return lane ? lane->flow : nullptr;
             } },
            { people, [](Yantra::Vision::VisionMatrix& m) -> std::shared_ptr<Core::VKImage> {
                 const auto& analysis = m.analysis();
                 auto* executor = m.analyzer()->get_executor();
                 const auto frame = m.analyzer()->get_frame();
                 if (!executor || !frame || !analysis.class_map
                     || vision_boxes(analysis.assembly).empty()) {
                     return nullptr;
                 }
                 const auto map = analysis.class_map->to_image(0);
                 return m.extractor()->mask(
                     *executor, frame->to_image(0), analysis, map->get_width(), map->get_height());
             } },
        },
    });

    stream.render({
                      .target_window = window,
                      .fragment_shader = "crystal.frag",
                      .draw_band = Portal::Graphics::DrawBand::BACKDROP,
                  })
        .layer_data();
    for (const auto& source : { flows, people }) {
        for (uint32_t moment = 0; moment < moments; ++moment) {
            stream.layer().from(source, 10.0);
        }
    }
    static auto chimera = stream.start();

    auto grid = vega.evolve(
        Grid::GridConfig {
            .width = 112,
            .height = 63,
            .rule = {
                .state = Kakshya::GpuDataFormat::MAT4_F32,
                .shader = "rule.comp.spv",
                .constants = std::vector<Grid::GridConfig::Constant>(14, 0.0F),
            },
            .emit = {
                .state = Kakshya::GpuDataFormat::MAT4_F32,
                .shader = "emit.comp.spv",
                .constants = std::vector<Grid::GridConfig::Constant>(4, 0.0F),
            },
        },
        {
            .target_window = window,
            .vertex_shader = "point.vert.spv",
            .fragment_shader = "point.frag.spv",
        });
    if (!grid) {
        return;
    }

    auto state = std::make_shared<State>();
    grid->step_processor()->feed("clock", [state] {
        return Packed { glm::vec2(state->swarm_time(), 1.0F / 60.0F) };
    }, 8);
    grid->step_processor()->feed("world", [state] {
        return Packed { glm::vec4(state->epoch, state->held, state->gravity, state->stiffness) };
    }, 16);
    grid->step_processor()->feed("hand", [state] {
        return Packed { glm::vec4(state->mouse, state->pull, state->pulse_age) };
    }, 32);
    grid->step_processor()->feed("touch", [state] {
        return Packed { glm::vec4(state->pulse, state->temperature, 0.0F) };
    }, 48);
    grid->emit_processor()->feed("scale", [window] {
        return static_cast<double>(window->get_state().current_width) / 1280.0;
    }, 8);
    grid->emit_processor()->feed("look", [state] {
        return Packed { glm::vec4(state->swarm_time(), state->held, state->palette, 0.0F) };
    }, 16);

    auto renderer = grid->get_render_processor();
    Portal::Graphics::BlendAttachmentConfig glow;
    glow.blend_enable = true;
    glow.src_color_factor = Portal::Graphics::BlendFactor::ONE;
    glow.dst_color_factor = Portal::Graphics::BlendFactor::ONE_MINUS_SRC_ALPHA;
    glow.src_alpha_factor = Portal::Graphics::BlendFactor::ONE;
    glow.dst_alpha_factor = Portal::Graphics::BlendFactor::ONE_MINUS_SRC_ALPHA;
    renderer->set_blend_attachment(glow);
    renderer->add_binding(
        "held_layers",
        Buffers::ShaderBinding(0, 2, vk::DescriptorType::eCombinedImageSampler));
    schedule_sequence({
        { 0.1, [renderer, held = stream.get_buffer()] {
             renderer->bind_texture({ .name = "held_layers", .image = held->get_texture() });
         } },
    }, "swarm_bind", Vruta::ProcessingToken::FRAME_ACCURATE);

    const auto gather = [state] {
        state->since = 0.0F;
        state->swarm_zero = 1.0e9F;
        state->held = 0.0F;
        state->epoch += 1.0F;
        for (uint32_t layer = 0; layer < 2 * moments; ++layer) {
            chimera.cut(layer, 0.25);
            chimera.speed(layer, 1.0);
        }
        std::vector<std::pair<double, std::function<void()>>> timeline;
        for (uint32_t moment = 0; moment < moments; ++moment) {
            timeline.push_back({ moment == 0 ? 0.0 : gap, [state, moment] {
                                    chimera.speed(moment, 0.0);
                                    chimera.speed(moments + moment, 0.0);
                                    state->held = static_cast<float>(moment + 1);
                                } });
        }
        timeline.push_back({ settle, [state] { state->swarm_zero = state->since; } });
        schedule_sequence(std::move(timeline), "swarm_gather", Vruta::ProcessingToken::FRAME_ACCURATE);
    };

    schedule_metro(1.0 / 60.0, [state] {
        state->since += 1.0F / 60.0F;
        if (state->pulse_age >= 0.0F) {
            state->pulse_age = state->pulse_age < 3.0F ? state->pulse_age + 1.0F / 60.0F : -1.0F;
        }
        chimera.params(0, glm::vec4(state->since, state->held, state->swarm_time(), 0.0F));
    }, "swarm_clock", Vruta::ProcessingToken::FRAME_ACCURATE);

    const auto aim = [state, window](double x, double y) {
        const auto at = normalize_coords(x, y, window);
        state->mouse = { at.x, at.y };
    };
    on_mouse_move(window, aim, "swarm_aim");
    for (const auto& [button, side, sign] : {
             std::tuple { IO::MouseButtons::Left, "left", 1.0F },
             std::tuple { IO::MouseButtons::Right, "right", -1.0F },
         }) {
        on_mouse_pressed(window, button, [state, aim, sign](double x, double y) {
            aim(x, y);
            state->pull += sign;
            if (sign > 0.0F) {
                state->pulse = state->mouse;
                state->pulse_age = 0.0F;
            }
        }, std::string("swarm_down_") + side);
        on_mouse_released(window, button, [state, sign](double, double) {
            state->pull -= sign;
        }, std::string("swarm_up_") + side);
    }

    const auto nudge = [state](float State::*value, float by) {
        return [state, value, by] {
            state.get()->*value = std::clamp(state.get()->*value + by, 0.0F, 3.0F);
        };
    };
    const auto choose = [state](float palette) {
        return [state, palette] { state->palette = palette; };
    };
    const std::vector<std::pair<IO::Keys, std::function<void()>>> keys {
        { IO::Keys::Space, gather },
        { IO::Keys::N1, choose(0.0F) },
        { IO::Keys::N2, choose(1.0F) },
        { IO::Keys::N3, choose(2.0F) },
        { IO::Keys::Up, nudge(&State::stiffness, 0.25F) },
        { IO::Keys::Down, nudge(&State::stiffness, -0.25F) },
        { IO::Keys::Right, nudge(&State::temperature, 0.25F) },
        { IO::Keys::Left, nudge(&State::temperature, -0.25F) },
        { IO::Keys::R, [state] {
             state->epoch += 1.0F;
             state->swarm_zero = state->since;
         } },
    };
    for (const auto& [key, act] : keys) {
        on_key_pressed(window, key, act, "swarm_key_" + std::to_string(static_cast<int>(key)));
    }

    window->show();
}
