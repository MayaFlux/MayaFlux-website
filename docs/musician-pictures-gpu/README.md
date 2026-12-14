# Play a picture, on the graphics card

The patches variation of the "Play a picture" card (`/personas/musician_starting/pictures/`) as a compute shader. It is kept here, outside `src/content`, so the site does not render it. The page shows the processor version.

| File | What it is |
| --- | --- |
| `voices_gpu.hpp` | The program that renders on the graphics card, as a complete `user_project.hpp`. |
| `voices.comp` | The shader it loads. Save it as `data/shaders/voices.comp` in the Weave project. |
| `voices_switch.hpp` | Both paths in one program. `on_gpu` at the top of `compose()` chooses. Useful for hearing whether a crackle comes from the shader or the timing. |

How it works: the patches become a table, one row per voice. A compute shader makes one thread per sample, adding up every voice that sounds at that moment, through `AudioContextProcessor` with a `WordPairExecutionContext`. Each block is made just before the device needs it, from the position of the audio clock, so a block made twice is the same block. For that to hold, the graphics loop has to make more blocks than the device plays, which is why `settings()` asks for a block of 1024 samples and a frame rate target of 240.

Known: an occasional block is still repeated (8 of 950 in one run), which is the slight crackle. The processor version has none.

The generator is `planning/projects/musician_images/entries/page.py`, which rewrites these files from the programs it holds.
