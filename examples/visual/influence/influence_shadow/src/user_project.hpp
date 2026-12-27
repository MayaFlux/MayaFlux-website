#pragma once

#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

/** The handles of the piece. */
/** @brief How readily the cloud agrees. */
constexpr struct {
    /** The cloud keeps a slow time of its own, the same on every machine. */
    float tempo = 0.23F;
    /** How many samples in a row the noise must stay above zero to call a gust. */
    size_t agreement = 16;
    /** The least time, on the cloud's clock, between one gust and the next. */
    float patience = 3.0F;
} temper;

/** @brief The wall and the two places light comes from. */
constexpr struct {
    /** The wall, the two places from which a picture is whole, and the grain of the pictures. */
    glm::vec2 wall { 10.667F, 6.0F };
    glm::vec3 first { -3.2F, 4.7F, 6.0F };
    glm::vec3 second { 3.2F, 4.7F, 6.0F };
} stage;

/** @brief The picture the cloud is cut to and the scraps it is made of. */
constexpr struct {
    float height = 3.9F;
    float foot = -2.5F;
    float aside = 2.5F;
    int rows = 92;
    float cell = height / rows;
    uint32_t rim = 6;
    /** A scrap only one picture wants lies close to its place, so its other shadow misses the wall. */
    float alone = 0.26F;
} cutout;

using Chance = Kinesis::Stochastic::Stochastic;
using Rows = std::vector<std::vector<float>>;

/** One scrap: where it belongs, how it has been disturbed, and its torn outline. */
struct Scrap {
    glm::vec3 home;
    glm::vec3 offset { 0.0F };
    glm::vec3 velocity { 0.0F };
    glm::vec3 axis;
    float angle = 0.0F;
    float spin = 0.0F;
    float phase;
    float rate;
    std::array<glm::vec3, cutout.rim> shape;
    std::array<glm::vec2, cutout.rim> uv;
};

/** The pointer in the window, and how far it has moved since the cloud last felt it. */
struct Hand {
    glm::vec2 at { 2.0F };
    glm::vec2 moved { 0.0F };
};

/** One ear of the cloud: what its side and its function are doing, and the gusts it has called. */
struct Ear {
    std::atomic<float> stir { 0.0F };
    std::atomic<float> centre { 1000.0F };
    std::atomic<float> focus { 9.0F };
    std::atomic<uint32_t> gusts { 0 };
    uint32_t answered = 0;
};

/** A figure drawn over a square from -1 to 1, for a picture that has no file. */
using Figure = std::function<bool(glm::vec2)>;

/**
 * Where a picture wants shadow: for each row, places along the wall. What is bright in a
 * picture is what the cloud blocks, and error diffusion turns its tones into yes and no.
 */
Rows ink_of(const std::string& path, const Figure& figure, float centre)
{
    const auto image = IO::ImageReader::load(path);
    const int columns = image ? cutout.rows * image->width / image->height : cutout.rows;

    std::vector<float> want(columns * cutout.rows);
    for (int i = 0; i < columns * cutout.rows; ++i) {
        const float x = (i % columns + 0.5F) / columns;
        const float y = (i / columns + 0.5F) / cutout.rows;
        if (!image) {
            want[i] = figure({ 2.0F * x - 1.0F, 1.0F - 2.0F * y }) ? 1.0F : 0.0F;
            continue;
        }
        const auto& bytes = std::get<std::vector<uint8_t>>(image->pixels);
        const size_t row = y * image->height;
        const size_t column = x * image->width;
        const size_t at = 4 * (row * image->width + column);
        const glm::vec3 colour(bytes[at], bytes[at + 1], bytes[at + 2]);
        const float luma = glm::dot(colour, glm::vec3(0.299F, 0.587F, 0.114F)) / 255.0F;
        want[i] = glm::smoothstep(0.3F, 0.9F, luma);
    }

    Rows ink(cutout.rows);
    const auto carry = [&](int x, int y, float error) {
        if (x >= 0 && x < columns && y < cutout.rows) {
            want[y * columns + x] += error;
        }
    };
    for (int y = 0; y < cutout.rows; ++y) {
        for (int x = 0; x < columns; ++x) {
            const float value = want[y * columns + x];
            const bool dark = value > 0.5F;
            const float error = (value - (dark ? 1.0F : 0.0F)) / 16.0F;
            carry(x + 1, y, 7.0F * error);
            carry(x - 1, y + 1, 3.0F * error);
            carry(x, y + 1, 5.0F * error);
            carry(x + 1, y + 1, error);
            if (dark) {
                ink[y].push_back(centre + (x + 0.5F - 0.5F * columns) * cutout.cell);
            }
        }
    }
    return ink;
}

