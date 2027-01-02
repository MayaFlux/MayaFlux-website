/** Ideas that more than one study works with, and where each does. Titles, links, stills and sound are read from the studies. */

export interface Place {
  /** Guide entry id of a study, such as personas/visual/influence. */
  page?: string;
  /** Variation key. Omit for the study's opening. */
  section?: string;
  /** What this place demonstrates of the thread. */
  does: string;
  /** Listed on its own study only, so one study does not crowd a thread elsewhere. */
  own?: true;
  /** For a place that is not a study. */
  href?: string;
  title?: string;
  guide?: string;
  accent?: string;
  poster?: string;
}

export interface Thread {
  id: string;
  title: string;
  idea: string;
  places: Place[];
}

const lines = 'personas/musician/lines';
const words = 'personas/musician/words';
const past = 'personas/musician/past';
const pictures = 'personas/musician/pictures';
const grains = 'personas/musician/grains';
const ghosts = 'personas/visual/ghosts';
const vision = 'personas/visual/vision';
const form = 'personas/visual/form';
const influence = 'personas/visual/influence';
const motion = 'personas/visual/motion';
const living = 'personas/visual/living';
const touch = 'personas/visual/touch';

const familiar = (anchor: string, title: string, does: string): Place => ({
  href: `/personas/musician_starting/familiar/#${anchor}`, title, guide: 'Musician guide', accent: 'mint', does,
});

const openFrameworks = (anchor: string, title: string, accent: string, still: string, does: string): Place => ({
  href: `/onboarding/openframeworks/#${anchor}`, title, guide: 'Coming from openFrameworks', accent,
  poster: `/images/onboarding/${still}.jpg`, does,
});

/** The recordings on that page have no still, so only the films do. */
const pureData = (anchor: string, title: string, accent: string, does: string, still?: string): Place => ({
  href: `/onboarding/pure_data/#${anchor}`, title, guide: 'Coming from Pure Data', accent,
  poster: still && `/images/onboarding/${still}.jpg`, does,
});

const max = (anchor: string, title: string, accent: string, still: string, does: string): Place => ({
  href: `/onboarding/max_msp/#${anchor}`, title, guide: 'Coming from Max', accent,
  poster: `/images/onboarding/${still}.jpg`, does,
});

const p5 = (anchor: string, title: string, accent: string, still: string, does: string): Place => ({
  href: `/onboarding/p5js/#${anchor}`, title, guide: 'Coming from p5.js', accent,
  poster: `/images/onboarding/p5-${still}.jpg`, does,
});

/** The same, listed on that page only. */
const alsoThere = (...place: Parameters<typeof openFrameworks>): Place => ({ ...openFrameworks(...place), own: true });

const foundations = (lesson: string, anchor: string, title: string, does: string): Place => ({
  href: `/tutorials/sculpting-data/foundations/${lesson}/#${anchor}`, title, guide: 'Foundations', accent: 'amber', does,
});

