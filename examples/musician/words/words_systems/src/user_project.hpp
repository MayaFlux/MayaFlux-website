#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    namespace D = Kinesis::Discrete;
    using namespace Nodes::Network;
    using Rewrite = RewriteOperator;

    constexpr size_t bands = 6;
    constexpr Rewrite::SymbolId band = 'G';
    /** @brief What each band does over the piece. */
    static constexpr struct {
        std::array<double, bands> onset { 0.0, 7.0, 11.0, 18.0, 4.0, 14.0 };
        std::array<double, bands> swell { 17.0, 23.0, 13.0, 19.0, 7.0, 11.0 };
        std::array<double, bands> floor_of { 1.0, 1.0, 0.35, 0.35, 0.0, 0.0 };
        std::array<double, bands> follow { 0.02, 0.02, 0.1, 0.1, 0.7, 0.7 };
        std::array<double, bands> output { 1.0, 1.0, 0.05, 0.05, 10.0, 10.0 };
    } course;

    const double rate = Config::get_sample_rate();

    auto& shown = make_persistent(std::array<double, bands> {});
    auto& age = make_persistent(0.0);

    const auto family = [](const auto& place, std::array<double, 2> hz, std::array<double, 2> q, double scale) {
        auto relation = vega.RelationNetwork() | Audio[0];
        relation->add_slot({ .name = "first" });
        relation->add_slot({ .name = "second" });
        auto box = place(vega.ResonatorNetwork(std::vector<double>(hz.begin(), hz.end()), std::vector<double>(q.begin(), q.end())));
        box->set_network_exciter(relation);
        box->set({ .scale = scale });
        return std::pair { relation, box };
    };

    const auto flock = family([](auto n) { return n | Audio[{ 0, 1 }]; }, { 110.0, 165.0 }, { 60.0, 60.0 }, 0.35);
    const auto chaos = family([](auto n) { return n | Audio[0]; }, { 247.0, 370.0 }, { 14.0, 14.0 }, 1.0);
    const auto rustle = family([](auto n) { return n | Audio[1]; }, { 1800.0, 3300.0 }, { 8.0, 8.0 }, 1.0);

    for (size_t k = 0; k < 2; ++k) {
        std::vector<double> omegas;
        for (size_t i = 0; i < 8; ++i) {
            const double spread = 1.0 + 0.03 * (static_cast<double>(i) - 3.5) / 3.5;
            omegas.push_back(D::radians_per_sample((k == 0 ? 110.0 : 165.0) * spread, rate));
        }
        flock.first->add<DeriveOperator>(k, std::vector<size_t> {}, D::kuramoto, D::kuramoto_state(omegas, 0.02))
            ->map("c1", Source([&shown, k] { return 0.02 + 0.5 * shown[k]; }));

        chaos.first->add<DeriveOperator>(k, std::vector<size_t> {}, D::lorenz_attractor, D::lorenz_state(0.003))
            ->map("c3", Source([&shown, &age, k] {
                return 0.0015 + 0.004 * shown[2 + k] + 0.0004 * std::sin(2.0 * std::numbers::pi * age / (9.0 + 4.0 * static_cast<double>(k)));
            }));

        std::vector<double> cells;
        for (size_t i = 0; i < 12; ++i) {
            cells.push_back(get_uniform_random(0.1, 0.9));
        }
        auto lattice = rustle.first->add<DeriveOperator>(k, std::vector<size_t> {}, D::coupled_map_lattice, D::coupled_map_lattice_state(cells, 3.7, 0.3));
        lattice->map("c1", Source([&shown, k] { return 3.5 + 0.49 * shown[4 + k]; }));
        lattice->map("c2", Source([&shown, k] { return 0.15 + 0.5 * shown[4 + k]; }));
    }

    auto net = vega.RelationNetwork() | Audio[0];
    auto score = net->add<Rewrite>(Rewrite::Config {
        .axiom = { Rewrite::Symbol { band, 2.0, 1.0 } },
        .max_word_length = 256,
        .max_generations = 6 });
    score->generator().seed(11);

    for (const auto [by, weight] : std::array<std::pair<size_t, double>, 3> { { { 1, 3.0 }, { 5, 2.0 }, { 3, 1.0 } } }) {
        score->replace(Rewrite::Replacement {
            .predecessor = band,
            .weight = weight,
            .successor = [=](const Rewrite::Symbol& s, Rewrite::Environment, const Rewrite::EmitSymbol& emit) {
                emit(s);
                emit(Rewrite::Symbol { band, std::fmod(s.parameters[0] + static_cast<double>(by), static_cast<double>(bands)), s.parameters[1] * 0.85 });
            } });
    }
    (void)score->grow(5);

    const auto beat = static_cast<uint64_t>(rate * 0.2);
    net->add<StepOperator>([score, flock, chaos, rustle, &shown, &age, rate, beat, elapsed = uint64_t {}, cursor = size_t {},
                               hit = std::array<double, bands> {}, gains = std::array<double, bands> {}](
                               const std::shared_ptr<StepOperator>&, std::span<RelationSlot>, uint32_t frames) mutable {
        age += static_cast<double>(frames) / rate;
        elapsed += frames;
        const auto word = score->active_symbols();
        if (elapsed >= beat && !word.empty()) {
            elapsed %= beat;
            for (size_t b = 0; b < bands; ++b) {
                hit[b] *= 0.82;
            }
            if (cursor >= word.size()) {
                cursor = 0;
            }
            const auto& symbol = word[cursor++];
            const auto at = static_cast<size_t>(symbol.parameters[0]) % bands;
            hit[at] = std::max(hit[at], symbol.parameters[1]);
        }
        for (size_t b = 0; b < bands; ++b) {
            shown[b] += (hit[b] - shown[b]) * course.follow[b];
            const double x = std::clamp((age - course.onset[b]) / 6.0, 0.0, 1.0);
            const double present = x * x * (3.0 - 2.0 * x);
            const double wave = 0.55 + 0.45 * std::sin(2.0 * std::numbers::pi * age / course.swell[b] + static_cast<double>(b));
            gains[b] = course.output[b] * present * wave * (course.floor_of[b] + (1.0 - course.floor_of[b]) * shown[b]);
        }
        flock.second->set_resonator_gain(std::span<const double>(gains.data(), 2));
        chaos.second->set_resonator_gain(std::span<const double>(gains.data() + 2, 2));
        rustle.second->set_resonator_gain(std::span<const double>(gains.data() + 4, 2));
    });

    auto& growth = make_persistent<Kriya::EventChain>(get_scheduler(), "growth", Vruta::ProcessingToken::CONDITIONAL);
    growth.then([score]() {
              if (score->restore_axiom()) {
                  (void)score->grow(5);
              }
          },
              13.0)
        .forever()
        .start();
}
