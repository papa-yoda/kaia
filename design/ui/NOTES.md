# OLED visual studies

Local, synthetic concept studies only. Open `compare.html` offline; choose a state, then A, B or a hybrid. Each option also opens independently. The controls on these pages are for review; the device has physical buttons, not touch. No firmware changes or hardware validation are implied.

See `atlas.html` for the low-fidelity screen inventory, proposed navigation paths and physical-button legends for both directions.

## Shared drawing contract

- 128 × 64 actual canvas pixels, black `#000000` or blue `#148cff` only; no alpha, antialiasing or in-grid glow. All geometry uses integer rectangles/pixels. The bezel and glow are page presentation, not OLED pixels. Standalone large view is 4× when room permits, then 3×/2× at narrower widths; the comparison uses 3×/2×. The 1× browser preview is not calibrated to physical size.
- A custom 5 × 7 uppercase bitmap glyph in a 6 × 10-style cell; the few doubled headlines are 10 × 14, 12-pixel advance. The samples are deliberately short; real replies need tested wrapping, pagination, glyph coverage, and first/last-character handling. Page indicators are examples, not functional page controls.
- 10 Hz timer; reduced motion freezes the current frame (also initialized from the system preference). The level slider is a synthetic stand-in for mic peak or audio output level. The simulated progress bar is not timing data. The sleep/wake sequence is illustrative; a real sleeping display remains off until a physical wake event.
- No automatic audio or retry: a later speaker plays only when requested. Previous cancels an in-progress recording; Talk release sends. “Not sent” and “Delivery unknown” are distinct; when uncertain, check before repeating. Later menu and lock details follow PRODUCT.md.

## A — Quiet signal

**Static frame:** a full-width word area, fine header rule, small top-edge activity marker; larger type where the message is short. Listening uses a full-width horizontal level field. Reply and critical errors use the full width for copy. A battery outline in home is illustrative.

| State | Static frame | Changes at 10 Hz |
|---|---|---|
| Boot | Small star, line | Line grows over 40 frames, then loops (4 s). |
| Wi-Fi / time sync | Connection title and status | Top marker steps every 3 frames, repeating every 9 (0.9 s). |
| Ready | Hold Talk, star, battery | Same top marker. |
| Listening | LISTENING, level bars, release and cancel hints | Fourteen bars shift through a level-scaled 14-value pattern every frame (1.4 s); marker also moves. |
| Sending / transcribing / thinking | Named phase, wait copy | Top marker. It is activity, not percentage. |
| Reply | ALL SET, two answer lines, 1/2 | Small dot travels 20 positions (2 s); words remain stable. |
| Playing | Headline, bars, progress, pause cue | Level bars as above; simulated progress repeats at 100 frames (10 s). |
| Approval | Attention, approval needed, check agent | Top marker. |
| Not sent / delivery unknown / cancelled | Explicit status and appropriate action or outcome | Top marker; no cheerful character. |
| Locked / airplane / low battery | State and consequences or charge instruction | Top marker. |
| Sleep / wake | Black, then WAKE and button copy | 30 frames black + 20 frames wake (5 s illustrative loop). |
| Menu / conversations | Two example items and button hint | Top marker. |

**Trade-off:** Most generous text space and least character. The 2× heading costs vertical space; long status titles revert to the small font.

## B — Little orbit

**Static frame:** a 38-ish-pixel-wide dotted orbit and crescent on the left; short stacked status words on the right; a bottom hint line. For the reply, approval, and serious errors, the orbit disappears and the message takes the full width.

| State | Static frame | Changes at 10 Hz |
|---|---|---|
| Boot | Crescent, orbit and starting | Satellite moves around 40 sampled positions (4 s). |
| Wi-Fi / time sync | Orbit at left, connection stage at right | Same 40-frame orbit. |
| Ready | Orbit, ready, hold Talk, sample status footer | Same orbit. |
| Listening | Orbit, listening and release hint; six level bars | Satellite orbits; bar height changes with the externally supplied level. |
| Sending / transcribing / thinking | Orbit plus phase label | Satellite orbits; not a percentage. |
| Reply | Full-width answer and 1/2 | Dot travels 20 positions (2 s); words stay fixed. |
| Playing | Orbit, headline, hold Next, pause cue and progress | Satellite orbits; bars follow level; simulated progress repeats every 100 frames (10 s). |
| Approval / not sent / delivery unknown | Full-width serious message | Single pixel shifts one row every 20 frames (4 s cycle). |
| Cancelled / locked / airplane / low battery | Orbit plus short state and consequence | Satellite orbits. |
| Sleep / wake | Black, then wake with orbit | 30 frames black + 20 frames wake (5 s illustrative loop). |
| Menu / conversations | Full-width example rows and button hint | Static; no status change is implied. |

**Trade-off:** More companion-like and immediately recognizable in active states, but the right column fits only about 13 small glyphs per line. Long or safety-critical messages must take over the whole frame.

## Firmware feasibility and open checks

- U8g2 full framebuffer: 128 × 64 / 8 = 1,024 bytes for pixels, excluding library, strings and other allocations. Each 10 Hz full-frame send transfers at least 10,240 payload bytes/s plus controller commands and software-SPI overhead. No claim is made about measured frame time, available RAM, power, or audio interference.
- Primitives: bitmap font or vetted equivalent; integer rectangles, horizontal lines, one-pixel points; B can use a precomputed satellite-coordinate lookup and crescent bitmap instead of trigonometry and per-frame circle testing. Mic/audio peaks should be sampled and smoothed outside drawing; keep event timing independent of display rendering.
- Existing firmware uses U8g2 software SPI and full-buffer `sendBuffer()` for the 128×64 SSD1309 OLED (2.42-inch; the earlier Inland 1.3-inch SH1106 was the same resolution). Full redraw is simplest; investigate U8g2 partial-update support for this exact SSD1309 configuration rather than assuming partial transfers work. Benchmark actual worst-case draw + transfer with microphone streaming, Wi-Fi, and (later) playback; skip frames rather than block capture or buttons.
- Resolve on real hardware: blue OLED legibility and brightness at actual viewing distance; small type and contrast under ambient light; button discoverability; battery/connection semantics and actual telemetry; motion comfort; scroll/page behavior; correct audio-level and playback-duration sources; screen-off and wake behavior. No speaker is present yet. Approximate timing and desktop pixels are not evidence of physical performance.
