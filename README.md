# Viktor89 Adventure

Chase the chain of 15 digits with a little rooftop robot. The highlighted slots show
which positions you have collected. Each time the tail gets away, one missing digit
returns. The game creates a fictional number locally using a Luhn check digit.
It never reads a phone identifier or uses the network.

- Press the centre key or 5 to play, grab nearby digits, resume or play again.
  The grab meter refills in 2.3 seconds.
- Move with the arrows or 2, 4, 6, 8. Use 1, 3, 7, 9 for diagonals.
- The left softkey pauses or resumes. The right softkey exits.
- Press Star (`*`) to switch the optional chase music on or off for this session.
- Press 0 to mute or unmute music and effects for this session.

The game starts with effects only. With music enabled, an original two-bar
loop plays during the chase. Short cues mark the start,
grab, catch, digit regrowth, pause, resume and victory. A catch takes priority
over the grab sound. A background worker generates mono PCM in C and stops
when the game leaves the foreground. With music off, each effect releases
the stream when it ends. The game checks for playing or paused tracks before
starting a stream.

The game advances in 100 ms ticks before input and on foreground timer events.
It catches up after brief delays and skips gaps longer than 500 ms. Pausing
stops the timer and resuming starts a fresh interval. The original
240 × 246 playfield shrinks to fit smaller panels. Captions follow the system
language for Russian and default to English elsewhere. On 132 × 176 screens,
the game draws 5 × 7 bitmap captions, all 15 slots and the counters directly
at panel resolution after shrinking the scene. The bar next to 5 shows grab
readiness.

## Build and check

From this directory with an ARM GNU toolchain and a built FW89 SDK, run

```sh
export FW89_SDK=/workspace/FW89/build/sgold2-240x320/sdk
python3 /workspace/FW89/tools/sdk/fw89pkg.py build .
python3 /workspace/FW89/tools/sdk/fw89pkg.py check viktor89-adventure.pkg89
```

Open the package in Files to run or install it. To check the game logic and
bilingual renderer with a host C compiler, run

```sh
mkdir -p build
cc -std=c17 -Wall -Wextra -Werror -Isrc src/game.c src/draw.c tests/test.c -o build/test
build/test
cc -std=gnu17 -Wall -Wextra -Werror -Isrc -idirafter "$FW89_SDK/include" \
    src/music.c src/sound.c tests/audio.c -o build/audio
build/audio
```

The second test uses simulated SDK playback and worker callbacks to check
the optional loop, effects-only playback, mute, partial writes, cancellation and stream cleanup.

## Credits

Adapted from the MIT-licensed 7cmOS project in `native/viktor89-adventure`.
The robot is drawn in C. The compact bitmap font comes from the MIT-licensed
FW89 Viktor89 3D port. The included caption masks were made with Open Sans
Semibold (see OFL-opensans.txt). Rebuilding them is optional and requires Pillow.

```sh
python3 tools/captions.py /workspace/7cmOS/assets/fonts/ui/opensans-600.ttf src/captions.h
```
