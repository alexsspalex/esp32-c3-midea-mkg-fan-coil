# Midea MKG-300B vs MKG-250B over XYE

The two models look identical but answer the XYE `0xC3` set frame differently, and neither follows
the layout the original library used (byte 9 = mode flags, bytes 10/11 = timers, `0x80` = no timer).
Found in 2026-10 with raw frames (see [xye-raw-frames.md](xye-raw-frames.md)) on one unit of each model.

## Set frame bytes as the MKG reads them

| Byte | Meaning |
|---|---|
| 6 | mode: `0x00` off, `0x81` fan, `0x82` dry, `0x84` heat, `0x88` cool |
| 7 | fan: `0x80` auto, `0x01` high, `0x02` medium, `0x04` low |
| 8 | set temperature, °C (17–32) |
| 9 | **a timer**, not mode flags: echoed in reply byte `0x11`; `0x80` = no timer |
| 10, 11 | must be `0x00` (see below) |
| 12 | louver code: `0x47` swing, `0x46` stop (MKG-250B only, together with byte 9 = `0x80`) |

Upstream's PR #12 (2026-01) also moved the timer to byte 9, which fits this.

## Differences

| | MKG-300B | MKG-250B |
|---|---|---|
| Bytes 10/11 = `0x80` | accepted, but a set frame **turns it off while the louver swings** | **refuses to power on** from Off; turned off once while swinging |
| Bytes 10/11 = `0x00` | power-on, all settings, stays on while swinging | same |
| Time bits in byte 9 | unit goes to standby (Off) | running unit starts a countdown |
| Swing over XYE | **not possible** (tried byte 9/10/11/12 variants). IR-started swing is reported, and any set frame stops it | byte 9 `0x80` + byte 12 `0x47` swing / `0x46` stop |
| Swing reported in | reply `0x14` bit `0x04` | reply `0x14` bit `0x04` |
| Louver positions `0x41`–`0x45` | — | accepted, but the louver doesn't move (the remote only has swing on/stop) |
| Bytes 9/12 = `0x00` | clears a timer, stops IR swing | clears a timer, **stops swing** |
| Louver code in a power-on frame | — | power-on refused |
| Reply to a set frame | state **after** the command | state **before** the command |

MKG-250B from Off, bytes 10/11: `80/80`, `80/00`, `00/80` → refused; `00/00` → Cool and Heat power on
and stay on, no Unlock (`0xCD`) needed. While Off it still applies other fields (a set temperature in
an Off frame shows up on the next query); only power-on is refused.

The old firmware's swing bit `0x04` in byte 9 was a timer bit: it turned the MKG-300B off on a
temperature change, sent whenever the unit reported its louver flag (which the 300B raises briefly
after power on/off).

## Both models

- Capabilities (reply byte 7) = `0x14`: swing (`0x10`) but no external temperature (`0x80`), so a
  `0xC6` Follow-Me frame is unlikely to work. Untested; try it with `send_raw` before relying on it.
- No known bit in the set frame silences the beep; muting it is a hardware job.
- The MKG-300B sometimes sends 33 bytes (the 32-byte reply plus a junk byte). The receiver scans for
  the `0xAA … 0x55` frame instead of requiring an exact length.
- A unit that beeps but stays off is most likely the 250B refusing power-on (bytes 10/11, or a louver
  code in the power-on frame), not network control disabled on the unit's address board.

## How the firmware handles it (one build for both)

- Bytes 10/11 are always `0x00`.
- Bytes 9/12 are `0x00` unless swing changes or is on; then `0x80` + `0x47`/`0x46` in every frame
  (the 250B stops swinging on `0x00`). Never on a unit that is Off.
- On the 300B the swing control only shows IR-started swing; switching it on does nothing.
- Temperature/fan/swing changes query the unit first and keep the mode it is actually in (HA's copy
  can be a poll old, e.g. right after IR power-on), except within 5 s of a mode command.
- The reply to a set frame is not published; the unit is re-polled 1.5 s later. Polling is every 5 s.
- No louver positions and no Auto mode; a unit put into Auto by its remote shows as heat_cool.
