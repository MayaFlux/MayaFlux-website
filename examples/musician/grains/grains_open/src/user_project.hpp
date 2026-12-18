#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/WorkflowIncludes.hpp"

void settings()
{
}

void compose()
{
    using namespace MayaFlux::Yantra;

    const auto sound = choose_audio_bounded(30 * Config::get_sample_rate(), true);
    if (!sound) {
        return;
    }

    FeatureExtractorConfig onsets;
    onsets.method = ExtractionMethod::ONSET_PIECES;

    const auto made = Granular::Grains(sound).cut(onsets).select().joined().to_stream();

    make_persistent(create_tap_set_from_stream(made).tap().on_channels({ 0, 1 }).start());
}
