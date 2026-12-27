#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    using namespace Nodes::Network;
    using Rewrite = RewriteOperator;

    constexpr size_t modes = 8;
    constexpr size_t voices = 3;
    /** @brief The letters of the score. */
    constexpr struct {
        Rewrite::SymbolId branch = 'P';
        Rewrite::SymbolId strike = 'S';
        Rewrite::SymbolId rest = '.';
    } letter;

    constexpr std::array<double, modes> tuned { 180.0, 275.0, 410.0, 620.0, 905.0, 1350.0, 2050.0, 3100.0 };
    /** @brief What sets each voice apart. */
    static constexpr struct {
        std::array<double, voices> register_of { 1.0, 0.5, 2.0 };
        std::array<double, voices> pace_of { 0.30, 0.45, 0.75 };
        std::array<double, voices> chance_of { 0.5, 0.45, 0.6 };
        std::array<double, voices> breath_of { 31.0, 47.0, 73.0 };
    } manner;

    const double rate = Config::get_sample_rate();

    struct Plate {
        std::shared_ptr<ModalNetwork> body;
        std::shared_ptr<ResonatorNetwork> box;
    };

    const auto build = [&](const auto& place) {
        auto body = place(vega.ModalNetwork(modes, 98.0, ModalNetwork::Spectrum::INHARMONIC, 3.0));
        for (size_t i = 0; i + 1 < modes; ++i) {
            body->set_mode_coupling(i, i + 1, 0.3);
        }
        body->set_mode_coupling(0, 3, 0.15);
        body->set_mode_coupling(2, 6, 0.1);
        body->template add<ModalDampingOperator>()->set({ .quiet_seconds = 4.0, .loud_seconds = 0.4, .reference_rms = 0.05, .smoothing_seconds = 0.08 });

        auto breath = vega.Sine(0.04, 12.0, 30.0) | Audio[0];
        breath->exclude_output_from_graph();

        auto box = place(vega.ResonatorNetwork(std::vector<double>(tuned.begin(), tuned.end()),
            std::vector<double> { 30.0, 28.0, 26.0, 24.0, 22.0, 20.0, 18.0, 16.0 }));
        box->set_network_exciter(body);
        box->set({ .scale = 0.5, .q = breath });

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
                rule->map("c" + std::to_string(j), Source([body, j] { return body->get_mode(j).amplitude; }));
            }
        }
        body->set({ .scale = 0.05, .detune = law, .coupling_enabled = true });
        return Plate { body, box };
    };

    const std::array<Plate, voices> plates {
        build([](auto n) { return n | Audio[0]; }),
        build([](auto n) { return n | Audio[1]; }),
        build([](auto n) { return n | Audio[{ 0, 1 }]; })
    };

    const auto wrap = [](double at) {
        const double x = std::fmod(std::abs(at - 0.1), 1.6);
        return 0.1 + (x > 0.8 ? 1.6 - x : x);
    };
    const auto fold = [](double hz) {
        while (hz > 330.0) {
            hz *= 0.5;
        }
        while (hz < 82.0) {
            hz *= 2.0;
        }
        return hz;
    };

    auto net = vega.RelationNetwork() | Audio[0];
    auto score = net->add<Rewrite>(Rewrite::Config {
        .axiom = { Rewrite::Symbol { letter.branch, 4.0, 0.38, 110.0 } },
        .max_word_length = 512,
        .max_generations = 6 });

    const auto spread = [=](double by, double ratio, double weight, bool pause) {
        return Rewrite::Replacement {
            .predecessor = letter.branch,
            .predicate = [](const Rewrite::Symbol& s, Rewrite::Environment) { return s.parameters[0] > 0.0; },
            .weight = weight,
            .successor = [=](const Rewrite::Symbol& s, Rewrite::Environment, const Rewrite::EmitSymbol& emit) {
                const double depth = s.parameters[0] - 1.0;
                emit(Rewrite::Symbol { letter.branch, depth, s.parameters[1], s.parameters[2] });
                emit(Rewrite::Symbol { letter.strike, s.parameters[1], 0.3 + 0.13 * s.parameters[0], s.parameters[2] });
                if (pause) {
                    emit(Rewrite::Symbol { letter.rest });
                }
                emit(Rewrite::Symbol { letter.branch, depth, wrap(s.parameters[1] + by), fold(s.parameters[2] * ratio) });
            }
        };
    };

    score->replace(spread(0.18, 3.0 / 2.0, 3.0, false));
    score->replace(spread(-0.31, 4.0 / 3.0, 2.0, false));
    score->replace(spread(0.47, 6.0 / 5.0, 1.5, true));
    score->replace(spread(-0.09, 3.0 / 4.0, 2.0, true));
    score->replace(spread(0.27, 9.0 / 8.0, 1.0, false));
    score->replace(letter.branch, [](const Rewrite::Symbol& s, Rewrite::Environment, const Rewrite::EmitSymbol& emit) {
        emit(Rewrite::Symbol { letter.strike, s.parameters[1], 0.3, s.parameters[2] });
    });

    (void)score->grow(5);

    net->add<StepOperator>([score, plates, tuned, rate, age = 0.0, due = std::array<double, voices> {}, cursor = std::array<size_t, voices> { 0, 9, 21 },
                               now = std::array<double, modes> {}](
                               const std::shared_ptr<StepOperator>&, std::span<RelationSlot>, uint32_t frames) mutable {
        const auto word = score->active_symbols();
        if (word.empty()) {
            return;
        }
        const double step = static_cast<double>(frames) / rate;
        age += step;
        for (size_t v = 0; v < voices; ++v) {
            due[v] += step;
            const double pace = manner.pace_of[v] * (1.0 + 0.3 * std::sin(2.0 * std::numbers::pi * age / manner.breath_of[v] + static_cast<double>(v)));
            if (due[v] < pace) {
                continue;
            }
            due[v] = 0.0;
            if (cursor[v] >= word.size()) {
                cursor[v] = 0;
            }
            const auto& symbol = word[cursor[v]++];
            if (symbol.id != letter.strike || get_uniform_random() > manner.chance_of[v]) {
                continue;
            }
            const double hz = symbol.parameters[2] * manner.register_of[v];
            const double follow = hz / 98.0 * (0.9 + 0.2 * symbol.parameters[0]);
            for (size_t i = 0; i < modes; ++i) {
                now[i] = tuned[i] * follow;
            }
            plates[v].body->set({ .frequency = hz });
            plates[v].box->retune(std::span<const double>(now));
            plates[v].body->excite_at_position(symbol.parameters[0], symbol.parameters[1]);
        }
    });

    auto& growth = make_persistent<Kriya::EventChain>(get_scheduler(), "growth", Vruta::ProcessingToken::CONDITIONAL);
    growth.then([score]() {
              if (score->restore_axiom()) {
                  (void)score->grow(5);
              }
          },
              17.0)
        .forever()
        .start();
}
