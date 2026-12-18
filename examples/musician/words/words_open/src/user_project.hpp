#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    using namespace Nodes::Network;
    using Rewrite = RewriteOperator;

    constexpr Rewrite::SymbolId branch = 'B';
    constexpr Rewrite::SymbolId note = 'N';

    auto bell = vega.ModalNetwork(10, 220.0, ModalNetwork::Spectrum::INHARMONIC) | Audio[{ 0, 1 }];
    bell->set({ .scale = 0.12 });
    auto low = vega.ModalNetwork(6, 110.0, ModalNetwork::Spectrum::INHARMONIC) | Audio[{ 0, 1 }];
    low->set({ .scale = 0.16 });

    auto net = vega.RelationNetwork() | Audio[0];
    auto phrase = net->add<Rewrite>(Rewrite::Config {
        .axiom = { Rewrite::Symbol { branch, 4.0, 220.0 } },
        .max_word_length = 512,
        .max_generations = 6 });

    const auto fold = [](double hz) {
        while (hz > 880.0) {
            hz *= 0.5;
        }
        while (hz < 110.0) {
            hz *= 2.0;
        }
        return hz;
    };

    const auto climb = [=](double ratio, double weight) {
        return Rewrite::Replacement {
            .predecessor = branch,
            .predicate = [](const Rewrite::Symbol& s, Rewrite::Environment) { return s.parameters[0] > 0.0; },
            .weight = weight,
            .successor = [=](const Rewrite::Symbol& s, Rewrite::Environment, const Rewrite::EmitSymbol& emit) {
                const double depth = s.parameters[0] - 1.0;
                emit(Rewrite::Symbol { branch, depth, s.parameters[1] });
                emit(Rewrite::Symbol { note, s.parameters[1] });
                emit(Rewrite::Symbol { branch, depth, fold(s.parameters[1] * ratio) });
            }
        };
    };

    phrase->replace(climb(3.0 / 2.0, 3.0));
    phrase->replace(climb(4.0 / 3.0, 2.0));
    phrase->replace(climb(6.0 / 5.0, 1.0));
    phrase->replace(climb(3.0 / 4.0, 2.0));
    phrase->replace(branch, [](const Rewrite::Symbol& s, Rewrite::Environment, const Rewrite::EmitSymbol& emit) {
        emit(Rewrite::Symbol { note, s.parameters[1] });
    });

    (void)phrase->grow(5);

    const auto beat = static_cast<uint64_t>(Config::get_sample_rate() * 0.2);
    net->add<StepOperator>([phrase, bell, low, beat, elapsed = uint64_t {}, cursor = size_t {}](
                               const std::shared_ptr<StepOperator>&, std::span<RelationSlot>, uint32_t frames) mutable {
        const auto word = phrase->active_symbols();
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
        const auto& symbol = word[cursor];
        if (symbol.id == note) {
            bell->set({ .frequency = symbol.parameters[0] * get_uniform_random(0.997, 1.003) });
            bell->excite(0.5);
            if (cursor % 4 == 0) {
                low->set({ .frequency = symbol.parameters[0] * 0.5 });
                low->excite(0.45);
            }
        }
        ++cursor;
    });

    auto& growth = make_persistent<Kriya::EventChain>(get_scheduler(), "growth", Vruta::ProcessingToken::CONDITIONAL);
    growth.then([phrase]() {
              if (phrase->restore_axiom()) {
                  (void)phrase->grow(5);
              }
          },
              12.0)
        .forever()
        .start();
}
