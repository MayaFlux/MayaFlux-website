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

const openFrameworks = (anchor: string, title: string, accent: string, does: string): Place => ({
  href: `/onboarding/openframeworks/#${anchor}`, title, guide: 'Coming from openFrameworks', accent, does,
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
      openFrameworks('marsh-closes', 'A marsh that closes in', 'lavender', 'A hundred and forty creatures sense one another and you, and come nearer while they are dark.'),
      { page: touch, does: 'Parts join when they meet and tear when pulled, and each works on what the one before it made.' },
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
      openFrameworks('sheet-heard', 'A sheet, seen and heard', 'coral', 'How a sheet of cloth moves is what you see and what you hear, and tearing it tears both.'),
      { page: ghosts, section: 'voice', does: 'A poem, as it is told, cuts the windows that two dances are seen through.' },
      { page: touch, section: 'bend', does: 'A painted line is seen on a sheet and heard as a filter, and bending the sheet changes both.' },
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
      openFrameworks('marsh-voices', 'Six voices in a marsh', 'mint', 'Six reed horns pass one written melody between them.'),
      { page: motion, section: 'family', does: 'Five voices, each with its own harmonics and echo, read aloud the sentences their bodies are made of.' },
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
    ],
  },
];
