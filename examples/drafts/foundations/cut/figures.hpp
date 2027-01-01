/** What the explanations of the lesson draw: the same recording cut, chosen, ordered, scattered and contoured in each way they name. */
namespace figures {

using Regions = std::vector<Kakshya::Region>;

void compose()
{
    auto sound = vega.read_audio(SOURCE);
    std::ofstream to("figures.rows");

    const auto frames = [](const Kakshya::Region& region) { return region.end_coordinates[0] - region.start_coordinates[0] + 1; };
    /** A line each: figure, first frame, length, first frame in the result, and one number more. */
    const auto note = [&](const std::string& name, const Regions& regions, const std::vector<size_t>& taken, const std::vector<double>& more = {}) {
        uint64_t at = 0;
        for (size_t i = 0; i < taken.size(); ++i) {
            const auto& region = regions[taken[i]];
            to << name << ' ' << region.start_coordinates[0] << ' ' << frames(region) << ' ' << at << ' ' << (more.empty() ? 0.0 : more[i]) << '\n';
            at += frames(region);
        }
    };
    const auto all = [](size_t count) {
        std::vector<size_t> every(count);
        std::iota(every.begin(), every.end(), 0);
        return every;
    };

    const auto cut = [&](const std::string& name, ExtractionMethod method) {
        FeatureExtractorConfig config;
        config.method = method;
        config.quiet_min_distance = 24000;
        const auto grains = Granular::Grains(sound).cut(config).found();
        note(name, grains.data.regions, all(grains.data.regions.size()));
    };
    cut("cut-onset", ExtractionMethod::ONSET_PIECES);
    cut("cut-quiet", ExtractionMethod::QUIET_PIECES);
    cut("cut-other", ExtractionMethod::HIGH_ENERGY_DATA);

    const auto halves = Granular::Grains(sound).windows(24000, 24000).found();
    const auto& regions = halves.data.regions;
    note("cut-windows", regions, all(regions.size()));

    RegionSelectorConfig level;
    const auto loud = RegionSelector::measure(halves.data, halves.get_container(), level);
    /** The grains are kept and sought by values this recording has: its middle half, and its median. */
    std::vector<double> levels(loud.data(), loud.data() + loud.size());
    std::ranges::sort(levels);
    const auto low = levels[levels.size() / 4], middle = levels[levels.size() / 2], high = levels[levels.size() * 3 / 4];
    std::ofstream("figures.limits") << low << ' ' << middle << ' ' << high;
    const auto select = [&](const std::string& name, const RegionSelectorConfig& config) {
        const auto [taken, record] = select_regions(regions, halves.get_container(), config);
        std::vector<double> more;
        for (size_t i = 0; i < taken.size(); ++i)
            more.push_back(record.cluster.empty() ? loud(static_cast<Eigen::Index>(taken[i]), 0) : record.cluster[i]);
        note(name, regions, taken, more);
        return std::pair { taken, record };
    };
    select("select-order", level);
    auto within = level;
    within.method = SelectionMethod::WITHIN;
    within.measures[0].low = low;
    within.measures[0].high = high;
    select("select-within", within);
    auto nearest = level;
    nearest.method = SelectionMethod::NEAREST;
    nearest.measures[0].target = middle;
    select("select-nearest", nearest);
    auto cluster = level;
    cluster.method = SelectionMethod::CLUSTER;
    cluster.measures.push_back({ .by = MeasuredBy::ENERGY, .energy = EnergyMethod::ZERO_CROSSING });
    const auto [gathered, clusters] = select("select-cluster", cluster);

    const auto order = [&](const std::string& name, const Granular::GrainSorterConfig& config, const Regions& from, const RegionSelection* groups = nullptr) {
        note(name, from, Granular::grain_sequence(from, halves.get_container(), groups, config));
    };
    Granular::GrainSorterConfig by;
    by.measures = { { .by = MeasuredBy::ENERGY, .energy = EnergyMethod::RMS }, { .by = MeasuredBy::ENERGY, .energy = EnergyMethod::ZERO_CROSSING } };
    for (const auto& [name, method] : std::vector<std::pair<std::string, Granular::GrainOrder>> {
             { "order-walk", Granular::GrainOrder::WALK }, { "order-shuffle", Granular::GrainOrder::SHUFFLE },
             { "order-likeness", Granular::GrainOrder::LIKENESS }, { "order-mirror", Granular::GrainOrder::MIRROR },
             { "order-thin", Granular::GrainOrder::THIN } }) {
        by.method = method;
        order(name, by, regions);
    }
    auto repeat = by;
    repeat.method = Granular::GrainOrder::REPEAT;
    repeat.measures.clear();
    order("order-repeat", repeat, regions);
    /** From all of them it finds each grain for its own stretch, so it is given every second one. */
    Regions second;
    for (size_t i = 0; i < regions.size(); i += 2)
        second.push_back(regions[i]);
    by.method = Granular::GrainOrder::FOLLOW;
    order("order-follow", by, second);
    Regions grouped;
    for (const auto index : gathered)
        grouped.push_back(regions[index]);
    by.method = Granular::GrainOrder::INTERLEAVE;
    order("order-interleave", by, grouped, &clusters);

    for (const double amount : { -0.5, 0.0, 0.5, 1.0, 1.5 }) {
        Granular::ContourStep step;
        step.amount = amount;
        Granular::ContourTransformerConfig config;
        config.steps = { step };
        get_io_manager()->write(Granular::Grains(sound).windows(4800, 4800).select().contour(config).to_container(), std::format("contour{:+.1f}.wav", amount));
    }
}
}
