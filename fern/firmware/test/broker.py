import json
import sys


def reject(value):
    raise ValueError(value)


def unique(items):
    obj = dict(items)
    assert len(items) == len(obj)
    return obj


records = []
for line in sys.stdin:
    topic, body = line.split("\t")
    records.append((topic, json.loads(body, parse_constant=reject, object_pairs_hook=unique)))

entities = {
    "soil_pct": ("Soil moisture", "moisture", "%"),
    "soil_mv": ("Probe ADC", "voltage", "mV"),
    "temp_c": ("Temperature", "temperature", "°C"),
    "rh_pct": ("Humidity", "humidity", "%"),
    "lux": ("Illuminance", "illuminance", "lx"),
    "bat_mv": ("Battery voltage", "voltage", "mV"),
    "bat_pct": ("Battery", "battery", "%"),
    "rssi_dbm": ("Signal strength", "signal_strength", "dBm"),
    "low": ("Battery low", "battery", None),
    "usb": ("USB power", "plug", None),
}
assert len(records) == 19
state = "fern/aabbccdd03af/state"
device = "fern_aabbccdd03af"
for (key, (name, kind, unit)), (topic, cfg) in zip(entities.items(), records):
    component = "sensor" if unit else "binary_sensor"
    uid = f"{device}_{key}"
    assert topic == f"homeassistant/{component}/{uid}/config"
    expected = dict(name=name, unique_id=uid, state_topic=state, device_class=kind, qos=1, expire_after=9000,
                    device=dict(identifiers=[device], name='Pot "A" \\ south', model="Fern Rev C"))
    if unit:
        expected.update(unit_of_measurement=unit, state_class="measurement",
                        value_template="{{ value_json." + key + " }}")
    else:
        expected.update(payload_on="ON", payload_off="OFF",
                        value_template="{{ 'ON' if value_json." + key + " else 'OFF' }}")
    assert cfg == expected and type(cfg["qos"]) is int, cfg

normal = dict(v=1, id="aabbccdd03af", session="00000123", seq=42, ts=None,
              soil_pct=54, soil_mv=870, temp_c=22.5, rh_pct=51.2, lux=432.8,
              als_raw=805, als_gain=.125, bat_mv=3850, bat_pct=50, low=False,
              usb=False, rssi_dbm=-61, flags=["no_time"])
quarter = dict(normal, ts=1800000001, soil_pct=None, soil_mv=0, temp_c=-3.3,
               rh_pct=76.2, lux=1658.35, als_raw=5581, als_gain=.25, bat_mv=3650,
               bat_pct=10, low=True, rssi_dbm=-80, flags=["probe_zero"])
full = dict(quarter, lux=.07, als_raw=1, als_gain=1.0)
bright = dict(quarter, lux=None, als_raw=50000, als_gain=.125,
              flags=["probe_zero", "light_sat"])
usb = dict(normal, ts=1800000000, soil_pct=None, soil_mv=250, temp_c=None, rh_pct=None,
           lux=None, als_raw=65535, bat_mv=4100, bat_pct=None, usb=True, rssi_dbm=None,
           flags=["uncalibrated", "probe_unstable", "air_inhibit", "light_sat"])
# On USB a percentage under 5 may come from a probe in the air. A wet one is real.
beside = dict(normal, ts=1800000900, soil_pct=None, soil_mv=1450, temp_c=None, rh_pct=None,
              bat_mv=4150, bat_pct=None, usb=True, flags=["air_inhibit"])
potted = dict(beside, soil_pct=54, soil_mv=870)
dry = dict(beside, soil_pct=3, bat_mv=3850, bat_pct=50, usb=False)
failed = dict(normal, soil_pct=None, soil_mv=None, temp_c=None, rh_pct=None, lux=None,
              als_raw=None, als_gain=None, bat_mv=None, bat_pct=None, rssi_dbm=None,
              flags=["no_time", "probe_error", "air_error", "light_error"])
for (topic, sample), expected in zip(records[10:], [normal, quarter, full, bright, usb, beside, potted, dry, failed]):
    assert topic == state and sample == expected, sample
    for key, value in expected.items():
        assert type(sample[key]) is type(value), key
print("Checked all fields of 10 discovery messages and 9 states.")
