# Sending raw XYE frames

`packages/debug.yaml` adds a Home Assistant action `esphome.<device_name>_send_raw` (dashes in the
device name become underscores). It takes `frame`: hex bytes 0–12, spaces optional. Byte 0 is forced
to `0xAA`, and byte 13 (`0xFF` − byte 1), byte 14 (CRC) and byte 15 (`0x55`) are filled in.

Developer tools → Actions:

```yaml
action: esphome.my_midea_fan_coil_send_raw
data:
  frame: "aa c3 00 00 80 00 88 80 18 00 00 00 00"   # set: Cool, fan auto, 24 °C
```

The device logs the frame it sent and the reply at INFO:
`Sent: …` / `Recv: … (com state N)`.

Leave `debug.yaml` out of a unit's `files:` when it isn't needed.

## Frames

| Byte | Query (`0xC0`) | Set (`0xC3`) |
|---|---|---|
| 0 | `0xAA` | `0xAA` |
| 1 | `0xC0` | `0xC3` |
| 2, 3 | unit id, master id (`00 00`) | same |
| 4, 5 | `0x80` (from master), master id | same |
| 6–12 | `00` | mode, fan, temp, byte 9, 10, 11, 12 — see [MKG-300B-vs-MKG-250B.md](MKG-300B-vs-MKG-250B.md) |

`0xCC` / `0xCD` are lock / unlock; the MKG doesn't need unlock to accept set frames.

## Reply (32 bytes)

| Offset | Field |
|---|---|
| `0x00` / `0x1F` | `0xAA` / `0x55` |
| `0x02` | `0x80` (to master) |
| `0x07` | capabilities: `0x10` swing, `0x80` external temp (MKG: `0x14`) |
| `0x08` | mode (same codes as the set frame) |
| `0x09` | fan |
| `0x0A` | set temperature, °C |
| `0x0B` | room (T1) temperature, `(x − 0x30) / 2` °C |
| `0x0C` | coil (T2A) temperature, same encoding |
| `0x11` | echo of set-frame byte 9 (timer) |
| `0x14` | mode flags; bit `0x04` = louver swinging |
| `0x15` | operating flags: `0x04` water pump, `0x80` locked |
| `0x16`–`0x17` / `0x18`–`0x19` | error / protection flags |
| `0x1A` | CCM communication error flags |
| `0x1E` | CRC |

## Com State sensor

`0` = reply parsed, `1` = no or invalid reply (bad CRC/header), `2` = data arrived but no
`0xAA … 0x55` frame was found in it.
