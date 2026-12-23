# Vapor · Full screen mockups

Open `screens.html` directly in a browser with JavaScript enabled. No network is needed. Version tags mark planned milestones, not firmware support. The four boot stills and two composition samples are 1× references, not additional screens.

| Inventory | Screens |
| --- | ---: |
| Start and setup | 15 |
| Talk loop | 14 |
| Playback and reading | 6 |
| Menus and navigation | 20 |
| Secondary states | 8 |
| **Total** | **63** |

## From the old atlas

One set replaces the two directions. Names and version tags stay outside the display. The 16 object screens sample the same painter as `explore.html`:

- **Emerge:** power on, boot and wake. The boot strip shows black, two stages of the rising curl and idle.
- **Drift:** ready after connection, home and new conversation.
- **Gather:** listening tightens the curl with speech level.
- **Fold:** Wi-Fi connection, time sync, both agent checks, sending, transcribing and thinking sample different points in the same motion.
- **Fan:** playback spreads with audio level. Pause holds the playback pose at zero level. The headline returns after playback ends.

The 24 message screens and 21 list/detail screens use mixed-case 5×7 bitmap text on black. Short single-line results use double size. Lists retain their headers and items, with black text on a solid blue selection bar. No state badges, artwork, rules or progress marks remain. Sleep and inactivity are black.

Clear to black before switching between object and text. Keep “Not sent” distinct from “Delivery unknown”: check before repeating, never resend automatically. Pairing values and the QR placeholder are examples only.

## Open questions

- What triggers the return from a reply? How should home expose conversation, connection and battery details without overlaying the plume?
- Confirm paging, volume, menu movement and Back behavior. Decide how to present a scannable QR code under the text-only setup rule.
- Check the small face, dither and distinction between waiting, paused and idle on the physical OLED. These stills do not validate timing or hardware readability.
