# esp32-c3-midea-mkg-fan-coil
ESPHome Code for ESP32-C3 Boards with RS485 Modbus for Midea MKG Fan Coils

Based on [ESP32_Midea_RS485](https://github.com/Bunicutz/ESP32_Midea_RS485) by Bunicutz: the XYE
driver (`components/midea_mkg/esp32_midea_RS485.*`) started as a copy of that library and was adapted
for the MKG fan coils and ESPHome. MIT licensed, see [LICENSE](LICENSE).

Needs ESPHome 2026.x.

- `components/midea_mkg/` — the fan coil as an ESPHome external component (`midea_mkg` climate platform)
- `packages/common.yaml` — Wi-Fi, API, OTA, logger, web server, time
- `packages/fan-coil.yaml` — board, XYE bus (`uart:`), the climate entity and its sensors
- `packages/debug.yaml` — the `send_raw` action for sending raw XYE frames
- `example.yaml` — a device yaml: name, IP and the packages it uses. For building from the repo,
  copy it to `<name>-midea-fan-coil.yaml` per unit (gitignored); the HA add-on has its own copy, below
- `docs/` — protocol notes and how-tos: [MKG-300B vs MKG-250B](docs/MKG-300B-vs-MKG-250B.md),
  [raw XYE frames](docs/xye-raw-frames.md), [building and flashing](docs/building-and-flashing.md)

`secrets.yaml` needs `wifi_ssid`, `wifi_password`, `wifi_ap_password` and `api_password`
(the API encryption key; OTA uploads are encrypted with it too).

## Home Assistant ESPHome add-on

A device yaml in the add-on holds the unit's name and IP and loads the packages straight from GitHub;
`!secret` in them is looked up in the add-on's own `secrets.yaml`:

```yaml
substitutions:
  device_name: my-midea-fan-coil
  friendly_name: My Midea Fan Coil
  ip_address: 192.168.1.50
  default_gateway: 192.168.1.1
  subnet: 255.255.255.0

packages:
  fan_coil:
    url: https://github.com/rubentsirunyan/esp32-c3-midea-mkg-fan-coil
    ref: main
    files: [packages/common.yaml, packages/fan-coil.yaml, packages/debug.yaml]
    refresh: always
```

Leave `packages/debug.yaml` out of `files:` on a unit that doesn't need the `send_raw` action.
`refresh: always` fetches the repo on every build (the cached clone is used when GitHub can't be
reached).

To test a branch on one unit, set both `ref: <branch>` in its package and `component_ref: <branch>`
in its substitutions (the component is loaded separately, from `component_ref`).
## Tested units

### Elnur Gabarrón FGS40DC wall-mounted fan coil (rebranded Midea)

- **Unit:** Elnur Gabarrón FGS40DC, wall-mounted fan coil for aerothermal
  systems (https://www.elnur.es/producto/unidad-fancoil-fgs40dc-instalacion-mural-para-aerotermia/)
- **Controller:** ESP32-C3 + generic TTL-to-RS485 module (AYWHP, 3.3 V/5 V,
  automatic hardware flow control)
- **ESPHome:** 2026.11, running as a Home Assistant add-on
- **UART pins:** GPIO20 / GPIO21, 4800 baud (XYE bus)
- **Result:** working, with full control from Home Assistant

**Wiring**

| RS485 module | Fan coil terminal |
|--------------|-------------------|
| A            | Y                 |
| B            | X                 |
| GND          | not connected     |

**"FOR NET" board settings**
- DIP switch: both switches OFF
- Rotary address selector: 0

**Notes**
- The unit has X, Y, (E) terminals. The (E) terminal was left unconnected
  and communication works with only the A/B pair.
- No wall controller is needed. The wires already on X/Y/E are the unit's
  internal connection to the XYE port.
    refresh: always
```
