#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    using namespace Nodes::Network;
    using Rewrite = RewriteOperator;

    static constexpr std::string_view letters = "aeiou";
    constexpr std::array<std::array<double, 5>, 5> vowels { { { 800.0, 1200.0, 2500.0, 3500.0, 4500.0 },
        { 400.0, 2000.0, 2600.0, 3500.0, 4500.0 },
        { 270.0, 2300.0, 3000.0, 3500.0, 4500.0 },
        { 500.0, 900.0, 2500.0, 3500.0, 4500.0 },
        { 300.0, 800.0, 2300.0, 3500.0, 4500.0 } } };

    auto pulse = vega.Impulse(110.0F, 1.0);
    auto voice = vega.ResonatorNetwork(std::vector<double>(vowels[0].begin(), vowels[0].end()),
                     std::vector<double> { 14.0, 18.0, 24.0, 30.0, 34.0 })
        | Audio[{ 0, 1 }];
    voice->set_exciter(pulse);
    voice->set_resonator_gain(std::array<double, 5> { 1.0, 0.7, 0.45, 0.25, 0.12 });

    auto& aim = make_persistent(vowels[0]);

    auto glide = vega.RelationNetwork() | Audio[0];
    for (size_t i = 0; i < 5; ++i) {
        glide->add_slot({ .name = "formant" + std::to_string(i), .level = vowels[0][i] });
    }
    glide->add<AdvanceOperator>();
    for (size_t i = 0; i < 5; ++i) {
        auto follow = glide->add<DeriveOperator>(i, std::vector<size_t> { i },
            [](std::span<const double> in, std::span<double> c) { return in[0] + c[1] * (c[0] - in[0]); },
            std::vector<double> { vowels[0][i], 0.0004 });
        follow->map("c0", Source([&aim, i] { return aim[i]; }));
    }
    voice->set({ .scale = 25.0, .retune = glide });

    const auto fold = [](double hz) {
        while (hz > 330.0) {
            hz *= 0.5;
        }
        while (hz < 90.0) {
            hz *= 2.0;
        }
        return hz;
    };

    auto net = vega.RelationNetwork() | Audio[0];
    auto score = net->add<Rewrite>(Rewrite::Config {
        .axiom = { Rewrite::Symbol { 'a', 110.0 } },
        .max_word_length = 256,
        .max_generations = 6 });

    constexpr std::array<double, 5> leap { 9.0 / 8.0, 4.0 / 3.0, 3.0 / 4.0, 8.0 / 9.0, 3.0 / 2.0 };
    for (size_t from = 0; from < 5; ++from) {
        for (size_t step = 1; step < 5; ++step) {
            const size_t to = (from + step) % 5;
            score->replace(Rewrite::Replacement {
                .predecessor = static_cast<Rewrite::SymbolId>(letters[from]),
                .weight = step == 1 ? 2.0 : 1.0,
                .successor = [=](const Rewrite::Symbol& s, Rewrite::Environment, const Rewrite::EmitSymbol& emit) {
                    emit(s);
                    emit(Rewrite::Symbol { static_cast<Rewrite::SymbolId>(letters[to]), fold(s.parameters[0] * leap[to]) });
                } });
        }
    }
    (void)score->grow(5);

    const auto beat = static_cast<uint64_t>(Config::get_sample_rate() * 0.45);
    net->add<StepOperator>([score, pulse, &aim, vowels, beat, elapsed = uint64_t {}, cursor = size_t {}](
                               const std::shared_ptr<StepOperator>&, std::span<RelationSlot>, uint32_t frames) mutable {
        const auto word = score->active_symbols();
        if (word.empty()) {
            return;
        }
        elapsed += frames;
        if (elapsed < beat) {
            return;
        }
        elapsed %= beat;
        if (cursor >= word.size()) {
            cursor = 0;
        }
        const auto& symbol = word[cursor++];
        const auto at = letters.find(static_cast<char>(symbol.id));
        if (at == std::string_view::npos) {
            return;
        }
        for (size_t i = 0; i < 5; ++i) {
            aim[i] = vowels[at][i] * get_uniform_random(0.985, 1.015);
        }
        pulse->set_frequency(static_cast<float>(symbol.parameters[0] * get_uniform_random(0.995, 1.005)));
    });

    auto& growth = make_persistent<Kriya::EventChain>(get_scheduler(), "growth", Vruta::ProcessingToken::CONDITIONAL);
    growth.then([score]() {
              if (score->restore_axiom()) {
                  (void)score->grow(5);
              }
          },
              15.0)
        .forever()
        .start();
}
