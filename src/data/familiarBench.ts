/** The pieces of the bench on the visual familiar page. Any choice of one from each station is a whole compose(). */

export type Station = 'start' | 'look' | 'time' | 'hand';

export interface Piece {
  id: string;
  title: string;
  /** What you see because of it. */
  sees: string;
  /** The tile that says more. */
  more?: string;
  /** Has depth, so it takes a look and a viewpoint. */
  solid?: true;
  code?: string;
}

export interface Choice { start: string; look: string; time: string; hand: string; }

export const stations: { id: Station; title: string; asks: string; accent: string }[] = [
  { id: 'start', title: 'Start from', asks: 'What is it?', accent: 'mint' },
  { id: 'look', title: 'Look', asks: 'In what light?', accent: 'amber' },
  { id: 'time', title: 'Time', asks: 'What does it do?', accent: 'coral' },
  { id: 'hand', title: 'Hand', asks: 'Who can reach it?', accent: 'rose' },
];

const curve = `const auto curve = [](float t) {
    const float a = glm::two_pi<float>() * t;
    const float r = 0.45F + 0.15F * std::cos(5.0F * a);
    return glm::vec3(r * std::cos(a), r * std::sin(a), 0.0F);
};
`;

const minted = (mesh: string) => `auto form = vega.mint(StructureConfig::Object {
    .mesh = ${mesh},
    .render = look,
});
`;

