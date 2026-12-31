#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

/** @brief Something struck. The higher a sound in it, the sooner it is gone. */
auto bronze(double pitch, std::vector<double> sounds, double seconds, double loud)
{
    auto body = vega.ModalNetwork(sounds, pitch, seconds) | Audio[{ 0, 1 }];
    for (size_t i = 0; i < sounds.size(); ++i) {
        body->set_mode_decay_time(i, seconds / std::pow(sounds[i], 1.7));
    }
    body->set({ .scale = loud });
    return body;
}

/** @brief A row of six keys, tuned to Kyahi Kanyut Mesem, a gamelan in Solo. */
struct Row {
    std::vector<std::shared_ptr<Nodes::Network::ModalNetwork>> keys;

    Row(double octave, std::vector<double> sounds, double seconds, double loud)
    {
        for (const double pitch : { 250.0, 291.0, 331.0, 383.1, 439.1, 500.0 }) {
            keys.push_back(bronze(octave * pitch, sounds, seconds, loud));
        }
    }

    /** @brief One hand strikes, and the other stops what was still ringing. */
    void strike(size_t which)
    {
        for (auto& key : keys) {
            key->set({ .decay = 0.05 });
        }
        keys[which]->set({ .decay = 1.0 });
        keys[which]->excite(get_uniform_random(0.75, 1.0));
    }
};

/** @brief One line, and a gong each time it comes round. */
void compose()
{
    const std::vector bar { 1.0, 2.34, 2.76, 4.75, 5.08, 5.91 };
    auto& row = make_persistent<Row>(1.0, bar, 2.8, 0.1);
    auto gong = bronze(62.5, { 1.0, 1.013, 1.48, 2.0, 2.021, 2.67, 3.02 }, 8.0, 0.09);

    const double pace = 0.62;
    const std::vector<size_t> line { 0, 2, 1, 2, 0, 2, 1, 2, 3, 4, 3, 2, 1, 3, 2, 1 };

    schedule_pattern(Kriya::recurring(line),
        [&row](size_t which) { row.strike(which); }, { pace }, "line");
    schedule_pattern(Kriya::recurring(std::vector { 1.0 }),
        [gong](double strength) { gong->excite(strength); }, { line.size() * pace }, "gong");
}