bool spiral(glm::vec2 at)
{
    const float out = glm::length(at);
    return out < 0.95F && std::sin(11.0F * out - 3.0F * std::atan2(at.y, at.x)) > 0.1F;
}

bool flower(glm::vec2 at)
{
    const float out = glm::length(at);
    return out > 0.2F && out < 0.66F + 0.28F * std::cos(7.0F * std::atan2(at.y, at.x));
}

/** A colour worth cutting out: a place on the plate that is not its black ground. */
glm::vec2 patch_of(const ImageData& plate, Chance& chance)
{
    const auto& bytes = std::get<std::vector<uint8_t>>(plate.pixels);
    glm::vec2 uv(0.5F);
    for (int attempt = 0; attempt < 20; ++attempt) {
        uv = { chance(0.05, 0.95), chance(0.05, 0.95) };
        const size_t x = uv.x * plate.width;
        const size_t y = uv.y * plate.height;
        const size_t at = 4 * (y * plate.width + x);
        if (bytes[at] + bytes[at + 1] + bytes[at + 2] > 300) {
            break;
        }
    }
    return uv;
}

/** A direction from anywhere. */
glm::vec3 any(Chance& chance)
{
    return Kinesis::Stochastic::square_to_sphere({ chance.unit(), chance.unit() });
}

/** One torn scrap on the line from a place to a spot on the wall, a share of the way along. */
Scrap cut(const glm::vec3& from, const glm::vec2& spot, float share, const glm::vec2& patch,
    Chance& chance)
{
    Scrap scrap;
    scrap.axis = any(chance);
    scrap.phase = chance(0.0, 6.28);
    scrap.rate = chance(0.8, 2.4);

    const glm::vec2 lean { chance(-1.0, 1.0), chance(-1.0, 1.0) };
    const glm::quat spun = glm::angleAxis<float>(chance(0.0, 6.28), glm::vec3(0.0F, 0.0F, 1.0F));
    const auto outline = Kinesis::generate_ellipse(glm::vec3(0.0F), 1.5F * cutout.cell, 0.7F * cutout.cell, cutout.rim);

    scrap.home = from + share * (glm::vec3(spot, 0.0F) - from);
    for (uint32_t k = 0; k < cutout.rim; ++k) {
        const float torn = chance(0.5, 0.9);
        const glm::vec2 offset(spun * outline[k] * torn);
        const float along = share * (1.0F + glm::dot(offset, lean) / from.z);
        scrap.shape[k] = from + along * (glm::vec3(spot + offset, 0.0F) - from) - scrap.home;
        scrap.uv[k] = patch + offset * 0.25F;
    }
    return scrap;
}

/**
 * One cloud that holds two pictures. A scrap lies where the line from the first place to a
 * spot of one picture crosses the line from the second place to a spot of the other, which
 * the two places being level makes certain for spots in the same row.
 */
std::vector<Scrap> cloud_of(Rows one, Rows other, Chance& chance)
{
    const std::string picture = "data/scraps.jpg";
    const auto plate = IO::ImageReader::load(picture);
    const float apart = stage.second.x - stage.first.x;

    std::vector<Scrap> cloud;
    for (int row = 0; row < cutout.rows; ++row) {
        const float y = cutout.foot + cutout.height - (row + 0.5F) * cutout.cell;
        auto& a = one[row];
        auto& b = other[row];
        chance.shuffle(std::span(a));
        chance.shuffle(std::span(b));

        for (size_t i = 0; i < std::max(a.size(), b.size()); ++i) {
            const glm::vec2 patch = patch_of(*plate, chance);
            if (a.empty()) {
                cloud.push_back(cut(stage.second, { b[i], y }, cutout.alone, patch, chance));
                continue;
            }
            const float xa = a[i % a.size()];
            const float share = b.empty() ? cutout.alone : apart / (apart + xa - b[i % b.size()]);
            cloud.push_back(cut(stage.first, { xa, y }, share, patch, chance));
        }
    }
    return cloud;
}

