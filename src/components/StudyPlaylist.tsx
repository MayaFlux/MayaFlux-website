import { useRef, useState, type MouseEvent } from 'react';
import { flushSync } from 'react-dom';

interface Recording {
  title: string;
  src: string;
  label: string;
}

interface Props {
  recordings: [Recording, ...Recording[]];
}

export default function StudyPlaylist({ recordings }: Props) {
  const [selected, setSelected] = useState(0);
  const [playbackFailed, setPlaybackFailed] = useState(false);
  const playerRef = useRef<HTMLAudioElement>(null);
  const recording = recordings[selected];

  function chooseRecording(event: MouseEvent<HTMLAnchorElement>, index: number) {
    const player = playerRef.current;
    if (!player || event.button !== 0 || event.metaKey || event.ctrlKey || event.shiftKey || event.altKey) return;

    event.preventDefault();
    // Update the source before attempting playback within the user's click or keypress.
    flushSync(() => {
      setPlaybackFailed(false);
      setSelected(index);
    });
    void player.play().catch((error: unknown) => {
      if (error instanceof DOMException && error.name === 'AbortError') return;
      if (player.getAttribute('src') === recordings[index].src) setPlaybackFailed(true);
    });
  }

  function pauseOtherPlayers() {
    setPlaybackFailed(false);
    for (const player of document.querySelectorAll<HTMLAudioElement>('audio[data-study-playlist]')) {
      if (player !== playerRef.current) player.pause();
    }
  }

  return (
    <div className="study-playlist">
      <p className="study-playlist__current" aria-live="polite">{recording.title}</p>
      <audio ref={playerRef} controls preload="none" src={recording.src} aria-label={recording.label}
        data-study-playlist="" onPlay={pauseOtherPlayers} onError={() => setPlaybackFailed(true)} />
      {playbackFailed && (
        <p className="study-playlist__error" role="status">
          Playback could not start. <a href={recording.src}>Open the recording</a>.
        </p>
      )}
      <details className="study-playlist__recordings" open>
        <summary>Choose a recording <span>({recordings.length})</span></summary>
        <ul>
          {recordings.map(({ src, title }, index) => (
            <li key={src}>
              <a href={src} onClick={(event) => chooseRecording(event, index)}
                aria-current={selected === index ? 'true' : undefined}>{title}</a>
            </li>
          ))}
        </ul>
      </details>
    </div>
  );
}
