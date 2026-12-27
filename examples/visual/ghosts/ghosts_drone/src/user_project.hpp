#include "MayaFlux/Kriya/Course.hpp"
#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

namespace {

constexpr size_t modes = 8; ///< modes of the plate, and so readers of the film
/** @brief The modes of the plate and the reader each one has. */
constexpr struct {
    double reference_root = 98.0; ///< the root at which the film plays at its own pace
    double strike = 0.6; ///< how hard a reader that turns round at full light strikes its mode
    double ring_seconds = 0.25; ///< how long a strike takes to die away
    std::array<double, modes> window_of { 2.4, 1.8, 1.35, 1.0, 0.75, 0.56, 0.42, 0.32 };
    std::array<double, modes> pace_of { 0.3, 0.38, 0.48, 0.6, 0.76, 0.95, 1.2, 1.5 };
    std::array<double, modes> place_of { 0.5, 0.15, 0.85, 0.3, 0.7, 0.0, 1.0, 0.55 };
} voicing;

/** @brief How the film is kept and shown. */
constexpr struct {
    double brightness = 2.0; ///< the plate's lit levels run to about a half, and a reader is fully drawn at one
    double plain_seconds = 4.0; ///< seconds of plain film before the readers enter
    double frame_rate = 60.0;
    uint32_t width = 480;
    uint32_t height = 270;
    uint64_t memory_ceiling = 1ULL << 30; ///< the most graphics memory the film may take
} reel;

/// Seconds of film each reader turns round in.

/// Each reader's own speed, before the root scales it.

/// Where each window sits in the film, from the first frame to the last.

/** @brief The film's own reader first, then one reader for each mode of the plate. */
using Readers = std::array<std::shared_ptr<Kriya::Course>, modes + 1>;

/** @brief The film reads through at the root's pace, and each mode's reader turns round in a window of its own. */
Readers make_readers(double duration)
{
    Readers readers;
    readers[0] = Kriya::Course::create(reel.frame_rate, { .in = 0.0, .out = duration, .edge = Kriya::CourseEdge::Loop });
    for (size_t i = 0; i < modes; ++i) {
        readers[i + 1] = Kriya::Course::create(reel.frame_rate,
            { .speed = voicing.pace_of[i], .in = 0.0, .out = voicing.window_of[i], .edge = Kriya::CourseEdge::PingPong });
    }
    return readers;
}

/**
 * @brief The drone of the words card.
 *
 * Its step gives the readers the numbers that light the plate's modes and set its root,
 * and strikes a mode when its reader turns round.
 */
void play_drone(const Readers& readers)
{
    namespace D = Kinesis::Discrete;
    using namespace Nodes::Network;
    using Rewrite = RewriteOperator;

    constexpr size_t partials = 12;
    constexpr Rewrite::SymbolId state = 'W';
    constexpr std::array<double, modes> tuned { 180.0, 275.0, 410.0, 620.0, 905.0, 1350.0, 2050.0, 3100.0 };
    const double rate = Config::get_sample_rate();

    auto plate = vega.ModalNetwork(modes, 98.0, ModalNetwork::Spectrum::INHARMONIC, 3.0) | Audio[{ 0, 1 }];
    for (size_t i = 0; i + 1 < modes; ++i) {
        plate->set_mode_coupling(i, i + 1, 0.3);
    }
    plate->set_mode_coupling(0, 3, 0.15);
    plate->set_mode_coupling(2, 6, 0.1);
    plate->add<ModalDampingOperator>()->set({
        .quiet_seconds = 4.0,
        .loud_seconds = 0.4,
        .reference_rms = 0.05,
        .smoothing_seconds = 0.08,
    });

    auto box = vega.ResonatorNetwork(std::vector<double>(tuned.begin(), tuned.end()),
                   std::vector<double> { 30.0, 28.0, 26.0, 24.0, 22.0, 20.0, 18.0, 16.0 })
        | Audio[{ 0, 1 }];
    box->set_network_exciter(plate);
    box->set({ .scale = 1.2 });

    auto law = vega.RelationNetwork() | Audio[0];
    for (size_t i = 0; i < modes; ++i) {
        law->add_slot({ .name = "bend" + std::to_string(i) });
    }
    for (size_t i = 0; i < modes; ++i) {
        std::vector<double> numbers(2 * modes + 1, 0.0);
        for (size_t j = 0; j < modes; ++j) {
            const double gap = i > j ? i - j : j - i;
            numbers[modes + j] = i == j ? -0.01 : 0.04 / (1.0 + gap);
        }
        auto rule = law->add<DeriveOperator>(i, std::vector<size_t> {},
            [](std::span<const double>, std::span<double> c) {
                double bend = 0.0;
                for (size_t j = 0; j < modes; ++j) {
                    bend += c[modes + j] * c[j];
                }
                c[2 * modes] += 0.0004 * (bend - c[2 * modes]);
                return c[2 * modes];
            },
            numbers);
        for (size_t j = 0; j < modes; ++j) {
            rule->map("c" + std::to_string(j), Source([plate, j] { return plate->get_mode(j).amplitude; }));
        }
    }
    plate->set({ .scale = 0.05, .detune = law, .coupling_enabled = true });

    static constexpr std::array<double, partials> ratio {
        1.0, 2.0, 3.0, 2.756, 5.404, 8.933, 13.344, 18.640, 24.810, 31.860, 39.770, 48.540
    };
    auto& bank_now = make_persistent(std::array<double, 2> { 130.0, 0.45 });
    auto& shown = make_persistent(std::array<double, partials> {});
    auto& age = make_persistent(0.0);

    auto bank = vega.RelationNetwork() | Audio[{ 0, 1 }];
    bank->add_slot({ .name = "bank" });
    std::vector<double> steps;
    std::vector<double> tops;
    std::vector<double> phases;
    for (size_t i = 0; i < partials; ++i) {
        steps.push_back(D::radians_per_sample(130.0 * ratio[i], rate));
        tops.push_back(0.3);
        phases.push_back(get_uniform_random(0.0, 6.2831853));
    }
    auto rotors = bank->add<DeriveOperator>(
        0, std::vector<size_t> {}, D::rotor_bank, D::rotor_bank_state(steps, tops, phases));
    for (size_t i = 0; i < partials; ++i) {
        rotors->map("c" + std::to_string(1 + i), Source([&bank_now, i, rate] {
            return std::cos(D::radians_per_sample(bank_now[0] * ratio[i], rate));
        }));
        rotors->map("c" + std::to_string(1 + partials + i), Source([&bank_now, i, rate] {
            return std::sin(D::radians_per_sample(bank_now[0] * ratio[i], rate));
        }));
        const double nth = i;
        rotors->map("c" + std::to_string(1 + 2 * partials + i), Source([&bank_now, &shown, &age, i, nth] {
            const double cycles = 0.011 * 1.618 * (nth + 1.0) * age + 0.37 * nth;
            const double breath = 0.5 + 0.5 * std::sin(2.0 * std::numbers::pi * cycles);
            const double aim = 0.6 / (1.0 + bank_now[1] * nth) * breath;
            shown[i] += (aim - shown[i]) * 0.15;
            return shown[i];
        }));
    }
    bank->add<CombineOperator>(1);
    bank->set_output_scale(0.1);

    auto drive = vega.RelationNetwork() | Audio[0];
    for (size_t i = 0; i < modes; ++i) {
        drive->add_slot({ .name = "aim" + std::to_string(i) });
    }
    for (size_t i = 0; i < modes; ++i) {
        drive->add_slot({ .name = "lit" + std::to_string(i) });
    }
    drive->add_slot({ .name = "aim_root", .level = 98.0 });
    drive->add_slot({ .name = "root", .level = 98.0 });

    auto score = vega.RelationNetwork() | Audio[0];
    auto words = score->add<Rewrite>(Rewrite::Config {
        .axiom = { Rewrite::Symbol { state, 7.0, 1.0, 1.5, 98.0, 130.0, 0.45 } },
        .max_word_length = 128,
        .max_generations = 5 });
    words->generator().seed(5);

    const auto settle = [](double hz, double low, double high) {
        while (hz > high) {
            hz *= 0.5;
        }
        while (hz < low) {
            hz *= 2.0;
        }
        return hz;
    };

    const auto move = [=](double lit, double widen, double ratio, double seconds,
                          double tone, double tilt, double weight) {
        return Rewrite::Replacement {
            .predecessor = state,
            .weight = weight,
            .successor = [=](const Rewrite::Symbol& s, Rewrite::Environment, const Rewrite::EmitSymbol& emit) {
                const double root = settle(s.parameters[3] * ratio, 70.0, 150.0);
                emit(s);
                const double centre = std::fmod(s.parameters[1] + lit + 8.0, 8.0);
                const double width = std::clamp(s.parameters[2] + widen, 0.8, 3.0);
                emit(Rewrite::Symbol { state, seconds, centre, width, root, settle(root * tone, 110.0, 165.0), tilt });
            }
        };
    };

    words->replace(move(2.0, 0.5, 3.0 / 2.0, 6.0, 3.0, 0.25, 3.0));
    words->replace(move(-3.0, -0.4, 4.0 / 3.0, 9.0, 5.0 / 2.0, 0.8, 2.0));
    words->replace(move(3.0, 0.8, 9.0 / 8.0, 5.0, 4.0, 0.45, 1.0));
    (void)words->grow(3);

    score->add<StepOperator>([words, drive, &bank_now, bank, &age, rate, wait = 0.0, cursor = size_t {}](
                                 const std::shared_ptr<StepOperator>&, std::span<RelationSlot>, uint32_t frames) mutable {
        age += frames / rate;
        bank->set_output_scale(0.1 * (0.6 + 0.4 * std::sin(2.0 * std::numbers::pi * age / 19.0)));
        const auto word = words->active_symbols();
        wait -= frames / rate;
        if (wait > 0.0 || word.empty()) {
            return;
        }
        if (cursor >= word.size()) {
            cursor = 0;
        }
        const auto& symbol = word[cursor++];
        wait += symbol.parameters[0];
        for (size_t i = 0; i < modes; ++i) {
            const double away = i - symbol.parameters[1];
            const double spread = 2.0 * symbol.parameters[2] * symbol.parameters[2];
            drive->get_slot(i).level = 0.03 + 0.5 * std::exp(-away * away / spread) / (1.0 + 0.12 * i);
        }
        drive->get_slot(2 * modes).level = symbol.parameters[3];
        bank_now[0] = symbol.parameters[4];
        bank_now[1] = symbol.parameters[5];
    });

    drive->add<AdvanceOperator>();
    for (size_t i = 0; i < modes; ++i) {
        drive->add<DeriveOperator>(modes + i, std::vector<size_t> { i, modes + i },
            [](std::span<const double> in, std::span<double> c) { return in[1] + c[0] * (in[0] - in[1]); },
            std::vector<double> { 1.0 / (rate * 2.5) });
    }
    drive->add<DeriveOperator>(2 * modes + 1, std::vector<size_t> { 2 * modes, 2 * modes + 1 },
        [](std::span<const double> in, std::span<double> c) { return in[1] + c[0] * (in[0] - in[1]); },
        std::vector<double> { 1.0 / (rate * 4.0) });
    drive->add<StepOperator>([plate, readers, rate, turns = std::array<uint64_t, modes> {},
                                 ringing = std::array<double, modes> {}](
                                 const std::shared_ptr<StepOperator>&, std::span<RelationSlot> slots,
                                 uint32_t frames) mutable {
        const double pace = slots[2 * modes + 1].level / voicing.reference_root;
        readers[0]->speed(pace);
        for (size_t i = 0; i < modes; ++i) {
            const auto& reader = readers[i + 1];
            reader->weight(std::min(1.0, reel.brightness * slots[modes + i].level));
            reader->speed(voicing.pace_of[i] * pace);
            if (reader->crossings() != turns[i]) {
                turns[i] = reader->crossings();
                ringing[i] = voicing.strike * reader->weight();
            }
            ringing[i] *= std::exp(-(frames / (rate * voicing.ring_seconds)));
            plate->excite_mode(i, slots[modes + i].level + ringing[i]);
        }
        plate->set({ .frequency = slots[2 * modes + 1].level });
    });
}

/** @brief The film copied whole onto the graphics card, with every reader drawn where it disagrees with the film. */
void show_film(const auto& window, const auto& video, const Readers& readers)
{
    auto frames = get_associated_buffer(video | Graphics);

    const double duration = video->get_duration_seconds();
    const uint64_t layer_bytes = 4ULL * reel.width * reel.height;
    const uint64_t layers = std::ceil((duration + 1.0) * reel.frame_rate);
    Kakshya::TextureCollectionSpec spec {
        .width = reel.width,
        .height = reel.height,
        .max_bytes = std::min(layers * layer_bytes, reel.memory_ceiling),
    };
    auto whole = std::make_shared<Kakshya::TextureCollection>(spec);
    const double layers_held = spec.max_bytes / layer_bytes;
    const double reach = std::min(layers_held / reel.frame_rate, duration);

    auto builder = create_chimera(
        { .width = reel.width, .height = reel.height, .ring_frames = modes + 1 },
        { .target_window = window, .fragment_shader = "drone.frag" });

    builder.record(Kriya::BufferOperation::capture_to_collection(frames, whole));

    builder.layer().from(whole).speed(0.0).params({ 0.0F, 0.0F, 0.0F, 0.0F });
    for (size_t i = 0; i < modes; ++i) {
        builder.layer().from(whole).speed(0.0).enters_after(reel.plain_seconds).level(0.0);
    }

    builder.every(1.0 / reel.frame_rate, [=](auto& set) {
        const double newest = whole->get_write_head() / reel.frame_rate;
        const double span = std::min(newest, reach);

        set.params(0, glm::vec4(0.0, span * reel.frame_rate, 0.0, 0.0));
        if (span < reel.plain_seconds) {
            set.cut(0, 0.0);
            return;
        }

        readers[0]->range(0.0, span);
        for (size_t i = 0; i < modes; ++i) {
            const double in = voicing.place_of[i] * (span - voicing.window_of[i]);
            readers[i + 1]->range(in, in + voicing.window_of[i]);
        }
        for (size_t i = 0; i < readers.size(); ++i) {
            if (const auto step = readers[i]->advance()) {
                set.cut(i, std::max(newest - step->time, 2.0 / reel.frame_rate));
            }
            set.level(i, readers[i]->weight());
        }
    });

    store(builder.start());
}

}

/** @brief One grown word lights the readers of a film, and the readers strike the plate the same word rings. */
void compose()
{
    auto window = create_window({ "Two ways at once", 1280, 720 });
    auto [video, sound] = choose_video({ .target_width = reel.width, .target_height = reel.height });
    if (!video) {
        return;
    }

    const auto readers = make_readers(video->get_duration_seconds());
    play_drone(readers);
    show_film(window, video, readers);
    window->show();
}