/** The pointer passing through the cloud carries with it the scraps it passes over. */
void stir(std::vector<Scrap>& cloud, const Kinesis::ViewTransform& eye, float aspect, Hand& hand,
    Chance& chance)
{
    constexpr float reach = 0.24F;
    constexpr float push = 11.0F;

    const float travel = glm::length(hand.moved);
    if (travel < 1.0e-4F) {
        return;
    }
    const glm::mat4 seen = eye.projection * eye.view;
    const glm::mat4 placed = glm::inverse(eye.view);
    const glm::vec3 right(placed[0]);
    const glm::vec3 up(placed[1]);
    const glm::vec3 ahead(-placed[2]);
    const glm::vec2 across
        = hand.moved / glm::vec2(eye.projection[0][0], eye.projection[1][1]);

    for (Scrap& scrap : cloud) {
        const glm::vec4 clip = seen * glm::vec4(scrap.home + scrap.offset, 1.0F);
        const glm::vec2 gap = (glm::vec2(clip) / clip.w - hand.at) * glm::vec2(aspect, 1.0F);
        const float near = 1.0F - glm::length(gap) / reach;
        if (near <= 0.0F) {
            continue;
        }
        const glm::vec3 swept = clip.w * (right * across.x + up * across.y);
        const float depth = chance(-1.0, 1.0);
        const float twist = chance(-1.0, 1.0);
        scrap.velocity += near * push * (swept + ahead * depth * glm::length(swept));
        scrap.spin += near * twist * travel * 160.0F;
    }
}

/** Every scrap flies, and more so away from the place the gust comes from. */
void burst(std::vector<Scrap>& cloud, const glm::vec3& from, Chance& chance)
{
    for (Scrap& scrap : cloud) {
        const float force = chance(0.8, 3.2);
        const float twist = chance(-14.0, 14.0);
        const glm::vec3 away_from = glm::normalize(scrap.home + scrap.offset - from);
        scrap.velocity += force * (0.7F * away_from + any(chance));
        scrap.spin += twist;
    }
}

/** Every scrap is drawn home, overshoots a little and comes to rest. */
void settle(std::vector<Scrap>& cloud, float dt)
{
    for (Scrap& scrap : cloud) {
        scrap.velocity -= scrap.offset * 4.0F * dt;
        scrap.velocity *= std::exp(-1.7F * dt);
        scrap.offset += scrap.velocity * dt;
        scrap.spin -= scrap.angle * 3.0F * dt;
        scrap.spin *= std::exp(-1.4F * dt);
        scrap.angle += scrap.spin * dt;
    }
}

/** The corners of the cloud as it is now, each scrap turned and trembling. */
std::vector<MeshVertex> corners_of(const std::vector<Scrap>& cloud, float time)
{
    std::vector<MeshVertex> vertices;
    vertices.reserve(cloud.size() * cutout.rim);
    for (const Scrap& scrap : cloud) {
        const float tremble = 0.28F * std::sin(time * scrap.rate + scrap.phase);
        const glm::quat turn = glm::angleAxis(scrap.angle + tremble, scrap.axis);
        const glm::vec3 face = glm::normalize(
            glm::cross(scrap.shape[1] - scrap.shape[0], scrap.shape[2] - scrap.shape[0]));
        const glm::vec3 normal = turn * (face.z < 0.0F ? -face : face);
        for (uint32_t k = 0; k < cutout.rim; ++k) {
            vertices.push_back({
                .position = scrap.home + scrap.offset + turn * scrap.shape[k],
                .uv = scrap.uv[k],
                .normal = normal,
            });
        }
    }
    return vertices;
}

/** Each scrap is one polygon; the mesh cuts it into triangles itself. */
FaceList faces_of(size_t scraps)
{
    FaceList faces;
    faces.sizes.assign(scraps, cutout.rim);
    faces.corners.resize(scraps * cutout.rim);
    std::iota(faces.corners.begin(), faces.corners.end(), 0U);
    return faces;
}

