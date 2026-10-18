# esp32-c3-midea-mkg-fan-coil
ESPHome Code for ESP32-C3 Boards with RS485 Modbus for Midea MKG Fan Coils

The fan coil is the `midea_mkg` climate platform, an ESPHome external component in
`components/midea_mkg` (needs ESPHome 2026.x). The repo yamls load it from the local folder;
a yaml elsewhere (e.g. the HA ESPHome add-on) can load it from GitHub:

```yaml
external_components:
  - source: github://rubentsirunyan/esp32-c3-midea-mkg-fan-coil@esphome-2026
    components: [midea_mkg]

uart:
  id: xye_uart
  rx_pin: GPIO20
  tx_pin: GPIO21
  baud_rate: 4800

climate:
  - platform: midea_mkg
    id: fan_coil
    name: None
    in_air_temperature:
      name: "In Air Temp"
    coil_a_temperature:
      name: "Coil A Temp"
    com_state:
      name: "Com State"
```

See [FINDINGS.md](FINDINGS.md) for the MKG-250B / MKG-300B protocol quirks.
