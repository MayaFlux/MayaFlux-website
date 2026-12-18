#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/WorkflowIncludes.hpp"

void settings()
{
    auto& input = Config::get_global_stream_info().input;
    input.enabled = true;
    input.channels = 1;
}

void compose()
{
    using namespace MayaFlux::Yantra;

    auto mic = create_input_listener_buffer(0, false);
    auto ear = create_earshot(mic);
    ear->capture().until_condition([mic, quiet = uint32_t { 1000 }]() mutable {
        const std::span<const double> block(mic->get_data());
        const auto size = static_cast<uint32_t>(block.size());
        const auto level = Kinesis::Discrete::rms(block, 1, size, size);
        quiet = !level.empty() && level.front() > 0.02 ? 0 : quiet + 1;
        return quiet < 30;
    });

    auto& answers = make_persistent(std::vector<Kriya::TapSet> {});
    ear->on_span([&answers](const std::shared_ptr<Kakshya::DynamicSoundStream>& phrase, const Kakshya::RegionGroup&) {
        FeatureExtractorConfig onsets;
        onsets.method = ExtractionMethod::ONSET_PIECES;

        const auto made = Granular::Grains(phrase).cut(onsets).select().joined().to_stream();
        answers.push_back(create_tap_set_from_stream(made).loop(false).tap().on_channels({ 0, 1 }).start());
    },
        8.0);
    ear->start();
    make_persistent(ear);
}
