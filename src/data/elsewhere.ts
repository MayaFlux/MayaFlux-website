/** Ideas that more than one study works with, and where each does. Titles, links, stills and sound are read from the studies. */

export interface Place {
  /** Guide entry id of a study, such as personas/visual/influence. */
  page?: string;
  /** Variation key. Omit for the study's opening. */
  section?: string;
  /** What this place demonstrates of the thread. */
  does: string;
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

const familiar = (anchor: string, title: string, does: string): Place => ({
  href: `/personas/musician_starting/familiar/#${anchor}`, title, guide: 'Musician guide', accent: 'mint', does,
});

export const threads: Thread[] = [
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
    ],
  },
  {
    id: 'a-rule-keeps-going',
    title: 'A rule that keeps going',
    idea: 'A rule is given a start and then carries on by itself, and you can reach in while it runs.',
    places: [
      { page: words, does: 'A grammar, first invented to describe how plants grow, rewrites a word that plays a body.' },
      { page: words, section: 'systems', does: 'Flocks, weather and coupled maps each run their own rule, and a word chooses which to push.' },
      { page: form, does: 'A rule that calls itself grows a plant, and a garden is a list of places.' },
      { page: vision, section: 'fireflies', does: 'Your crystal comes apart into lights that nudge one another into step.' },
      { page: vision, section: 'liquid', does: 'Pieces held by springs tear, heal and fuse under one rule.' },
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
    ],
  },
  {
    id: 'numbers-from-anywhere',
    title: 'Numbers from anywhere',
    idea: 'What shapes a picture can be written by a score, a hand or a sound.',
    places: [
      { page: form, section: 'instances', does: 'A score, a hand and you write the few numbers that shape three hundred cards.' },
      {
        href: 'https://github.com/MayaFlux/MayaFlux/blob/v0.6.0/docs/Getting_Started.md#a-first-program',
        title: 'The first program', guide: 'Getting Started', accent: 'blue',
        does: 'Four voices of noise shape a form and draw two hundred thousand particles to it, and the form plays back into them.',
      },
    ],
  },
];
