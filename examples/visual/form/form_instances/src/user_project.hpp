#pragma once

#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/Buffers/Textures/LayerTable.hpp"

/** A wall of cards. Every card shows its own picture, and the graphics card decides when each one turns and what it turns to. */

void settings()
{
}

// The wall

constexpr int columns = 26;
constexpr int rows = 13;
constexpr glm::vec2 spacing { 1.55F, 1.95F }; ///< from one card to the next, across and up
constexpr glm::vec2 card_size { 1.44F, 2.0F }; ///< swarm.vert's flat form is half as wide, CARD_HALF_WIDTH
constexpr glm::uvec2 card_cells { 20, 28 }; ///< cuts across and up, so a card can bend
constexpr uint32_t picture_size = 1024; ///< the largest side a picture keeps in the table

// The cues and the hand

constexpr glm::vec2 wall_reach { 25.0F, 14.1F }; ///< half the wall the camera sees, across and up, for the mouse
constexpr float hand_ease = 0.06F; ///< how much of the way the hand moves toward its target each frame
const std::vector<glm::vec2> hand_places { { -14, 6 }, { -4, -8 }, { 9, 5 }, { 15, -6 }, { 2, 9 }, { -10, -4 } };
const std::vector<double> hand_gaps { 5.0, 3.5, 6.0 }; ///< seconds between the hand's moves
const std::vector<glm::vec2> cue_places { { -18, -12 }, { 18, 12 }, { 0, 0 }, { -18, 12 }, { 18, -12 }, { 0, -12 } };
constexpr double first_cue_gap = 7.0; ///< seconds between the first cues
constexpr double last_cue_gap = 3.0; ///< and between the cues a minute later
constexpr double gaps_close_over = 60.0;

constexpr float camera_distance = 34.0F;
constexpr float frame = 1.0F / 60.0F;

/** What the graphics card is told each frame. It must match the push block of swarm.vert. */
struct Swarm {
    glm::vec4 where { 0.0F }; ///< where the last cue began
    float time { 0.0F };
    float since { 0.0F }; ///< seconds since the last cue
    float epoch { 0.0F }; ///< how many cues there have been
    float images { 0.0F }; ///< how many pictures the table holds
    glm::vec4 hand { 0.0F }; ///< where the hand is, and in z how present it is
};

/** The few numbers that change: what the card is told, and where the hand is heading. */
struct Cue {
    Swarm sent;
    glm::vec2 target { 0.0F };
};

/** A cue starts at a place. Every card it reaches turns once and comes back with another picture. */
void fire(Cue& cue, glm::vec2 place)
{
    cue.sent.where = glm::vec4(place, 0.0F, 0.0F);
    cue.sent.epoch += 1.0F;
    cue.sent.since = 0.0F;
}

/** Every picture in a folder, in one table. */
std::shared_ptr<Buffers::LayerTable> load_pictures(const std::string& folder)
{
    std::vector<std::string> files;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        files.push_back(entry.path().string());
    }
    std::sort(files.begin(), files.end());

    IO::ImageDecodeOptions photograph; // four channels by default
    photograph.encoding = IO::ColorEncoding::Srgb; // how a photograph or a scan is stored
    std::vector<Buffers::LayerTable::Entry> entries;
    for (const auto& file : files) {
        if (auto image = IO::ImageReader::load_texture(file, photograph)) {
            entries.push_back({ { image }, {} });
        }
    }
    auto table = Buffers::LayerTable::create(entries, picture_size);
    for (const auto& entry : entries) {
        Portal::Graphics::get_texture_manager().release_image(entry.first.front());
    }
    return table;
}

void compose()
{
    auto window = create_window({ "Swarm", 1920, 1080 });
    window->show();

    auto table = load_pictures("data/textures");
    if (!table) {
        return;
    }

    auto card = vega.MeshWriterNode();
    card->set_mesh(Kinesis::generate_parametric_surface(
        [](float u, float v) { return glm::vec3(card_size.x * (u - 0.5F), card_size.y * (v - 0.5F), 0.0F); }, card_cells.x, card_cells.y));

    auto cards = vega.InstanceNetwork() | Graphics;
    for (int row = 0; row < rows; ++row) {
        for (int column = 0; column < columns; ++column) {
            const auto index = cards->add_slot("card", card);
            cards->get_slot(index).transform = glm::translate(glm::mat4(1.0F),
                { spacing.x * (column - 0.5F * columns), spacing.y * (row - 0.5F * rows), 0.0F });
        }
    }

    auto buffer = vega.InstanceNetworkBuffer(cards) | Graphics;
    buffer->set_layer_table(table); // before setup_rendering, so the cards draw from it
    buffer->setup_rendering({ .target_window = window, .vertex_shader = "swarm.vert.spv" });

    auto cue = std::make_shared<Cue>();
    cue->sent.images = table->entry_count();

    auto renderer = buffer->get_render_processor();
    renderer->set_push_constant_size<Swarm>();
    schedule_metro(frame, [cue, renderer] {
        auto& sent = cue->sent;
        sent.time += frame;
        sent.since += frame;
        sent.hand += glm::vec4(hand_ease * (cue->target - glm::vec2(sent.hand)), hand_ease * (1.0F - sent.hand.z), 0.0F);
        renderer->set_push_constant_data(sent); }, "clock", Vruta::ProcessingToken::FRAME_ACCURATE);

    on_mouse_move(window, [cue, window](double x, double y) {
        const float width = window->get_state().current_width;
        const float height = window->get_state().current_height;
        const float across = 2.0F * x / width - 1.0F;
        const float up = 1.0F - 2.0F * y / height;
        cue->target = wall_reach * glm::vec2(across, up); }, "hand");

    on_key_pressed(window, IO::Keys::Space, [cue] { fire(*cue, glm::vec2(cue->sent.hand)); }, "fire");

    schedule_pattern(Kriya::recurring(hand_places), [cue](const glm::vec2& place) { cue->target = place; },
        hand_gaps, "hand_score", Vruta::ProcessingToken::FRAME_ACCURATE);

    schedule_pattern(Kriya::recurring(cue_places), [cue](const glm::vec2& place) { fire(*cue, place); },
        Kinesis::TimeMaps::exponential(first_cue_gap, last_cue_gap, gaps_close_over), "cue", Vruta::ProcessingToken::FRAME_ACCURATE);

    renderer->set_view_transform(Kinesis::look_at_perspective({ 0.0F, 0.0F, camera_distance }, { 0.0F, 0.0F, 0.0F }, glm::radians(45.0F), 16.0F / 9.0F, 0.1F, 200.0F));
}
