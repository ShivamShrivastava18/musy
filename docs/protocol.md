# Musy BLE protocol

Musy is a BLE peripheral named **Musy**. The phone app connects to it, subscribes to
TX, and writes short text messages to RX.

| What | UUID | Properties |
|---|---|---|
| Service | `6d757379-0000-4c7a-9a39-1d2b3c4d5e60` | |
| RX (phone to Musy) | `6d757379-0001-4c7a-9a39-1d2b3c4d5e60` | write, write without response (encrypted) |
| TX (Musy to phone) | `6d757379-0002-4c7a-9a39-1d2b3c4d5e60` | notify, read |

RX writes need an encrypted link, so the first connection asks to pair (no PIN). Set
`BLE_REQUIRE_PAIRING 0` in `firmware/src/config.h` to turn that off while testing.

## Message format

Each write is one message, UTF-8, at most 244 bytes. The first field is a one-letter
type, and fields are separated by the ASCII unit separator `0x1F` (shown as `|` below).
Empty trailing fields can be left out.

Text is drawn with Latin-1 fonts. Characters outside Latin-1 show as `?`, so the app
should transliterate titles (Android: `Transliterator.getInstance("Any-Latin; Latin-ASCII")`).

## Phone to Musy

| Type | Fields | Example | Notes |
|---|---|---|---|
| `M` | title, artist, position s, duration s, playing 0/1 | `M\|Night Local\|Kabir Rao\|102\|238\|1` | Send on track change and play/pause. Musy counts the position forward on its own. |
| `P` | position s, playing 0/1 | `P\|130\|1` | Optional resync after a seek. |
| `V` | volume 0-100 | `V\|70` | Send after any volume change. Musy shows a popup when it changes. |
| `N` | maneuver, distance m, road, minutes left, metres left, arrival | `N\|left\|350\|Sector 18 Rd\|12\|4200\|20:38` | Send every time the distance changes. |
| `E` | | `E` | Navigation ended. |
| `T` | unix time s (UTC), timezone offset min, battery % | `T\|1797605760\|330\|82` | Send on connect and every few minutes. |
| `B` | battery % | `B\|81` | |
| `G` | app, sender, text | `G\|WhatsApp\|Rohan\|Reached? Call me` | Shown for 5 s. |
| `A` | state, text | `A\|3\|Playing Kesariya` | Voice ask: 0 idle (close), 1 listening, 2 thinking, 3 answer. |

### Maneuvers

`straight`, `depart`, `continue`, `merge`, `left`, `right`, `slight-left`, `slight-right`,
`keep-left`, `keep-right`, `fork-left`, `fork-right`, `ramp-left`, `ramp-right`,
`sharp-left`, `sharp-right`, `uturn` (drawn turning right), `uturn-left`, `uturn-right`,
`roundabout` or `roundabout:N` (N = exit number), `arrive`. Anything else shows a
straight arrow.

## Musy to phone (notifications on TX)

| Message | When |
|---|---|
| `H\|musy\|0.1.0` | Right after the phone subscribes. |
| `R` | Right after `H`. The phone should send `T`, `V`, `M` and, if routing, `N`. |
| `K\|play` | PLAY tapped (toggle play/pause). |
| `K\|next`, `K\|prev` | NEXT / PREV pressed. |
| `K\|vol+`, `K\|vol-` | Volume keys, repeats while held. The phone changes the media volume and sends `V`. |
| `K\|ask` | PLAY held for 0.6 s: start voice input. |
| `K\|ask-end` | PLAY released after a hold. |

MODE is handled on the device and sends nothing.

## Trying it without the app

1. Install nRF Connect on the phone, scan, connect to **Musy** and accept pairing.
2. Enable notifications on TX. You should get `H|musy|0.1.0` and `R`.
3. Write to RX as hex. `M` + `1F` + `Hi` is `4D 1F 48 69`, which shows a song called "Hi".