export const threads: Thread[] = [
  {
    id: 'a-relation-decides',
    title: 'A relation that decides',
    idea: 'A table of numbers and a few rules sit between things and decide what reaches what, block after block.',
    places: [
      { page: motion, section: 'family', does: 'A grammar in a relation network writes each body, and a step reads every sentence aloud.' },
      { page: words, section: 'strings', does: 'A relation listens to how hard each string was struck, and higher consonant strings answer.' },
      { page: words, section: 'voice', does: 'A relation glides five formants toward each vowel the word asks for.' },
      { page: words, section: 'plates', does: 'A relation bends each plate by how loudly its neighbours ring.' },
      { page: words, section: 'systems', does: 'Flocks, chaotic systems and coupled maps are each a rule a relation holds.' },
      { page: ghosts, section: 'drone', does: 'A step on the sound side writes the readers of a film, and their turns strike the plate.' },
      { page: ghosts, section: 'voice', does: 'A step watches where a poem is playing and writes where two films are cut.' },
      { page: influence, section: 'company', does: 'A relation network works out what each body is to each, and Nexus carries it out.' },
      {
        href: 'https://github.com/MayaFlux/MayaFlux/blob/v0.6.1/docs/Relations.md',
        title: 'Relations: tables that decide', guide: 'Relations guide', accent: 'amber',
        does: 'How slots, operators, grammars and events fit together, with pieces built from them.',
      },
      pureData('now-nobody-writes-the-phrase', 'Now nobody writes the phrase', 'coral', 'Nine tones in a relation: a table says how strongly each leads to every other, and you wear the ways in by playing.', 'sitar-woven'),
    ],
  },
  {
    id: 'what-one-does-to-another',
    title: 'What one does to another',
    idea: 'Several things run side by side, and each notices the others: who is near, who has arrived, who is loud.',
    places: [
      { page: motion, section: 'family', does: 'Bodies lean, hold back, touch and answer according to who is near and what they sing.' },
      { page: lines, section: 'listen', does: 'Two instruments are tied for a while, so that one sets the other, and then let go.' },
      { page: lines, section: 'nexus', does: 'Nexus tells when a wandering point enters a region, and a string is struck.' },
      { page: form, section: 'assembly', does: 'Six bodies of points catch on one another, stick and tug.' },
      { page: influence, section: 'lattice', does: 'Five functions sense each other and borrow one another’s colour.' },
      { page: influence, section: 'company', does: 'Six bodies light, pattern, voice and reshape one another.' },
      { page: vision, section: 'fireflies', does: 'Lights close to each other pull each other’s flash into step.' },
      openFrameworks('marsh-closes', 'A marsh that closes in', 'lavender', 'marsh-closes', 'A hundred and forty creatures sense one another and you, and come nearer while they are dark.'),
      { page: touch, does: 'Parts join when they meet and tear when pulled, and each works on what the one before it made.' },
      openFrameworks('time-switchboard', 'The switchboard', 'amber', 'time-switchboard', 'Five people call one another, wait, find the line engaged, and are cut off in the middle of a word.'),
      alsoThere('step-others', 'Others arrive', 'mint', 'sketch-others', 'Seven bodies bend towards one another where they come close, and their colours run together.'),
      pureData('nobody-tells-the-second-one-when', 'Nobody tells the second one when', 'mint', 'A second drummer has no line to play, and comes in wherever the first leaves room.'),
      p5('a-flock', 'A flock', 'coral', 'flock', 'Thousands of birds sit on a stroke of yours, and fright goes along it from neighbour to neighbour.'),
      p5('the-hungry', 'The hungry', 'lavender', 'hungry', 'Heaps that keep clear of each other go over a living land, and eat it.'),
    ],
  },
  {
    id: 'fed-back-in',
    title: 'Fed back in',
    idea: 'What comes out goes back in, so the next moment starts from the last.',
    places: [
      { page: motion, section: 'family', does: 'A child echoes from its parent’s ring, and the middle one’s answer goes into the next letter.' },
      { page: past, section: 'feeds', does: 'What the ring held a moment ago is added back before it is recorded again.' },
      { page: lines, section: 'folded', does: 'The pipe is bent by the strings, folded and fed back on itself.' },
      { page: influence, section: 'resonance', does: 'The light rings the room, and what rings colours the light.' },
      { page: ghosts, section: 'drone', does: 'The word lights the readers, and the readers strike the sound back.' },
      openFrameworks('time-back-and-forth', 'Back and forth', 'mint', 'time-back-and-forth', 'What five voices sing folds a sheet, and the folds decide how they can sing on.'),
      foundations('07-simulations-you-play', 'hands-on-the-fire', 'Hands on the fire', 'A fire is measured, and the measure and your hand together set how it burns on.'),
      pureData('nobody-draws-the-envelope', 'Shehnai and sitar', 'coral', 'A reed wakes twelve strings, and the louder they ring, the less breath they leave it.'),
      p5('the-fire', 'The fire', 'lavender', 'fire', 'Heat lifts the air, the air that rushes in makes the fire hotter, and it stands by itself.'),
    ],
  },
  {
    id: 'one-material',
    title: 'The same numbers, heard and seen',
    idea: 'One set of numbers is read as sound and as picture, with nothing translated between them.',
    places: [
      { page: motion, section: 'family', does: 'A letter is a joint in an arm and a note in a voice.' },
      { page: pictures, does: 'A picture is read as a spectrogram: brightness is loudness and height is pitch.' },
      { page: influence, section: 'resonance', does: 'One light shades the walls, bows the strings and takes its colour from what rings.' },
      { page: influence, section: 'shadow', does: 'Two functions make two shadows, and their heights set the pitch of two voices.' },
      openFrameworks('sheet-heard', 'A sheet, seen and heard', 'coral', 'sheet-heard', 'How a sheet of cloth moves is what you see and what you hear, and tearing it tears both.'),
      { page: ghosts, section: 'voice', does: 'A poem, as it is told, cuts the windows that two dances are seen through.' },
      { page: touch, section: 'bend', does: 'A painted line is seen on a sheet and heard as a filter, and bending the sheet changes both.' },
      alsoThere('step-heard', 'You hear it', 'coral', 'sketch-heard', 'The line you have drawn with the mouse is also the wave in the speakers.'),
      openFrameworks('time-paint', 'Paint', 'rose', 'time-paint', 'A brushstroke is where a word is kept, and moving the paint changes when, how long and from where it is said.'),
      foundations('06-sound-takes-shape', 'a-spine-of-time', 'A spine of time', 'A sound grows a thread in space, and its place, thickness and heat are what the sound was like.'),
      p5('let-go', 'Let go', 'lavender', 'let-go', 'The eye and the ears ask the same grains of the ground, one for colour and one for sound.'),
    ],
  },
  {
    id: 'light-after-it-arrives',
    title: 'Light, and what becomes of it',
    idea: 'Light is a few numbers, and what it does depends on what takes them: a picture, a wall, something in the way, a stone of glass.',
    places: [
      { page: influence, does: 'A moving function becomes light only where a picture gives it a surface to land on.' },
      { page: influence, section: 'shadow', does: 'Scraps block two functions, and what does not arrive is read as well.' },
      { page: form, section: 'light', does: 'Glass tints what is behind it, metal shows the room, and a thin film breaks light into colour.' },
      p5('cut-stone', 'Cut stone', 'blue', 'stones', 'Light goes into a crystal, bends, comes back from within, and leaves colour on the floor.'),
    ],
  },
  {
    id: 'instruments',
    title: 'Instruments, and what drives them',
    idea: 'Strings, pipes and bells that can be played by lines of values, by a rule, or by what happens in a picture.',
    places: [
      { page: lines, does: 'A reed pipe and four strings each follow their own list of values and waits.' },
      { page: lines, section: 'nexus', does: 'A string is struck when a wandering point enters its region.' },
      { page: words, section: 'strings', does: 'A word strikes five strings, and a relation makes the consonant ones answer.' },
      familiar('string', 'The familiar things', 'A plucked string and a bell, each in a line or two.'),
      { page: influence, section: 'resonance', does: 'A light carried through a cavern bows strings and chooses which bell sounds.' },
      { page: influence, section: 'company', does: 'Six bodies blow reed pipes according to who is near.' },
      openFrameworks('marsh-voices', 'Six voices in a marsh', 'mint', 'marsh-voices', 'Six reed horns pass one written melody between them.'),
      { page: motion, section: 'family', does: 'Five voices, each with its own harmonics and echo, read aloud the sentences their bodies are made of.' },
      pureData('gamelan', 'To the gong', 'amber', 'Bronze keys, pots and a gong, and everybody waits for the gong before they come or go.', 'gamelan-seen'),
      { ...pureData('nobody-draws-the-envelope', 'Shehnai and sitar', 'coral', 'Twelve strings that nobody plucks, each asking whether the reed is louder than it is.'), own: true },
    ],
  },
  {
    id: 'what-is-found-is-material',
    title: 'What is found becomes material',
    idea: 'Something is measured, and the measurement is not an answer to read off but something to cut, order and use again.',
    places: [
      { page: grains, does: 'A poem is cut where things begin, and the pieces are put back in order of how they sound.' },
      { page: vision, does: 'The machine finds where you are and how you moved, and a crystal is cut from that.' },
      { page: vision, section: 'data', does: 'Your outline comes back as points you own, and is drawn again as lines.' },
      { page: pictures, section: 'patches', does: 'Regions of one colour are found in a still picture, and each is given a voice.' },
      { page: ghosts, section: 'voice', does: 'The same poem, cut and laid out by likeness, chooses the moments of two dances.' },
      { page: touch, section: 'voice', does: 'A reading is cut into grains, and how loud, high and rough each one is shapes a body you can pull.' },
      { page: motion, section: 'family', does: 'The tissue a body faces is read as a note, and the note goes into its sentence.' },
      openFrameworks('time-sung', 'A sentence, sung', 'coral', 'time-sentence-sung', 'The vowels in what you say are found, and five of you hold them as a chord.'),
      foundations('03-cut-measure-recompose', 'retold-by-its-own-pieces', 'Retold by its own pieces', 'A recording is told again from its own phrases, each chosen because it sounds like the moment it replaces.'),
      max('ask-it', 'Ask it', 'coral', 'max-alike', 'A piece of a poem is asked about, and what sounds like it goes round.'),
      p5('your-own-picture', 'Your own picture', 'lavender', 'picture', 'A picture you choose is painted again with the one stroke you drew.'),
    ],
  },
  {
    id: 'a-rule-keeps-going',
    title: 'A rule that keeps going',
    idea: 'A rule is given a start and then carries on by itself, and you can reach in while it runs.',
    places: [
      { page: living, does: 'Every cell keeps asking for its own distance from its neighbours, and a flat sheet buckles into a body.' },
      { page: living, section: 'sewn', own: true, does: 'One rule for near and sewn neighbours, and flat cloth settles into a shape nobody drew.' },
      { page: living, section: 'crochet', own: true, does: 'A chart of stitches rewrites itself each time it runs out, and the cloth grows by it.' },
      { page: living, section: 'marble', own: true, does: 'Water keeps to one rule, that no spot takes in more than it gives out, while you drag ink through it.' },
      { page: living, section: 'growth', does: 'Each cell asks the skin and its neighbours, and growth creeps over a body you can reshape.' },
      { page: words, does: 'A grammar, first invented to describe how plants grow, rewrites a word that plays a body.' },
      { page: words, section: 'systems', does: 'Flocks, weather and coupled maps each run their own rule, and a word chooses which to push.' },
      { page: form, does: 'A rule that calls itself grows a plant, and a garden is a list of places.' },
      { page: vision, section: 'fireflies', does: 'Your crystal comes apart into lights that nudge one another into step.' },
      { page: vision, section: 'liquid', does: 'Pieces held by springs tear, heal and fuse under one rule.' },
      { page: motion, section: 'family', does: 'A grammar writes each body a sentence that is never finished, and what it hears steers it.' },
      {
        href: 'https://github.com/MayaFlux/MayaFlux/blob/v0.6.1/docs/Relations.md#110-rewriteoperator',
        title: 'The grammar on its own', guide: 'Relations guide', accent: 'mint',
        does: 'How a word and its replacements sit inside a relation network, and how other rules read it.',
      },
      openFrameworks('sheet-strips', 'Strips in the wind', 'amber', 'sheet-strips', 'Every thread of a sheet pulls on the next, and torn strips go on in the wind by the same rule.'),
      alsoThere('time-place', 'The rest of the place', 'blue', 'time-rest-of-the-place', 'Cells that grow only when something else happens, beside smoke that never stops.'),
      pureData('the-rhythm-that-nobody-plays', 'The rhythm that nobody plays', 'mint', 'Two metals tuned alike each keep themselves ringing, and what beats between them is in neither.'),
      p5('each-remembers', 'Somebody', 'mint', 'somebody', 'A million cells, one short rule, and a wave of fright that can go on feeding itself.'),
      p5('the-river', 'The river', 'lavender', 'river', 'Water takes soil and sets it down, and then has to run in the bed it made.'),
    ],
  },
  {
    id: 'a-word-for-a-drone',
    title: 'One word, heard and seen',
    idea: 'A word grown by a rule written for a drone, played on a plate and then handed a film.',
    places: [
      { page: words, section: 'drone', does: 'The word is a list of slow states that light the partials of a plate.' },
      { page: ghosts, section: 'drone', does: 'The word lights eight readers of a film, and they strike the drone back.' },
    ],
  },
  {
    id: 'keeping-the-past',
    title: 'Keeping the past',
    idea: 'What has just happened is held, and read again from a distance.',
    places: [
      { page: past, does: 'A ring holds the last few seconds of sound, and taps read it from different distances.' },
      { page: ghosts, does: 'The last five seconds of a film are kept, and the picture is made of where they disagree.' },
      { page: vision, does: 'Eight moments of you, a short way apart, are read into one frame.' },
      { page: motion, section: 'family', does: 'A child echoes its parent, and the one in the middle keeps its past to return through.' },
      openFrameworks('time-three', 'One person, three times', 'lavender', 'time-three-of-you', 'The one you were a moment ago stands on the same string as you, and the string feels it.'),
      alsoThere('step-remembers', 'It remembers', 'lavender', 'sketch-remembers', 'A dot keeps its line, and a second one runs along where it has been.'),
      foundations('02-sampling-and-taps', 'forking-the-past', 'Forking the past', 'Three readings of your voice trail behind you while you are still speaking, and any of it can be kept.'),
      foundations('06-sound-takes-shape', 'the-potters-wheel-remembers', 'The potter’s wheel remembers', 'Sound presses into clay, and the clay stays pressed for longer than the sound lasts.'),
      { ...pureData('now-nobody-writes-the-phrase', 'Now nobody writes the phrase', 'coral', 'A path is there because you went that way, and fades when nobody does any more.', 'sitar-woven'), own: true },
      p5('each-remembers', 'Somebody', 'mint', 'somebody', 'Each cell keeps how it was treated, so one place knows you and its neighbours have only heard.'),
      p5('let-go', 'Let go', 'lavender', 'let-go', 'A memory gives the ground back what it was, long after.'),
    ],
  },
  {
    id: 'any-moment',
    title: 'Any moment, in any order',
    idea: 'Something that unfolds is held whole, and read wherever you like instead of from start to end.',
    places: [
      { page: ghosts, section: 'readers', does: 'A film is a place, and five readers walk about in it.' },
      { page: past, does: 'A ring holds the last few seconds of sound, and taps read it from different distances.' },
      { page: motion, does: 'A movement is a list of transformations, and five readers ask it for different moments.' },
      { page: motion, section: 'times', does: 'A creature is computed for whatever moment of its growth and its movement you ask for.' },
      { page: touch, section: 'cut', does: 'Carry a piece away from its hole, or slide its mark, and it shows another time.' },
      { page: motion, section: 'family', does: 'Each body says its sentence forward or back, and the middle one returns through its own past.' },
      openFrameworks('time-swap', 'Swap it yourself', 'coral', 'time-swap-it-yourself', 'Drag then or not yet onto now, and everything goes on from there.'),
      foundations('05-a-picture-made-of-many', 'time-is-not-one-place', 'Time is not one place', 'Six layers read one film at six different times, and a slow field decides which of them you see where.'),
      foundations('05-a-picture-made-of-many', 'paint-time', 'Paint time', 'A painting that is never shown says how far back each part of a film is read.'),
      max('what-follows-what', 'What follows what', 'blue', 'max-board', 'Pieces of a voice and of a dance lie on a board, and cords say what goes on to what.'),
    ],
  },
  {
    id: 'numbers-from-anywhere',
    title: 'Numbers from anywhere',
    idea: 'What shapes a picture can be written by a score, a hand or a sound.',
    places: [
      { page: form, section: 'instances', does: 'A score, a hand and you write the few numbers that shape three hundred cards.' },
      {
        href: 'https://github.com/MayaFlux/MayaFlux/blob/v0.6.1/docs/Getting_Started.md#a-first-program',
        title: 'The first program', guide: 'Getting Started', accent: 'blue',
        does: 'Four voices of noise shape a form and draw two hundred thousand particles to it, and the form plays back into them.',
      },
      { page: motion, section: 'family', does: 'Keys, a grammar, neighbours and a growing form all write the numbers a body is made of.' },
      openFrameworks('time-steer', 'Yours to steer', 'mint', 'time-yours-to-steer', 'Three handles say how strong what was, what is and what may come are, and the scene follows.'),
    ],
  },
  {
    id: 'what-may-come',
    title: 'What may come',
    idea: 'Something is worked out before it happens, and what is found there decides what will.',
    places: [
      openFrameworks('time-meet', 'When do they meet?', 'lavender', 'time-when-do-they-meet', 'Copies of five voices are run ahead by the hundred, and the ones that arrive together are the ones you hear.'),
      alsoThere('time-three', 'One person, three times', 'lavender', 'time-three-of-you', 'When a ball is about to hit, four copies of the scene try what could be done.'),
      openFrameworks('time-before', 'Before and after', 'amber', 'time-before-after', 'Dots show where a ball may go, and an earlier moment takes over when the present wears out.'),
      { page: motion, section: 'times', does: 'A creature is computed for any moment you ask for, and not only for the next.' },
      pureData('now-nobody-writes-the-phrase', 'Now nobody writes the phrase', 'coral', 'A sitar wanders with an appointment: it works back from sam, and goes only where it can still be home in time.', 'sitar-taala'),
    ],
  },
  {
    id: 'somebody-speaking',
    title: 'Somebody speaking',
    idea: 'A voice is recorded or still talking, and what it said becomes something to cut, hold, bend and put elsewhere.',
    places: [
      openFrameworks('time-sung', 'A sentence, sung', 'coral', 'time-sentence-sung', 'You say a sentence, and five of you sing it, stay on its vowels and wait for one another.'),
      alsoThere('time-switchboard', 'The switchboard', 'amber', 'time-switchboard', 'One begins your sentence, and whoever answers finishes it.'),
      openFrameworks('time-paint', 'Paint', 'rose', 'time-paint', 'Words are taken out of somebody’s line and said where you have painted them.'),
      { page: grains, does: 'A poem is cut where things begin, and told in the order of how its pieces sound.' },
      { page: grains, section: 'live', does: 'You say a phrase, and it comes back in pieces, the quietest first.' },
      { page: words, section: 'voice', does: 'Nobody speaks: a word asks for vowels, and five formants sing them.' },
      { page: ghosts, section: 'voice', does: 'A poem, as it is told, cuts the windows that two dances are seen through.' },
      { page: touch, section: 'voice', does: 'A reading shapes a body, and you can pull at it.' },
      foundations('02-sampling-and-taps', 'forking-the-past', 'Forking the past', 'What you say trails behind you, each reading of it a little longer ago.'),
    ],
  },
  {
    id: 'take-hold-of-it',
    title: 'Take hold of it',
    idea: 'What you see can be pulled, cut or dragged while it runs, and it goes on from what you did to it.',
    places: [
      openFrameworks('sheet-tears', 'A sheet that tears', 'rose', 'sheet-tears', 'Pull at a sheet and it comes forward, until it rips along the weave.'),
      alsoThere('time-wear', 'Wear it yourself', 'rose', 'time-wear-it-yourself', 'Rub a string thin and it tears, rub out the past and it cannot help any more.'),
      openFrameworks('time-back-and-forth', 'Back and forth', 'mint', 'time-back-and-forth', 'Drag the sheet, and whoever lies there is taken along and has to sing on from there.'),
      { page: touch, does: 'Parts of a picture are dropped into a frame, join when they meet and tear when pulled.' },
      { page: touch, section: 'bend', does: 'A painted sheet is bent by hand, and what is heard bends with it.' },
      { page: living, section: 'marble', does: 'Ink is combed through water that keeps moving.' },
      foundations('07-simulations-you-play', 'hands-on-the-fire', 'Hands on the fire', 'A flame follows your pointer, and the faster you drag the hotter it burns.'),
      { ...pureData('now-nobody-writes-the-phrase', 'Now nobody writes the phrase', 'coral', 'Carry a tone somewhere else while it sounds, and the music leans that way.', 'sitar-pulled'), own: true },
      max('one-sound-open-in-three-places', 'One sound, open in three places', 'blue', 'max-three', 'Press a piece in any of three windows, and you have it in the others.'),
      p5('cut-stone', 'Cut stone', 'blue', 'stones', 'Strike a stone, and it breaks, and what it held up comes down.'),
      p5('let-go-in-water', 'Let go in water', 'mint', 'water', 'Move your hand through a tank of ink, and the water takes the push.'),
    ],
  },
];
