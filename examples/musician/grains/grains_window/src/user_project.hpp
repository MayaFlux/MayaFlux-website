#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/WorkflowIncludes.hpp"
#include "MayaFlux/Yantra/Workflows/Granular/GrainOperations.hpp"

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

    auto registry = make_default_registry();
    Granular::add_operations(registry);

    Voiced::VoicedOptions options { .io = get_io_manager() };
    options.operations = std::make_shared<const OperationRegistry>(std::move(registry));
    options.explain = Granular::explain;
    options.views.push_back(Granular::GrainView::offer(get_scheduler(), get_buffer_manager()));

    auto voiced = make_persistent_shared<Voiced::VoicedWorkflow>(get_scheduler(), get_buffer_manager(), options);
    voiced->add(sound, "source");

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
    voiced->add(made, "alike, as a cloud");

    Granular::ScatterStep echo;
    echo.quantity = Granular::ScatterQuantity::TRAILED;
    echo.values = { 0.18 };
    echo.echoes = 4;
    echo.decay = 0.6;
    cloud.steps.push_back(echo);

    const auto again = Granular::SegmentGrains(made).cut(onsets).scatter(cloud).to_stream();
    voiced->add(again, "the cloud, cut again");
    voiced->show();

    make_persistent(create_tap_set_from_stream(again)
            .tap()
            .level(0.6)
            .on_channels({ 0, 1 })
            .start());
}
