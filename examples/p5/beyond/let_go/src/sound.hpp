#pragma once

#include "world.hpp"
#include "MayaFlux/Buffers/AudioCompute/AudioComputeProcessor.hpp"

// The land sings. A shader reads the same ground that you see, and works out every sample.

constexpr struct {
    size_t kept = 3 * (2 * 1024 + 1); ///< 1024 places, living and remembered, and the wind
} choir;

/** @brief One ear. What is near it is loud. */
inline void hear(World& world, uint32_t side, const std::shared_ptr<Buffers::VKBuffer>& between,
    const std::shared_ptr<Buffers::VKBuffer>& ground)
{
    auto ear = vega.AudioBuffer();
    auto sings = std::make_shared<Buffers::AudioComputeProcessor>("sing.comp.spv", false);
    auto voices = vega.VKBuffer(choir.kept * sizeof(float), Buffers::VKBuffer::Usage::COMPUTE)
        | Graphics;

    sings->add_binding("told", { 0, 1 });
    sings->feed("told", [&world] { return Kakshya::DataVariant(world.told); });
    sings->add_binding("between", { 0, 2 });
    sings->bind_buffer("between", between);
    sings->add_binding("remembered", { 0, 3 });
    sings->feed("remembered", [&world] { return Kakshya::DataVariant(world.remembered); });
    sings->add_binding("ground", { 0, 4 });
    sings->bind_buffer("ground", ground);
    sings->add_binding("voices", { 0, 5 });
    sings->bind_buffer("voices", voices);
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