export const pieces: Record<Station, Piece[]> = {
  start: [
    { id: 'point', title: 'A point', sees: 'One amber dot.', more: 'point', code: `auto dots = vega.PointCollectionNode();
dots->add_point({ .position = { 0.0F, 0.0F, 0.0F },
    .color = amber,
    .size = 20.0F });

auto form = vega.GeometryBuffer(dots | Graphics) | Graphics;
form->setup_rendering({ .target_window = window });
` },
    { id: 'line', title: 'A line', sees: 'A line, amber at one end and white at the other.', code: `auto lines = vega.LineSegmentsNode();
lines->add_line(
    { .position = { -0.5F, -0.3F, 0.0F }, .color = amber },
    { .position = { 0.5F, 0.3F, 0.0F } });

auto form = vega.GeometryBuffer(lines | Graphics) | Graphics;
form->setup_rendering({ .target_window = window });
` },
    { id: 'square', title: 'A square', sees: 'Four corners that disagree about colour, so it fades between them.', code: `auto corners = vega.MeshWriterNode();
corners->set_mesh(
    std::vector<Kakshya::MeshVertex> {
        { .position = { -0.4F, -0.4F, 0.0F }, .color = amber },
        { .position = { 0.4F, -0.4F, 0.0F }, .color = amber },
        { .position = { 0.4F, 0.4F, 0.0F } },
        { .position = { -0.4F, 0.4F, 0.0F } } },
    std::vector<uint32_t> { 0, 1, 2, 0, 2, 3 });

auto form = vega.mint(StructureConfig::Object {
    .writer = corners,
    .render = { .target_window = window },
});
` },
    { id: 'circle', title: 'A circle', sees: 'A filled circle, asked for by name.', more: 'shapes', code: `auto form = vega.mint(StructureConfig::Assembly {
    .sources = { AssemblyNetwork::VertexInput {
        .values = Kinesis::filled_circle({ 0.0F, 0.0F }, 0.4F, 64, amber),
        .topology = Portal::Graphics::PrimitiveTopology::TRIANGLE_LIST } },
    .render = { .target_window = window },
});
` },
    { id: 'rule', title: 'A line from a rule', sees: 'A flower with five petals, drawn in one stroke.', more: 'rule', code: `${curve}
std::vector<Kakshya::LineVertex> stops;
for (const auto& place : Kinesis::sample_parametric_curve(curve, 400)) {
    stops.push_back({ .position = place, .color = amber });
}

auto path = vega.TopologyGeneratorNode(
    Kinesis::ProximityMode::SEQUENTIAL, true, 2048);
path->add_points(stops);

auto form = vega.GeometryBuffer(path | Graphics) | Graphics;
form->setup_rendering({ .target_window = window });
` },
    { id: 'body', title: 'The rule, with a body', solid: true, sees: 'The same flower, now a thing with thickness.', more: 'pulled', code: `${curve}
const auto path = Kinesis::sample_parametric_curve(curve, 600);

${minted('Kinesis::generate_tube(path, [](float) { return 0.07F; }, 12)')}` },
    { id: 'box', title: 'A box', solid: true, sees: 'A box.', more: 'shapes', code: minted('Kinesis::generate_box(glm::vec3(0.0F), glm::vec3(0.4F))') },
    { id: 'pot', title: 'A turned pot', solid: true, sees: 'A pot, from one line for its wall.', more: 'turned', code: `const auto wall = [](float round, float down) {
    const float a = glm::two_pi<float>() * round;
    const float belly = 0.4F + 0.2F * std::sin(5.0F * (1.0F - down));
    return glm::vec3(belly * std::cos(a), 0.7F - 1.4F * down, belly * std::sin(a));
};

${minted('Kinesis::generate_parametric_surface(wall, 48, 48)')}` },
    { id: 'stone', title: 'A carved stone', solid: true, sees: 'A ball with a bite taken out of it.', more: 'carved', code: `const Kinesis::SpatialField ball { [](glm::vec3 p) {
    return glm::length(p) - 0.5F;
} };

const Kinesis::SpatialField bite { [](glm::vec3 p) {
    return 0.36F - glm::length(p - glm::vec3(0.35F));
} };

const auto carved = Kinesis::combine(ball, bite,
    [](float a, float b) { return std::max(a, b); });

${minted(`Kinesis::generate_sdf_mesh(carved,
        glm::vec3(-0.6F), glm::vec3(0.6F), 96, 96, 96)`)}` },
  ],
  look: [
    { id: 'wire', title: 'Wire', sees: 'Drawn as wire, so the making shows.', code: `const StructureConfig::RenderConfig look {
    .target_window = window,
    .polygon_mode = Portal::Graphics::PolygonMode::LINE,
};
` },
    { id: 'lit', title: 'A lamp', sees: 'A warm lamp to the upper right finds the surface.', more: 'lamp', code: `const StructureConfig::RenderConfig look {
    .target_window = window,
    .fragment_shader = "triangle_lit.frag.spv",
};
` },
  ],
  time: [
    { id: 'still', title: 'Still', sees: 'It keeps still.' },
    { id: 'turn', title: 'Turn', sees: 'It goes round once in ten seconds.', more: 'loop', code: `auto lap = vega.Phasor() | Graphics;
lap->set_frequency(0.1F);

const auto moved = [lap] {
    const float a = 6.2832 * lap->get_last_output();
    return glm::rotate(glm::mat4(1.0F), a, AXIS);
};
` },
    { id: 'breathe', title: 'Breathe', sees: 'It swells and settles every five seconds.', more: 'ease', code: `auto breath = vega.Sine() | Graphics;
breath->set_frequency(0.2F);

const auto moved = [breath] {
    const float swell = 1.0 + 0.3 * breath->get_last_output();
    return glm::scale(glm::mat4(1.0F), glm::vec3(swell));
};
` },
    { id: 'beat', title: 'Beat', sees: 'It jumps twice a second and falls back.', more: 'keys', code: `auto pulse = vega.Phasor() | Graphics;
pulse->set_frequency(2.0F);

const auto moved = [pulse] {
    const float jump = 1.0 + 0.4 * std::exp(-6.0 * pulse->get_last_output());
    return glm::scale(glm::mat4(1.0F), glm::vec3(jump));
};
` },
  ],
  hand: [
    { id: 'none', title: 'Nobody yet', sees: 'Nobody touches it.' },
    { id: 'pointer', title: 'The pointer', sees: 'It goes where the pointer goes.', more: 'pad', code: `auto& hand = make_persistent(glm::vec3(0.0F));
on_mouse_move(window, [&hand, window](double x, double y) {
    hand = normalize_coords(x, y, window);
});

const auto held = [&hand] {
    return glm::translate(glm::mat4(1.0F), hand);
};
` },
    { id: 'fader', title: 'A fader', sees: 'A fader along the bottom sets its size.', more: 'fader', code: `auto panel = Portal::Forma::create_surface(
    { .window = window, .name = "panel" });

auto fader = Portal::Forma::create(panel,
    Portal::Forma::Geometry::horizontal_fader(
        panel.bottom_strip(0.1F), 0.04F), 0.8F);

const auto held = [size = fader.state] {
    return glm::scale(glm::mat4(1.0F), glm::vec3(size->value));
};
` },
  ],
};

const ground = `auto window = create_window({ .title = "Marks", .width = 800, .height = 800 });
window->show();
`;
const colour = `
const glm::vec4 amber(1.0F, 0.6F, 0.2F, 1.0F);
`;
const lamp = `Nexus::bind_influence_block(form->get_render_processor())(
    Nexus::InfluenceBlock::from({
        .position = { 1.0F, 1.2F, 1.5F },
        .intensity = 8.0F,
        .radius = 5.0F,
        .color = glm::vec3(1.0F, 0.6F, 0.35F),
    }));
`;
const view = `bind_orbit_preset(window, { .initial_distance = 1.9F });
`;

export const piece = (station: Station, id: string) => pieces[station].find((item) => item.id === id) ?? pieces[station][0];