/** Sets a resonant band in place, without disturbing what is ringing in it. */
void tune(const std::shared_ptr<IIR>& band, double centre, double focus)
{
    std::vector<double> a;
    std::vector<double> b;
    Kinesis::Discrete::biquad_bandpass(centre, focus, Config::get_sample_rate(), a, b);
    std::ranges::copy(a | std::views::drop(1), band->edit_feedback_coefs().begin());
    std::ranges::copy(b, band->edit_feedforward_coefs().begin());
}

/**
 * Noise on a buffer of its own, through three stages. Logic listens for the noise staying
 * above zero long enough to call a gust. Logic lets flecks of it through, as thickly as this
 * side of the cloud is disturbed. A resonant band, tuned by this side's function, rings them.
 */
void hear(Ear& ear, uint32_t channel)
{

    auto noise = vega.Random(Kinesis::Stochastic::Algorithm::UNIFORM);
    noise->set_range(-1.0, 1.0);
    auto voice = vega.NodeBuffer(channel, 512, noise) | Audio[channel];

    std::shared_ptr<Logic> run = vega.Logic(
        [](std::span<bool> heard) { return std::ranges::all_of(heard, std::identity {}); },
        temper.agreement);
    run->set_threshold(0.0);
    run->on_change_to(true, [&ear](auto&) { ++ear.gusts; });
    auto listen = create_processor<LogicProcessor>(voice, run);
    listen->set_modulation_function([](double, double sample) { return sample; });

    std::shared_ptr<Logic> flecks = vega.Logic(
        [&ear](double sample) { return std::abs(sample) > 0.5 * (1.0 - ear.stir); });
    auto sieve = create_processor<LogicProcessor>(voice, flecks);
    sieve->set_modulation_type(LogicProcessor::ModulationType::ZERO_ON_FALSE);

    std::vector<double> a;
    std::vector<double> b;
    Kinesis::Discrete::biquad_bandpass(ear.centre, ear.focus, Config::get_sample_rate(), a, b);
    std::shared_ptr<IIR> band = vega.IIR(a, b);
    band->set_gain(4.0);
    create_processor<FilterProcessor>(voice, band);

    schedule_metro(
        0.02, [&ear, band] { tune(band, ear.centre, ear.focus); },
        "tune" + std::to_string(channel));
}

/** How far into a visit away from its place a function is, every so often. */
float away(float t, float from)
{
    constexpr float period = 24.0F;
    constexpr float stay = 7.0F;
    const float u = std::fmod(t, period) - from;
    const float s = u > 0.0F && u < stay ? std::sin(glm::pi<float>() * u / stay) : 0.0F;
    return s * s;
}

/** A function that casts, lighting whatever the list is bound to. */
std::shared_ptr<Nexus::Emitter> function_at(const glm::vec3& at, const glm::vec3& colour,
    Nexus::InfluenceList& lights)
{
    auto function = make_persistent_shared<Nexus::Emitter>();
    function->set(Nexus::PlacementControls { .position = at });
    function->set(Nexus::EmitterControls {
        .intensity = 2.7F,
        .radius = 30.0F,
        .color = colour,
        .attenuation = glm::vec3(1.0F, 0.0F, 0.0F),
    });
    function->set_influence<Nexus::InfluenceBlock>(Nexus::InfluenceBlock::from, lights.target());
    return function;
}

/** What a place sees of the wall, the image lying exactly over it. */
Kinesis::ViewTransform looking_from(const glm::vec3& at)
{
    const Kinesis::Frustum frustum {
        .window = { .min = (-stage.wall - glm::vec2(at)) / at.z, .max = (stage.wall - glm::vec2(at)) / at.z },
        .near = 0.1,
        .far = 20.0,
    };
    const glm::mat4 placed = glm::translate(glm::mat4(1.0F), at);
    return Kinesis::view_from_frustum(placed, frustum, stage.wall.x / stage.wall.y);
}

