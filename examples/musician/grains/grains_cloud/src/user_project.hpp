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

    Granular::GrainSorterConfig alike;
    alike.method = Granular::GrainOrder::LIKENESS;
    alike.measures = {
        { .by = MeasuredBy::ENERGY, .energy = EnergyMethod::SPECTRAL },
        { .by = MeasuredBy::ENERGY, .energy = EnergyMethod::ZERO_CROSSING },
    };

    Granular::ScatterStep spacing;
    spacing.field = Granular::ScatterField::DRAWN;
    spacing.draw = Kinesis::Stochastic::Algorithm::EXPONENTIAL;
    spacing.map = Granular::ScatterMap::EXPONENTIAL;
    spacing.low = 0.08;
    spacing.high = 1.2;

    Granular::ScatterStep wander;
    wander.quantity = Granular::ScatterQuantity::SPREAD;
    wander.field = Granular::ScatterField::DRAWN;
    wander.map = Granular::ScatterMap::LINEAR;
    wander.high = 0.5;

    Granular::ScatterTransformerConfig cloud;
    cloud.outputs = 2;
    cloud.steps = { spacing, wander };

    const auto made = Granular::SegmentGrains(sound)
                          .cut(onsets)
                          .order(alike)
                          .scatter(cloud)
                          .to_stream();
    make_persistent(create_tap_set_from_stream(made)
            .tap()
            .level(0.6)
            .on_channels({ 0, 1 })
            .start());
}
