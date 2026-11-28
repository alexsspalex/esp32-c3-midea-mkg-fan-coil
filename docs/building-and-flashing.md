# Building and flashing

## Hardware

TheHogNL [ESP32-C3 with RS485 modbus](https://www.tindie.com/products/thehognl/esp32-c3-with-rs485-modbus-and-optional-touch-tft/)
board (ESP32-C3-MINI-1): MAX485 with automatic direction control on GPIO20 (RX) / GPIO21 (TX),
connected to the fan coil's XYE (CCM) port at 4800 baud. Built as `esp32-c3-devkitm-1` with ESP-IDF.

First flash is over the native USB-C port (USB-Serial-JTAG, `/dev/cu.usbmodem*` on macOS); hold
BOOT (GPIO9) while plugging in if it doesn't show up.

## Checking a new ESPHome release

Compile with the release's Docker image before updating the builder. Put a device yaml and a
`secrets.yaml` in a folder and run:

```sh
docker run --rm -v "$PWD":/config esphome/esphome:<version> compile <name>-midea-fan-coil.yaml
```

The build fetches the packages and the component from GitHub, so it tests what is on `ref`. Read
the release notes' breaking changes (user and developer sections) too: the component uses ESPHome's
C++ API.

## Uploading

- Before uploading a build made outside the HA add-on, check that its `secrets.yaml` Wi-Fi matches
  the network the device is on (the `ESP Connected SSID` sensor); otherwise the unit comes back on
  its fallback access point.
- Check a flash by behavior or the `ESPHome Version` sensor, not by the compile time in Device Info:
  that only changes when `main.cpp` is recompiled.
- To try a branch on one unit, see the README (`ref` + `component_ref`).

## Recovery

- `captive_portal` also brings in ESPHome's web-server OTA: `http://<device-ip>/update` takes a
  firmware `.bin` without a password. It is the USB-free fallback when the native OTA fails, and
  anyone on the LAN can use it.
- To roll back, build with the previous ESPHome image and upload that binary
  (`esphome upload --file <firmware.bin> <device>.yaml`) or use `/update`.
- Last resort: USB, as for the first flash.
