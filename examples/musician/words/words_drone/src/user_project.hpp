#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    namespace D = Kinesis::Discrete;
    using namespace Nodes::Network;
    using Rewrite = RewriteOperator;

    constexpr size_t modes = 8;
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
    plate->add<ModalDampingOperator>()->set({ .quiet_seconds = 4.0, .loud_seconds = 0.4, .reference_rms = 0.05, .smoothing_seconds = 0.08 });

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
            numbers[modes + j] = i == j ? -0.01 : 0.04 / (1.0 + std::abs(static_cast<double>(i) - static_cast<double>(j)));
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

    static constexpr std::array<double, partials> ratio { 1.0, 2.0, 3.0, 2.756, 5.404, 8.933, 13.344, 18.640, 24.810, 31.860, 39.770, 48.540 };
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
    auto rotors = bank->add<DeriveOperator>(0, std::vector<size_t> {}, D::rotor_bank, D::rotor_bank_state(steps, tops, phases));
    for (size_t i = 0; i < partials; ++i) {
        rotors->map("c" + std::to_string(1 + i), Source([&bank_now, i, rate] {
            return std::cos(D::radians_per_sample(bank_now[0] * ratio[i], rate));
        }));
        rotors->map("c" + std::to_string(1 + partials + i), Source([&bank_now, i, rate] {
            return std::sin(D::radians_per_sample(bank_now[0] * ratio[i], rate));
        }));
        rotors->map("c" + std::to_string(1 + 2 * partials + i), Source([&bank_now, &shown, &age, i] {
            const double breath = 0.5 + 0.5 * std::sin(2.0 * std::numbers::pi * (0.011 * 1.618 * static_cast<double>(i + 1) * age + 0.37 * static_cast<double>(i)));
            const double aim = 0.6 / (1.0 + bank_now[1] * static_cast<double>(i)) * breath;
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

    const auto move = [=](double lit, double widen, double ratio, double seconds, double tone, double tilt, double weight) {
        return Rewrite::Replacement {
            .predecessor = state,
            .weight = weight,
            .successor = [=](const Rewrite::Symbol& s, Rewrite::Environment, const Rewrite::EmitSymbol& emit) {
                const double root = settle(s.parameters[3] * ratio, 70.0, 150.0);
                emit(s);
                emit(Rewrite::Symbol { state, seconds, std::fmod(s.parameters[1] + lit + 8.0, 8.0), std::clamp(s.parameters[2] + widen, 0.8, 3.0), root, settle(root * tone, 110.0, 165.0), tilt });
            }
        };
    };

    words->replace(move(2.0, 0.5, 3.0 / 2.0, 6.0, 3.0, 0.25, 3.0));
    words->replace(move(-3.0, -0.4, 4.0 / 3.0, 9.0, 5.0 / 2.0, 0.8, 2.0));
    words->replace(move(3.0, 0.8, 9.0 / 8.0, 5.0, 4.0, 0.45, 1.0));
    (void)words->grow(3);

    score->add<StepOperator>([words, drive, &bank_now, bank, &age, rate, wait = 0.0, cursor = size_t {}](
                                 const std::shared_ptr<StepOperator>&, std::span<RelationSlot>, uint32_t frames) mutable {
        age += static_cast<double>(frames) / rate;
        bank->set_output_scale(0.1 * (0.6 + 0.4 * std::sin(2.0 * std::numbers::pi * age / 19.0)));
        const auto word = words->active_symbols();
        wait -= static_cast<double>(frames) / rate;
        if (wait > 0.0 || word.empty()) {
            return;
        }
        if (cursor >= word.size()) {
            cursor = 0;
        }
        const auto& symbol = word[cursor++];
        wait += symbol.parameters[0];
        for (size_t i = 0; i < modes; ++i) {
            const double away = static_cast<double>(i) - symbol.parameters[1];
            drive->get_slot(i).level = 0.03 + 0.5 * std::exp(-away * away / (2.0 * symbol.parameters[2] * symbol.parameters[2])) / (1.0 + 0.12 * static_cast<double>(i));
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
    drive->add<StepOperator>([plate](const std::shared_ptr<StepOperator>&, std::span<RelationSlot> slots, uint32_t) {
        for (size_t i = 0; i < modes; ++i) {
            plate->excite_mode(i, slots[modes + i].level);
        }
        plate->set({ .frequency = slots[2 * modes + 1].level });
    });
}
