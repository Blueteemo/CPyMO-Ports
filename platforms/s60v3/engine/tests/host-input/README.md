# S60v3 input regression

The original Python PyMO `Keyboard` keeps `_downs` separately from held state.
This regression exercises the same distinction through the S60 SDL backend and
the real configuration/list/movie UIs. Only SDL physical key state and the
external system player are controlled by test doubles. It is not a phone or
video-decoder compatibility test.

On a host with a C compiler, SDL 1.2 headers and `libSDL-1.2.so.0`:

```sh
mkdir -p /tmp/cpymo-test-output
bash platforms/s60v3/engine/tests/host-input/run.sh \
  /usr/include /tmp/cpymo-test-output
```

The include argument is the directory containing `SDL/SDL.h`. The runner creates
a private output directory, copies the existing fonts there and generates the
startup header from the unchanged canonical PNG. It never accesses real games.

For AddressSanitizer/UndefinedBehaviorSanitizer, set
`CPYMO_TEST_SANITIZERS=1`. In environments using ptrace, LeakSanitizer is not
supported; set `ASAN_OPTIONS=detect_leaks=0` there. This disables only leak
scanning, not bounds/use-after-free checks.

Covered behaviors:

- A complete down/up before the next update still produces one action.
- Consecutive identical taps and alternating directions retain their order.
- Numeric keypad/E63 aliases preserve their existing actions; duplicate OS
  key-downs are not additional physical presses.
- The first press is immediate, with the existing 500 ms / 50 ms repeat timing.
- A fresh queued action takes priority over a competing held-key repeat.
- 1000 queued taps survive buffer growth and circular-buffer reuse.
- Setting changes, confirmation, saving/reloading and cancel-on-release work.
- Modal, focus and actual movie-UI return boundaries discard pending actions.
- The in-game left softkey remains a menu action, including a short tap.

The native Symbian foreground callback additionally invokes the reset because
this SDL port does not emit `SDL_ACTIVEEVENT` on that path. Its source is rebuilt
by `sdl_exit_fix/build_sdl_exit_fix.py`; rebuild SDL when building this change.

Layout validation is separate from input tests: the existing host-backlog suite
was run against the base and changed trees with the same fonts/assets. All seven
generated BMP fixtures matched byte for byte (settings, save/load and history).
The existing startup-asset tests and SDL background/normal-exit tests also pass.
These checks do not replace physical-device latency measurements.
