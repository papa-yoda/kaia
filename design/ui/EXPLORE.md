# Nebula + Vapor — light motion study

Open `explore.html`. This is a compact follow-up to the theme board: two themes only, no full screen set. Every sample is a real 128 × 64, 1-bit, blue-on-black frame; page chrome explains and switches states, while the device frames themselves contain only the allowed text.

## What changed from the first theme board

- Dropped Galaxy and Aether for this round.
- Nebula is now one quieter cloud with five fixed stars and a dark seam — fewer points, larger shapes, more black.
- Vapor rises in one broad curl, with soft stippling instead of separate wisps.
- Removed the `BLOKE` wordmark and all state labels from the device frames.
- Text-only states are pure black with no leftover artwork or badge.
- Added the clear → text and text → return transitions as frame strips.
- Playback is now a first-class object state.
- Visible wordmarks were removed from the older mockup pages and notes as well.

## State behaviour — same object throughout

| State | Nebula | Vapor |
|---|---|---|
| Idle | One cloud drifts around a dark seam (8 s loop). | One broad plume drifts up and curls back on itself (8 s loop). |
| Listening | The edges pull in; the bright core tightens as mic amplitude rises. | Louder sounds pull the plume into a denser curl. |
| Thinking | A dense fold moves back and forth through the cloud. | The top of the plume folds inward, then opens again. |
| Playback | Each sound spreads light outward from the core; the frame expands with level. | The plume fans outward as the sound gets louder. |
| Reply / errors / approval | Object is gone. Text only on pure black. | Same. |

The object is never swapped for a spinner/glyph. Listening, thinking, playback and idle are different parameter sets on the same `nebula()` / `vapor()` painter.

## Transitions

- **Object → text:** six steps at `k = 1, 0.82, 0.55, 0.28, 0.08, 0` on a 100 ms tick (≈ 10 fps). Nebula contracts to a point and dithers away; Vapor thins and lifts. The final black frame is fully empty. Only after that frame does the text appear.
- **Text → object:** the text frame disappears first, then one empty frame, then the same six steps run in reverse with the object expanding/gathering back in.
- Switching directly to `Not sent`, `Delivery unknown` or `Approval` also clears the object first; it does not paint text over the artwork.
- The frame strips under the main canvases show both directions at 1× for each theme.
- The return-to-idle trigger is intentionally unresolved. In this study the screen waits for **Return to idle**. The “Play sequence” control is a synthetic 2 s-per-step demo, not a product timing rule.

## 1-bit construction

- 128 × 64 native canvas, every pixel opaque `#000000` or `#148cff`; no grey, alpha or anti-aliasing. Enlarged by integer CSS scaling with `image-rendering: pixelated`.
- Nebula: 4 × 4 ordered dither against a moving density field; three overlapping bell-shaped bodies and a dark lane; five fixed single-pixel stars that appear only as the reveal completes.
- Vapor: one rising path with a broad middle and a curling tip. Overlapping soft sections form one density field. Ripples move up through it beneath a fixed dither pattern.
- Text: 5 × 7 bitmap glyphs drawn at 2× (10 × 14 px) on the same 1-bit plane.

## U8g2 / ESP32 notes

- Full framebuffer is 1024 bytes at 128 × 64. The browser maths is procedural and is **not** a proposed firmware implementation or a timing benchmark.
- The realistic path is precomputed 1-bit frames: one small tile/frame set per theme per state, or a compressed list of set pixels. Confirm flash and working RAM for the chosen number of frames before committing.
- A 100 ms tick is the design target, not a measured result. Measure frame selection plus `sendBuffer()` over the actual software-SPI panel wiring, then skip frames if needed rather than stalling mic capture, button polling or networking.
- Keep the text-only path trivial: clear the buffer, draw the message, send; the transition is the only place full-screen object frames are needed.
- Test the real OLED at 1× for dither shimmer, viewing angle and legibility.

## Open questions

- Real mic/audio level range and update rate (the prototype uses a 0–100 slider at 10 Hz).
- Exact frame budget and whether precomputed full frames fit in flash with audio buffers.
- When the object should return after text (button, reading timeout, conversation end) — deliberately deferred.
- Whether the five fixed Nebula stars should appear only on reveal or persist during idle.
- Real device text font/line layout still needs to be selected from U8g2 faces; the study uses a 5 × 7 prototype face.

## Current read

Nebula is the stronger candidate so far: it keeps the cosmic idea after becoming calmer, and inward listening versus outward playback reads more distinctly. Vapor has a single wide plume. At 1×, check that its curl stays visible as it gathers during listening.

Screenshots: `shots/explore-desktop.png`, `explore-listen.png`, `explore-thinking.png`, `explore-play.png`, `explore-reply.png`, `explore-mobile.png`, `explore-narrow.png`.
