#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/WorkflowIncludes.hpp"

#include "MayaFlux/Nodes/Network/Operators/GpuFieldOperator.hpp"

/** What moves the lines on the graphics card: a slow wave in the plane of the picture. */
namespace OutlineFields {

using namespace MayaFlux::ShaderCompat;

const auto wave = MF_FIELD_T(wave, [](vec3 p, float t) -> vec3 {
    const float waves_across = 9.0f;
    const float drift_up = 0.7f;
    const float drift_across = 0.6f;
    const float strength = 0.012f;
    return vec3(
               sin(p.y * waves_across + t * drift_up),
               sin(p.x * waves_across - t * drift_across),
               0.0f)
        * strength;
});

}

void settings()
{
}

namespace outline {

constexpr uint32_t contours = 2;
constexpr uint32_t ring_points = 150;
constexpr std::array<float, 6> chord_spans { 0.5F, 0.4F, 0.3F, 0.2F, 0.12F, 0.06F };
constexpr uint32_t span_count = static_cast<uint32_t>(chord_spans.size());
constexpr uint32_t clusters = contours * span_count;
constexpr uint32_t control_points = 2U * ring_points;
constexpr uint32_t samples_per_segment = 6;

constexpr float contour_min_area = 0.004F;
constexpr uint32_t contour_max_points = 1024;
constexpr uint32_t model_side = 336;

constexpr float picture_aspect = 16.0F / 9.0F;
constexpr float view_fov_degrees = 45.0F;
constexpr float view_near = 0.1F;
constexpr float view_far = 100.0F;
constexpr float view_distance = 2.4142F;

constexpr float curve_width = 0.0006F;
constexpr float mesh_width = 0.004F;

constexpr double analysis_interval = 0.008;

const glm::vec3 room_min { -1.9F, -1.1F, -0.2F };
const glm::vec3 room_max { 1.9F, 1.1F, 0.2F };
const glm::vec3 parked { 0.0F, 1.6F, 0.0F };
const glm::vec4 white { 1.0F };
const std::array<glm::vec4, span_count> span_colours { {
    { 1.0F, 0.3F, 0.25F, 1.0F },
    { 1.0F, 0.65F, 0.15F, 1.0F },
    { 0.85F, 1.0F, 0.25F, 1.0F },
    { 0.25F, 1.0F, 0.65F, 1.0F },
    { 0.25F, 0.65F, 1.0F, 1.0F },
    { 0.75F, 0.35F, 1.0F, 1.0F },
} };

glm::vec3 to_view(const glm::vec2& picture)
{
    return { (picture.x * 2.0F - 1.0F) * picture_aspect, 1.0F - picture.y * 2.0F, 0.0F };
}

/** A closed contour as a fixed number of points an equal distance apart, starting at its highest point. */
std::vector<glm::vec3> ring_of(const Kinesis::Vision::Contour& contour)
{
    std::vector<glm::vec2> ring;
    ring.reserve(contour.points.size() + 1);
    for (const auto& point : contour.points) {
        const glm::vec3 view = to_view(point);
        ring.emplace_back(view.x, view.y);
    }

    const auto top = std::ranges::max_element(ring, [](const glm::vec2& a, const glm::vec2& b) {
        return a.y < b.y || (a.y == b.y && a.x > b.x);
    });
    std::ranges::rotate(ring, top);
    ring.push_back(ring.front());

    std::vector<float> reach(ring.size(), 0.0F);
    for (size_t i = 1; i < ring.size(); ++i) {
        reach[i] = reach[i - 1] + glm::distance(ring[i - 1], ring[i]);
    }

    std::vector<glm::vec3> points;
    points.reserve(ring_points);
    size_t at = 1;
    for (uint32_t k = 0; k < ring_points; ++k) {
        const float target = reach.back() * static_cast<float>(k) / static_cast<float>(ring_points);
        while (at + 1 < ring.size() && reach[at] < target) {
            ++at;
        }
        const float span = reach[at] - reach[at - 1];
        const float along = span > 0.0F ? (target - reach[at - 1]) / span : 0.0F;
        const glm::vec2 on = glm::mix(ring[at - 1], ring[at], along);
        points.emplace_back(on.x, on.y, 0.0F);
    }
    return points;
}

/** The control points of one span's path: every point of the ring, then the point that far along it, and so on round. */
std::vector<Kakshya::LineVertex> chords(const std::vector<glm::vec3>& ring, float span)
{
    const auto step = static_cast<uint32_t>(std::lround(span * static_cast<float>(ring_points)));
    std::vector<Kakshya::LineVertex> points;
    points.reserve(control_points);
    for (uint32_t k = 0; k < ring_points; ++k) {
        points.push_back({ .position = ring[k], .color = white, .thickness = curve_width });
        points.push_back({ .position = ring[(k + step) % ring_points], .color = white, .thickness = curve_width });
    }
    return points;
}

/** A ring nobody can see, for a contour that is not there: its points on a tiny circle off the top of the picture. */
std::vector<glm::vec3> hidden_ring()
{
    std::vector<glm::vec3> points;
    points.reserve(ring_points);
    for (uint32_t k = 0; k < ring_points; ++k) {
        const float angle = glm::two_pi<float>() * static_cast<float>(k) / static_cast<float>(ring_points);
        points.emplace_back(parked.x + 0.05F * std::cos(angle), parked.y + 0.05F * std::sin(angle), 0.0F);
    }
    return points;
}

std::vector<Kakshya::LineVertex> mesh_vertices(const std::vector<glm::vec3>& ring)
{
    std::vector<Kakshya::LineVertex> points;
    points.reserve(ring_points);
    for (const auto& at : ring) {
        points.push_back({ .position = at, .color = white, .thickness = mesh_width });
    }
    return points;
}

}