/** The program for a choice, in the order it is written, each part named after the station it came from. */
export function assemble(choice: Choice): { from: Station | 'ground' | 'join'; code: string }[] {
  const start = piece('start', choice.start);
  const time = piece('time', choice.time).code?.replace('AXIS', start.solid
    ? 'glm::vec3(0.0F, 1.0F, 0.0F)' : 'glm::vec3(0.0F, 0.0F, 1.0F)');
  const hand = piece('hand', choice.hand).code;
  const parts: { from: Station | 'ground' | 'join'; code: string | undefined }[] = [
    { from: 'ground', code: start.code?.includes('amber') ? ground + colour : ground },
    { from: 'look', code: start.solid && piece('look', choice.look).code },
    { from: 'start', code: start.code },
    { from: 'look', code: start.solid && choice.look === 'lit' ? lamp : undefined },
    { from: 'ground', code: start.solid && view },
    { from: 'time', code: time },
    { from: 'hand', code: hand },
    { from: 'join', code: (time || hand) && `form->get_render_processor()->set_geometry_transform_source(
    [=] { return ${[hand && 'held()', time && 'moved()'].filter(Boolean).join(' * ')}; });
` },
  ].map((part) => ({ from: part.from as Station | 'ground' | 'join', code: part.code || undefined }));
  return parts.filter((part): part is { from: Station | 'ground' | 'join'; code: string } => Boolean(part.code));
}

export interface Route { id: string; title: string; steps: { say: string; choice: Choice }[]; }

const at = (start: string, look = 'wire', time = 'still', hand = 'none'): Choice => ({ start, look, time, hand });

/** One thing carried across the stations, a change at a time. */
export const routes: Route[] = [
  { id: 'body', title: 'A line gets a body', steps: [
    { say: 'A rule says where the pen is, from 0 to 1. The line is what it leaves.', choice: at('rule') },
    { say: 'Give the same rule a thickness and it is a thing you could pick up.', choice: at('body') },
    { say: 'Let a lamp find it.', choice: at('body', 'lit') },
    { say: 'Give it time.', choice: at('body', 'lit', 'turn') },
    { say: 'Now put its size in someone’s hand.', choice: at('body', 'lit', 'turn', 'fader') },
  ] },
  { id: 'carry', title: 'A point you can carry', steps: [
    { say: 'The smallest mark there is: a place and a colour.', choice: at('point') },
    { say: 'Now it goes where you go.', choice: at('point', 'wire', 'still', 'pointer') },
    { say: 'Swap the point for a circle and let it breathe while you carry it. Neither one had to know about the other.', choice: at('circle', 'wire', 'breathe', 'pointer') },
    { say: 'And what you carry need not be flat.', choice: at('stone', 'lit', 'breathe', 'pointer') },
  ] },
  { id: 'wheel', title: 'Clay on a wheel', steps: [
    { say: 'One line is the wall of the pot. Turning it makes the rest.', choice: at('pot') },
    { say: 'Set the wheel going.', choice: at('pot', 'wire', 'turn') },
    { say: 'Light it, and the turning vanishes. A pot is the same from every side.', choice: at('pot', 'lit', 'turn') },
    { say: 'So let it keep a beat instead.', choice: at('pot', 'lit', 'beat') },
  ] },
  { id: 'primitive', title: 'From a circle to something else', steps: [
    { say: 'Sometimes a circle is just a circle. Ask for it by name.', choice: at('circle') },
    { say: 'A circle is also a rule. Let the rule waver five times on the way round.', choice: at('rule') },
    { say: 'The rule takes a body.', choice: at('body', 'lit') },
    { say: 'And a pulse. There was no name for this in the list you started from.', choice: at('body', 'lit', 'beat') },
  ] },
];

/** What a choice looks like. A flat mark takes no look, and a point has no width or side, so time does not show on it. */
const shown = (choice: Choice): Choice => ({
  ...choice,
  look: piece('start', choice.start).solid ? choice.look : 'wire',
  time: choice.start === 'point' ? 'still' : choice.time,
});

export const stepId = ({ start, look, time, hand }: Choice) => [start, look, time, hand].join('-');

/** Every choice that looks different from the others, which is every one that is recorded. */
export const choices: Choice[] = [...new Map(pieces.start.flatMap(({ id: start }) => pieces.look.flatMap(({ id: look }) =>
  pieces.time.flatMap(({ id: time }) => pieces.hand.map(({ id: hand }) => shown({ start, look, time, hand })))))
  .map((choice) => [stepId(choice), choice])).values()];

/** The recording of a choice. One that keeps still has a still. */
export function recording(choice: Choice): { id: string; poster: string; film?: string } {
  const id = stepId(shown(choice));
  const poster = `/images/visual/familiar-${id}.jpg`;
  return id.endsWith('still-none') ? { id, poster } : { id, poster, film: `/video/visual/familiar-${id}.mp4` };
}
