# S60v3 input regression

The backend retains physical key-down **and** key-up transitions in order.
It delivers one transition per update, including release-only updates, rather
than mixing a queued press with SDL's final state at the end of a pump. The
first direction press is immediate; holds retain the original 500 ms / 50 ms
repeat timings. Widget layouts, fonts, assets and key mappings are unchanged.

On a host with a C compiler, SDL 1.2 headers and `libSDL-1.2.so.0`:

```sh
mkdir -p /tmp/cpymo-test-output
bash platforms/s60v3/engine/tests/host-input/run.sh \
  /usr/include /tmp/cpymo-test-output
```

The include argument contains `SDL/SDL.h`. Output is private to the run; tests
use the unchanged fonts/startup image and never open actual games/user saves.
For ASan/UBSan set `CPYMO_TEST_SANITIZERS=1`. Only if the host cannot run
LeakSanitizer, use `ASAN_OPTIONS=detect_leaks=0` (other checks remain enabled).

## Covered behavior

- Short, repeated and opposite-direction taps, numeric/E63 aliases, overlapping
  aliases, duplicate OS key-downs, 1000 queued taps and original repeat timing.
- Real configuration UI adjustment/confirmation, persistence and reloading.
- Real release-driven selection updater: observed OK-down, then OK-up before
  Down, confirms row 0; the opposite order confirms row 1. Complete short OK
  taps work, and two taps yield independent releases to the real textbox reader.
- Physical short cancel cancels on release. Dialogue cancel-to-OK retains press
  and release edges. The short in-game left softkey opens the menu on release.
- Actual SDL pending key records posted before native loss/regain are discarded
  before delivery; unrelated events and fresh navigation/confirmation survive.
- Modal, focus and movie resets quarantine held keys beyond the repeat delay.
  A real key-up rearms the key without triggering a release action.
- Focus loss/regain cannot synthesize confirmation, cancel or shortcut releases.
  Snapshots carry an input epoch; engine updates stop while input is inactive.
- The actual movie UI returns to its parent without carrying pending or held
  input across the player boundary.

## Native integration

`main.c` respects rejected events before processing selector shortcuts. Native
Symbian foreground notifications call `cpymo_s60_input_focus`, because this SDL
port does not emit `SDL_ACTIVEEVENT` on that path. Reset drains keyboard events
without recursively pumping native events. Rebuild SDL with
`sdl_exit_fix/build_sdl_exit_fix.py`. Synthetic Fn+0 supplies a complete down/up
pair and follows the same ordered path as physical keys.

Host tests execute the backend and consumers with controlled SDL hardware state
and system-player results. They do not execute Symbian's Window Server; E63
acceptance is a separate device check.
