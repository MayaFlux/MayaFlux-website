#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/WorkflowIncludes.hpp"

void settings()
{
}

/** A person as a crystal that never stops forming: the camera's picture cut out and measured for motion, kept for a few seconds, and cut into facets. */
void compose()
{
    using namespace Kinesis::Vision;

    static auto vision = create_vision_workflow();

    auto window = create_window({ .title = "Crystal", .width = 1280, .height = 720 });
    auto camera = choose_camera();

    auto flows = std::make_shared<Kakshya::TextureCollection>(
        Kakshya::TextureCollectionSpec {
            .width = 640,
            .height = 360,
            .format = Portal::Graphics::ImageFormat::RGBA32F,
            .ring_layers = 64,
        });
    auto people = std::make_shared<Kakshya::TextureCollection>(
        Kakshya::TextureCollectionSpec {
            .width = 640,
            .height = 360,
            .ring_layers = 64,
        });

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

    auto matrix = Yantra::Vision::VisionMatrix::create(query, Yantra::VisionExtractMode::SelectElement);
    auto config = matrix->analyzer()->config<Yantra::VisionAnalyzerConfig>();
    config.model_side = 336;
    matrix->analyzer()->set_config(config);

    auto stream = vision->process_to_stream({
        .source = camera,
        .matrix = matrix,
        .layers = { .width = 640, .height = 360, .format = Portal::Graphics::ImageFormat::RGBA32F, .ring_frames = 16 },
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
                 if (!executor || !frame || !analysis.class_map || vision_boxes(analysis.assembly).empty()) {
                     return nullptr;
                 }
                 const auto map = analysis.class_map->to_image(0);
                 return m.extractor()->mask(*executor, frame->to_image(0), analysis, map->get_width(), map->get_height());
             } },
        },
    });

    stream.render({ .target_window = window, .fragment_shader = "crystal.frag" });
    for (int moment = 0; moment < 8; ++moment) {
        stream.layer().from(flows, 10.0).lag(0.4 * moment);
    }
    for (int moment = 0; moment < 8; ++moment) {
        stream.layer().from(people, 10.0).lag(0.4 * moment);
    }
    stream.every(2.0, [matrix, flows, people](Kriya::Chimera& c) {
        const double measured = matrix->analysis_rate();
        if (measured <= 0.0) {
            return;
        }
        for (int moment = 0; moment < 8; ++moment) {
            c.set(moment, flows, measured);
            c.set(8 + moment, people, measured);
        }
    });

    store(stream.start());

    window->show();
}
