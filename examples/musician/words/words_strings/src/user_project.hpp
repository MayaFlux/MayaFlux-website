#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

void compose()
{
    using namespace Nodes::Network;
    using Rewrite = RewriteOperator;

    constexpr size_t count = 5;
    constexpr std::array<double, count> tuning { 98.0, 130.67, 147.0, 196.0, 245.0 };

    std::array<std::shared_ptr<WaveguideNetwork>, count> strings;
    for (size_t i = 0; i < count; ++i) {
        strings[i] = vega.WaveguideNetwork(WaveguideNetwork::WaveguideType::STRING, tuning[i]) | Audio[{ 0, 1 }];
        strings[i]->set_output_scale(0.6);
    }

    const auto kin = [](double a, double b) {
        const std::array<std::pair<double, double>, 5> simple { { { 2, 1 }, { 3, 2 }, { 4, 3 }, { 5, 4 }, { 5, 2 } } };
        const double ratio = std::max(a, b) / std::min(a, b);
        double best = 0.0;
        for (const auto& [p, q] : simple) {
            best = std::max(best, std::exp(-40.0 * std::abs(std::log2(ratio * q / p))) * 2.0 / (p * q));
        }
        return best;
    };

    auto air = vega.RelationNetwork() | Audio[0];
    for (size_t i = 0; i < count; ++i) {
        air->add_slot({ .name = "heard" + std::to_string(i) });
    }
    for (size_t i = 0; i < count; ++i) {
        air->add_slot({ .name = "slow" + std::to_string(i) });
    }
    for (size_t i = 0; i < count; ++i) {
        air->add_slot({ .name = "attack" + std::to_string(i) });
    }
    for (size_t i = 0; i < count; ++i) {
        air->add_slot({ .name = "answers" + std::to_string(i), .active = false });
    }

    air->add<StepOperator>([strings](const std::shared_ptr<StepOperator>&, std::span<RelationSlot> slots, uint32_t) {
        for (size_t i = 0; i < count; ++i) {
            const auto block = strings[i]->get_node_audio_buffer(0);
            double sum = 0.0;
            if (block) {
                for (const double s : *block) {
                    sum += s * s;
                }
            }
            slots[i].level = block && !block->empty() ? std::sqrt(sum / static_cast<double>(block->size())) : 0.0;
        }
    });
    air->add<AdvanceOperator>();

    for (size_t i = 0; i < count; ++i) {
        air->add<DeriveOperator>(count + i, std::vector<size_t> { i, count + i },
            [](std::span<const double> in, std::span<double> c) { return in[1] + c[0] * (in[0] - in[1]); },
            std::vector<double> { 0.0003 });
        air->add<DeriveOperator>(2 * count + i, std::vector<size_t> { i, count + i },
            [](std::span<const double> in) { return std::max(0.0, in[0] - in[1]); });
    }

    std::vector<size_t> attacks(count);
    std::iota(attacks.begin(), attacks.end(), 2 * count);
    for (size_t j = 0; j < count; ++j) {
        std::vector<double> weights(count + 1, 0.0);
        for (size_t k = 0; k < count; ++k) {
            weights[k] = tuning[j] > tuning[k] ? 3.0 * kin(tuning[j], tuning[k]) : 0.0;
        }
        weights[count] = 0.03;
        air->add<DeriveOperator>(3 * count + j, attacks,
            [](const std::vector<double>& in, std::span<double> c) {
                double heard = 0.0;
                for (size_t k = 0; k < count; ++k) {
                    heard += c[k] * in[k];
                }
                return heard > c[count];
            },
            weights);
        air->get_slot(3 * count + j).on_enter.push_back([string = strings[j]] {
            string->pluck(get_uniform_random(0.15, 0.7), 0.25);
        });
    }

    auto net = vega.RelationNetwork() | Audio[0];
    auto score = net->add<Rewrite>(Rewrite::Config {
        .axiom = Rewrite::symbols_from_text("a"),
        .max_word_length = 400,
        .max_generations = 5 });

    score->replace(Rewrite::Replacement { .predecessor = 'b', .right = { 'b' }, .successor = Rewrite::text_successor("b.") });
    score->replace('a', "abe", 2.0);
    score->replace('a', "ae", 1.0);
    score->replace('b', "bcd", 1.0);
    score->replace('b', "bab", 1.0);
    score->replace('c', "cdc", 1.0);
    score->replace('c', "ce", 1.0);
    score->replace('d', "dbd", 1.0);
    score->replace('d', "dea", 1.0);
    score->replace('e', "eae", 1.0);
    score->replace('e', "ec", 1.0);
    (void)score->grow(5);

    const auto beat = static_cast<uint64_t>(Config::get_sample_rate() * 0.3);
    net->add<StepOperator>([score, strings, beat, elapsed = uint64_t {}, cursor = size_t {}](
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
        const auto id = word[cursor++].id;
        if (id >= 'a' && id < 'a' + count) {
            strings[id - 'a']->pluck(get_uniform_random(0.12, 0.7), get_uniform_random(0.7, 1.0));
        }
    });

    auto& growth = make_persistent<Kriya::EventChain>(get_scheduler(), "growth", Vruta::ProcessingToken::CONDITIONAL);
    growth.then([score]() {
              if (score->restore_axiom()) {
                  (void)score->grow(5);
              }
          },
              14.0)
        .forever()
        .start();
}
