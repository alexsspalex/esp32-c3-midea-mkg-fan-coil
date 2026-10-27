# esp32-c3-midea-mkg-fan-coil
ESPHome Code for ESP32-C3 Boards with RS485 Modbus for Midea MKG Fan Coils

Needs ESPHome 2026.x.

- `components/midea_mkg/` — the fan coil as an ESPHome external component (`midea_mkg` climate platform)
- `packages/common.yaml` — Wi-Fi, API, OTA, logger, web server, time
- `packages/fan-coil.yaml` — board, XYE bus (`uart:`), the climate entity and its sensors
- `packages/debug.yaml` — the `send_raw` action for sending raw XYE frames
- `*-midea-fan-coil.yaml` — one per unit: name, IP and the packages it uses (for building from the
  repo; the HA add-on has its own copy, below)

The repo is private, so the component and the packages are fetched with a GitHub token
(`github_token` in `secrets.yaml`; a fine-grained token with read-only Contents access to this repo).
`secrets.yaml` also needs `wifi_ssid`, `wifi_password`, `wifi_ap_password` and `api_password`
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
    username: rubentsirunyan
    password: !secret github_token
    files: [packages/common.yaml, packages/fan-coil.yaml, packages/debug.yaml]
    refresh: always
```

Leave `packages/debug.yaml` out of `files:` on a unit that doesn't need the `send_raw` action.
`refresh: always` fetches the repo on every build (the cached clone is used when GitHub can't be
reached).

To test a branch on one unit, set both `ref: <branch>` in its package and `component_ref: <branch>`
in its substitutions (the component is loaded separately, from `component_ref`).

See [FINDINGS.md](FINDINGS.md) for the MKG-250B / MKG-300B protocol quirks.