void compose()
{
    constexpr uint32_t width = 1280;
    constexpr uint32_t height = 720;

    auto window = create_window({ "Influence", width, height });

    auto& loom = Portal::Graphics::get_texture_manager();
    auto warm_shade = loom.create_image_target(
        { .width = 2400, .height = 1350, .depth = true, .continuous = true });
    auto cool_shade = loom.create_image_target(
        { .width = 2400, .height = 1350, .depth = true, .continuous = true });

    auto haze = loom.create_image_target({ .width = 640, .height = 360, .continuous = true });
    const auto slab = Kinesis::generate_box({ 0.0F, 0.0F, -0.01F }, { stage.wall, 0.01F });

    auto murk = vega.mint(StructureConfig::Object {
        .mesh = slab,
        .render = {
            .target_images = { haze },
            .vertex_shader = "wall.vert.spv",
            .fragment_shader = "haze.frag.spv",
            .additional_textures = {
                { .name = "warm_shade", .target = warm_shade },
                { .name = "cool_shade", .target = cool_shade },
            },
        },
    });
    auto screen = vega.mint(StructureConfig::Object {
        .mesh = slab,
        .render = {
            .target_window = window,
            .vertex_shader = "wall.vert.spv",
            .fragment_shader = "wall.frag.spv",
            .additional_textures = {
                { .name = "warm_shade", .target = warm_shade },
                { .name = "cool_shade", .target = cool_shade },
                { .name = "haze", .target = haze },
            },
        },
    });

    auto& chance = make_persistent<Chance>(Kinesis::Stochastic::Algorithm::UNIFORM, 11);
    auto& cloud = make_persistent(cloud_of(ink_of("data/first.png", spiral, cutout.aside),
        ink_of("data/second.png", flower, -cutout.aside), chance));

    IO::ImageDecodeOptions photograph;
    photograph.encoding = IO::ColorEncoding::Srgb;
    auto scraps = vega.mint(StructureConfig::Object {
        .mesh = MeshData::from_vertices(corners_of(cloud, 0.0F), faces_of(cloud.size())),
        .textures = { IO::ImageReader::load_texture("data/scraps.jpg", photograph) },
        .render = { .target_window = window, .fragment_shader = "scrap.frag.spv" },
    });

    auto on_wall = screen->get_render_processor();
    auto caster = scraps->get_render_processor();

    auto& lights = make_persistent(Nexus::InfluenceList(2));
    lights.bind(on_wall);
    lights.bind(murk->get_render_processor());
    lights.bind(caster);

    auto warm = function_at(stage.first, { 1.0F, 0.66F, 0.38F }, lights);
    auto cool = function_at(stage.second, { 0.4F, 0.68F, 1.0F }, lights);
    auto fabric = store(create_fabric("influence"));
    fabric->wire(warm).finalise();
    fabric->wire(cool).finalise();
    fabric->commit_every(1.0 / 60.0, Vruta::ProcessingToken::FRAME_ACCURATE);

    auto& eye = make_persistent(bind_fly_preset(window, {
        .initial_eye = glm::vec3(2.2F, -0.2F, 10.8F),
        .initial_target = glm::vec3(0.0F, 0.45F, 0.0F),
        .fov_radians = glm::radians(40.0F),
        .move_speed = 2.0F,
    }));

    auto& warm_at = make_persistent(stage.first);
    auto& cool_at = make_persistent(stage.second);
    const auto cast_from = [&](const auto& shade, const glm::vec3& from) {
        caster->add_target_image(shade, scraps);
        caster->set_destination_shader(shade, "cast.frag.spv");
        caster->set_destination_view({
            .target = shade,
            .source = [&from](glm::uvec2) { return looking_from(from); },
            .cull = Portal::Graphics::CullMode::NONE,
        });
    };
    cast_from(warm_shade, warm_at);
    cast_from(cool_shade, cool_at);
    murk->get_render_processor()->set_view_cell(eye.first);
    murk->get_render_processor()->set_cull_mode(Portal::Graphics::CullMode::NONE);
    on_wall->set_cull_mode(Portal::Graphics::CullMode::NONE);
    caster->set_cull_mode(Portal::Graphics::CullMode::NONE);

    auto& hand = make_persistent<Hand>();
    auto& held = make_persistent(0);
    auto& near = make_persistent(0.0F);
    on_mouse_move(window, [&](double x, double y) {
        const glm::vec2 now(2.0 * x / width - 1.0, 1.0 - 2.0 * y / height);
        const glm::vec2 moved = now - hand.at;
        hand.moved += glm::length(moved) < 0.4F ? moved : glm::vec2(0.0F);
        hand.at = now;
    });
    on_key_pressed(window, IO::Keys::N1, [&] { held = 1; });
    on_key_pressed(window, IO::Keys::N2, [&] { held = 2; });
    on_key_pressed(window, IO::Keys::N0, [&] { held = 0; });
    on_key_pressed(window, IO::Keys::Up, [&] { near = std::min(near + 0.4F, 2.0F); });
    on_key_pressed(window, IO::Keys::Down, [&] { near = std::max(near - 0.4F, -2.4F); });
    on_key_pressed(window, IO::Keys::Space, [&] { burst(cloud, { 0.0F, 1.0F, 6.0F }, chance); });

    auto& ears = make_persistent<std::array<Ear, 2>>();
    hear(ears[0], 0);
    hear(ears[1], 1);

    auto& last = make_persistent(std::chrono::steady_clock::now());
    auto& clock = make_persistent(0.0F);
    auto& since = make_persistent(0.0F);
    auto& gusted = make_persistent(false);
    schedule_metro(1.0 / 60.0, [&, scraps, warm, cool] {
        const auto now = std::chrono::steady_clock::now();
        const float passed
            = temper.tempo * std::min(0.25F, std::chrono::duration<float>(now - last).count());
        last = now;
        clock += passed;
        since += passed;

        std::array<bool, 2> called {};
        for (size_t side = 0; side < 2; ++side) {
            const uint32_t gusts = ears[side].gusts;
            called[side] = std::exchange(ears[side].answered, gusts) != gusts;
        }
        const bool overdue = !gusted && clock > 1.0F;
        if (overdue || ((called[0] || called[1]) && since > temper.patience)) {
            const size_t side = called[0] == called[1] ? chance.index(2) : (called[0] ? 0 : 1);
            gusted = true;
            burst(cloud, side == 0 ? warm_at : cool_at, chance);
            since = 0.0F;
        }

        const auto [placement, frustum] = eye.first->read();
        const float aspect = 1.0F * width / height;
        if (held == 0) {
            const auto seen = Kinesis::view_from_frustum(placement, frustum, aspect);
            stir(cloud, seen, aspect, hand, chance);
        }
        hand.moved = glm::vec2(0.0F);
        settle(cloud, passed);
        scraps->get_node()->set_mesh_vertices(corners_of(cloud, clock));

        std::array<float, 2> motion {};
        for (const Scrap& scrap : cloud) {
            motion[scrap.home.x < 0.0F ? 0 : 1] += glm::length(scrap.velocity);
        }
        for (size_t side = 0; side < 2; ++side) {
            ears[side].stir = std::min(0.35F, 0.0007F + 0.22F * motion[side] / cloud.size());
        }

        const std::array<std::pair<glm::vec3, glm::vec3>, 2> strayed {
            { { warm_at, stage.first }, { cool_at, stage.second } }
        };
        for (size_t side = 0; side < 2; ++side) {
            const auto& [at, place] = strayed[side];
            const float away_by = std::min(1.0F, glm::distance(at, place) / 3.0F);
            const float base = side == 0 ? 900.0F : 2100.0F;
            ears[side].centre = base * std::exp2(0.45F * (at.y - place.y));
            ears[side].focus = glm::mix(11.0F, 1.6F, away_by);
        }

        const glm::vec3 carried(6.4F * hand.at.x, 4.7F + 1.7F * hand.at.y, stage.first.z + near);
        const glm::vec3 warm_aim = held == 1
            ? carried
            : stage.first + away(clock, 8.0F) * glm::vec3(3.2F, -2.2F, -1.2F);
        const glm::vec3 cool_aim = held == 2
            ? carried
            : stage.second + away(clock, 16.0F) * glm::vec3(-3.2F, -2.2F, -1.2F);
        const float follow = 1.0F - std::pow(0.88F, 60.0F * passed);
        warm_at = glm::mix(warm_at, warm_aim, follow);
        cool_at = glm::mix(cool_at, cool_aim, follow);
        warm->set(Nexus::PlacementControls { .position = warm_at });
        cool->set(Nexus::PlacementControls { .position = cool_at });
    },
        "influence", Vruta::ProcessingToken::FRAME_ACCURATE);

    window->show();
}
