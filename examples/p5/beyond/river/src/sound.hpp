#pragma once

#include "river.hpp"
#include "MayaFlux/Buffers/AudioCompute/AudioComputeProcessor.hpp"

// The river sounds. A shader reads the same water that you see, and works out every sample.

constexpr struct {
    size_t kept = 3 * (272 * 4 + 3); ///< every voice, and how it is round you, for three blocks
    size_t lately = 262144; ///< samples of what was sung, for the dry bed
} choir;

/** @brief One ear. What is near it is loud. */
inline void hear(World& world, uint32_t side, const River& river,
    const std::shared_ptr<Buffers::VKBuffer>& ground)
{
    auto ear = vega.AudioBuffer();
    auto sings = std::make_shared<Buffers::AudioComputeProcessor>("sing.comp.spv", false);
    const size_t room = (choir.kept + choir.lately) * sizeof(float);
    auto voices = vega.VKBuffer(room, Buffers::VKBuffer::Usage::COMPUTE) | Graphics;

    tell(world, sings, 0, 1);
    read(sings, "bed", river.bed, 0, 2);
    read(sings, "flow", river.flow, 0, 3);
    read(sings, "ground", ground, 0, 4);
    read(sings, "voices", voices, 0, 5);
    sings->add_binding("when", { 0, 6 });
    sings->feed("when", [block = 0U]() mutable {
        return Kakshya::DataVariant(
            std::vector { block++, Config::get_sample_rate(), Config::get_buffer_size() }); });
    sings->add_binding("ear", { 0, 7 });
    sings->feed("ear", [&world, side] {
        return Kakshya::DataVariant(std::vector { glm::vec4(world.ears[side], 0.0F) }); });

    ear->get_processing_chain()->set_preferred_token(Buffers::ProcessingToken::AUDIO_PARALLEL);
    ear->get_processing_chain()->add_processor(sings, ear);
    ear | AudioParallel[side]; // it is heard from here on, so this comes last
}
