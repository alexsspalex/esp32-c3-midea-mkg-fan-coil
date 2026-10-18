import esphome.codegen as cg
from esphome.components import climate, sensor, uart
import esphome.config_validation as cv
from esphome.const import (
    DEVICE_CLASS_TEMPERATURE,
    STATE_CLASS_MEASUREMENT,
    UNIT_CELSIUS,
)

DEPENDENCIES = ["uart"]
AUTO_LOAD = ["sensor"]

CONF_IN_AIR_TEMPERATURE = "in_air_temperature"
CONF_COIL_A_TEMPERATURE = "coil_a_temperature"
CONF_COM_STATE = "com_state"

midea_mkg_ns = cg.esphome_ns.namespace("midea_mkg")
MideaMkgClimate = midea_mkg_ns.class_(
    "MideaMkgClimate", climate.Climate, cg.PollingComponent, uart.UARTDevice
)

TEMPERATURE_SCHEMA = sensor.sensor_schema(
    unit_of_measurement=UNIT_CELSIUS,
    accuracy_decimals=0,
    device_class=DEVICE_CLASS_TEMPERATURE,
    state_class=STATE_CLASS_MEASUREMENT,
)

CONFIG_SCHEMA = (
    climate.climate_schema(MideaMkgClimate)
    .extend(
        {
            cv.Optional(CONF_IN_AIR_TEMPERATURE): TEMPERATURE_SCHEMA,
            cv.Optional(CONF_COIL_A_TEMPERATURE): TEMPERATURE_SCHEMA,
            # 0 = OK, 1 = no or invalid reply, 2 = no frame found in the received data
            cv.Optional(CONF_COM_STATE): sensor.sensor_schema(accuracy_decimals=0),
        }
    )
    .extend(cv.polling_component_schema("5s"))
    .extend(uart.UART_DEVICE_SCHEMA)
)

FINAL_VALIDATE_SCHEMA = uart.final_validate_device_schema(
    "midea_mkg",
    baud_rate=4800,
    require_tx=True,
    require_rx=True,
    data_bits=8,
    parity="NONE",
    stop_bits=1,
)


async def to_code(config):
    var = await climate.new_climate(config)
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)

    if conf := config.get(CONF_IN_AIR_TEMPERATURE):
        cg.add(var.set_in_air_temperature_sensor(await sensor.new_sensor(conf)))
    if conf := config.get(CONF_COIL_A_TEMPERATURE):
        cg.add(var.set_coil_a_temperature_sensor(await sensor.new_sensor(conf)))
    if conf := config.get(CONF_COM_STATE):
        cg.add(var.set_com_state_sensor(await sensor.new_sensor(conf)))
