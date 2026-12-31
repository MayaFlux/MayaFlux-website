/** What the landing page plays: a few works from the guides, each asked as a question and answered by its program. */
export interface Question {
  id: string;
  ask: string;
  accent: string;
  /** Which guide asks it. */
  guide: string;
  href: string;
  /** What is seen or heard, for the line under it. */
  answer: string;
  film: { src: string; poster: string; alt: string };
}

export const questions: Question[] = [
  { id: 'sheet', ask: 'Can one sheet of cloth be the picture and the sound?', accent: 'amber',
    guide: 'openFrameworks guide', href: '/onboarding/openframeworks/#a-sheet-seen-and-heard',
    answer: 'How the sheet moves is what you see and what you hear. Pulled too far, it tears both.',
    film: { src: '/video/home/sheet.mp4', poster: '/images/home/sheet.jpg',
      alt: 'A sheet of pale linen pulled forward until it splits along the weave, loose threads curling in the gaps' } },
  { id: 'voice', ask: 'Can I take hold of a voice?', accent: 'lavender',
    guide: 'visual artist guide', href: '/personas/visual_artist_starting/touch/#touch-voice',
    answer: 'Each limb is a sixth of a second of a reading of Jabberwocky. Carry one, and you move where and when it is heard.',
    film: { src: '/video/home/voice.mp4', poster: '/images/home/voice.jpg',
      alt: 'A reading cut into grains, shown in two editors, as points in a space, and as one body of many short limbs in red, orange, yellow and magenta. Runs of limbs fuse into a pierced shell, and it bursts into limbs again' } },
  { id: 'taala', ask: 'What if the strings shape the reed that wakes them?', accent: 'coral',
    guide: 'Pure Data guide', href: '/onboarding/pure_data/#sympathy',
    answer: 'Draw a phrase into the round, and it comes back every time. In the space you leave, the sitar finds its own way to it.',
    film: { src: '/video/home/taala.mp4', poster: '/images/home/taala.jpg',
      alt: 'Nine level strands with a phrase drawn on them in bright steps and said three times, while amber lines wander in the space before it. Ragas and taalas are ticked in lists at either side' } },
  { id: 'paper', ask: 'Can the controls be part of the picture?', accent: 'blue',
    guide: 'visual artist guide', href: '/personas/visual_artist_starting/touch/#touch-bend',
    answer: 'A line painted on the sheet is seen and heard. Bending the sheet changes both.',
    film: { src: '/video/home/paper.mp4', poster: '/images/home/paper.jpg',
      alt: 'A sheet of paper standing in the dark with faders and buttons painted round its edges. Coloured lines are drawn on it, and it folds, ripples and bursts into small squares that drift home' } },
];