/** A person's contours as lines on the graphics card: curves swept between each outline point and the points a fixed way round, and a Gabriel mesh across the outline. */
void compose()
{
    using namespace Kinesis::Vision;
    using Nodes::Network::GpuFieldOperator;
    using Nodes::Network::PathOperator;
    using Nodes::Network::TopologyOperator;

    auto window = create_window({ .title = "Outline", .width = 1920, .height = 1080 });
    auto camera = choose_camera();
    auto frames = get_io_manager()->hook_camera_to_buffer(camera);

    VisionQuery query;
    query.intents = VisionIntent::FindElements;
    query.find_elements = FindElementsParams {
        .contours = {
            .min_area = outline::contour_min_area,
            .max_contours = outline::contours,
            .max_points_per_contour = outline::contour_max_points },
        .segmentation = { .space = SegmentationSpace::ClassMask, .method = ThresholdParams { .value = 0.5F }, .classes = { .vocabulary = LabelVocabulary::Voc2012, .classes = { 15 } } },
    };
    auto matrix = Yantra::Vision::VisionMatrix::create(query);
    auto config = matrix->analyzer()->config<Yantra::VisionAnalyzerConfig>();
    config.model_side = outline::model_side;
    matrix->analyzer()->set_config(config);

    const auto view = Kinesis::look_at_perspective(
        { 0.0F, 0.0F, outline::view_distance }, { 0.0F, 0.0F, 0.0F },
        glm::radians(outline::view_fov_degrees), outline::picture_aspect, outline::view_near, outline::view_far);

    auto cloud = vega.PointCloudNetwork(0, outline::room_min, outline::room_max) | Graphics;
    cloud->set_unit_extents(true);

    auto graph = cloud->create_operator<TopologyOperator>(Kinesis::ProximityMode::GABRIEL_GRAPH);
    for (uint32_t contour = 0; contour < outline::contours; ++contour) {
        graph->add_topology(outline::mesh_vertices(outline::hidden_ring()), Kinesis::ProximityMode::GABRIEL_GRAPH);
    }

    auto paths = cloud->get_operator_chain()->emplace<PathOperator>(Kinesis::InterpolationMode::CATMULL_ROM, outline::samples_per_segment);
    for (uint32_t contour = 0; contour < outline::contours; ++contour) {
        for (uint32_t span = 0; span < outline::span_count; ++span) {
            const auto path = contour * outline::span_count + span;
            paths->add_path(outline::chords(outline::hidden_ring(), 0.0F), Kinesis::InterpolationMode::CATMULL_ROM, outline::samples_per_segment, outline::control_points);
            paths->get_path(path)->set_path_thickness(outline::curve_width);
            paths->get_path(path)->set_path_color(outline::span_colours[span]);
        }
    }

    auto field = cloud->get_operator_chain()->emplace<GpuFieldOperator>(Kakshya::VertexLayout::for_lines());
    field->bind(Kinesis::FieldTarget::POSITION, OutlineFields::wave);

    auto geometry = vega.NetworkGeometryBuffer(cloud) | Graphics;
    geometry->setup_rendering({ .target_window = window, .topology = Portal::Graphics::PrimitiveTopology::LINE_LIST });
    geometry->add_chain_operator_rendering({ .target_window = window, .topology = Portal::Graphics::PrimitiveTopology::LINE_STRIP, .unit_extents = true });
    geometry->get_render_processor()->set_view_transform(view);
    auto chain_render = geometry->get_chain_render_processor(0);
    chain_render->set_view_transform(view);
    auto mill = chain_render->get_mill_spec();
    mill.width_scale = 1.0F;
    mill.point_scale = 1.0F;
    chain_render->set_mill_spec(mill);

    schedule_metro(outline::analysis_interval, [matrix, frames, paths, graph]() {
        const auto image = frames->get_gpu_texture();
        if (!image) {
            return;
        }
        const auto analysis = matrix->advance(image);
        if (!analysis) {
            return;
        }

        const auto found = vision_contours(analysis->assembly);
        std::vector<Kakshya::LineVertex> mesh_points;
        mesh_points.reserve(outline::contours * outline::ring_points);

        for (uint32_t contour = 0; contour < outline::contours; ++contour) {
            const bool present = contour < found.size() && found[contour].points.size() >= 3;
            const auto ring = present ? outline::ring_of(found[contour]) : outline::hidden_ring();
            for (uint32_t span = 0; span < outline::span_count; ++span) {
                paths->get_path(contour * outline::span_count + span)->set_control_points(outline::chords(ring, outline::chord_spans[span]));
            }
            const auto points = outline::mesh_vertices(ring);
            mesh_points.insert(mesh_points.end(), points.begin(), points.end());
        }
        graph->set_vertices(mesh_points); }, "outline_analysis", Vruta::ProcessingToken::FRAME_ACCURATE);

    window->show();
}
