# Ambient Temperature Monitoring Validation Test

## Test Name

* **Test name**: `temperature_monitoring_test`
* **Function**: `temperature_monitoring` (defined in `config/json/function.jsonc`)
* **Logical device**: `ambient_temperature` (defined in `config/json/device.jsonc`)
* **Source files**: `src/validation/temperature_monitoring_test/temperature-monitoring-test.c`, `src/validation/temperature_monitoring_test/temperature-monitoring-test.h`
* **Plugin / HAL**: `temperature_linux` (`src/plugins/temperature_linux/`) via `src/hal/temperature/temperature-hal.c`

---

## Test Flow

```text
test-engine
  │
  ├──► temperature_monitoring_setup()
  │      └── validation_runtime_open_temperature("ambient_temperature", &ctx->configuration)
  │            ├── DeviceManager lookup ("ambient_temperature")
  │            ├── PluginManager lookup ("temperature_linux")
  │            ├── Parse backend ("hwmon" or "thermal"), sysfs path/name/type, thresholds
  │            ├── temperature_hal_open(plugin)
  │            └── temperature_hal_configure()
  │                  ├── [hwmon] resolve hwmon_path or scan /sys/class/hwmon/hwmon*/name
  │                  └── [thermal] resolve thermal_zone or scan /sys/class/thermal/thermal_zone*/type
  │
  ├──► temperature_monitoring_execute()
  │      └── Collect N samples (default 5, spaced by sample_interval_ms):
  │            ├── temperature_hal_read() → parse millidegrees °C → celsius = millidegrees / 1000.0
  │            ├── Verify celsius is within [min_temp_c, max_temp_c]
  │            └── After all samples: verify (observed_max - observed_min) <= max_spread_c
  │
  └──► temperature_monitoring_cleanup()
         └── validation_runtime_close_temperature(ctx->temperature)
```

---

## Test Method

The test validates ambient temperature readings via Linux **`hwmon`** (`/sys/class/hwmon/hwmonN/temp<channel>_input`) or **`thermal`** (`/sys/class/thermal/thermal_zoneN/temp`) sysfs interfaces:

1. **Sensor resolution (`setup`)**:
   * **hwmon backend**: Uses explicit `hwmon_path` (e.g. `/sys/class/hwmon/hwmon0` or `"hwmon0"`) or scans `/sys/class/hwmon/hwmon*` for a matching `name` attribute (`sensor_name`, falling back to `compatible`), then verifies `temp<channel>_input` exists (default `channel = 1`).
   * **thermal backend**: Uses explicit `thermal_zone` (e.g. `/sys/class/thermal/thermal_zone0` or `"thermal_zone0"`) or scans `/sys/class/thermal/thermal_zone*` for a matching `type` attribute (`thermal_type`), then verifies `temp` exists.
2. **Sampling & bounds validation (`execute`)**:
   * Reads `samples` values (default `5`, spaced by `sample_interval_ms`, default `50 ms`) in millidegrees Celsius and converts to °C.
   * **Range check**: Every sample must lie within `[min_temp_c, max_temp_c]` (default `[-40.0, 85.0] °C`).
   * **Stability check**: Across all samples, `observed_max - observed_min` must be `<= max_spread_c` (default `5.0 °C`).
   * **Fail condition**: Sensor sysfs node cannot be resolved/read, any reading falls outside `[min_temp_c, max_temp_c]`, or reading spread exceeds `max_spread_c`.
3. **Cleanup (`cleanup`)**:
   * Closes the temperature HAL handle and frees plugin context memory.

### Run Command

```bash
./build/bin/validator config/json --run temperature_monitoring_test
```

---

## How to Enable and Disable the Test from JSON

* **Enable the test**:
  1. In `config/json/platform.json`, ensure the `"ambient_temperature"` binding has `"enable": true`.
  2. Ensure `"ambient_temperature"` is present in `config/json/device.jsonc`, `"temperature_monitoring"` references `["ambient_temperature"]` in `config/json/function.jsonc`, and `"temperature_monitoring_test"` references `"temperature_monitoring"` in `config/json/test.jsonc`.
* **Disable the test**:
  * Set `"enable": false` on the `"ambient_temperature"` binding in `config/json/platform.json`. `DeviceManager` skips disabled bindings, `FunctionManager` marks `temperature_monitoring` unavailable, and `temperature_monitoring_test` moves to `Unavailable on this platform tests`.
  * Alternatively, remove the `"temperature_monitoring_test"` entry from `config/json/test.jsonc`.

---

## `platform.json` Field Descriptions

### Binding-Level Fields

| Field | Example Value | Description |
| :--- | :--- | :--- |
| `device` | `"ambient_temperature"` | Logical device name; must match `"name"` in `device.jsonc` and `"device-name"` in `function.jsonc`. |
| `plugin` | `"temperature_linux"` | Shared library plugin name (`temperature_linux.so`) loaded by `PluginManager`. |
| `interface` | `"hwmon"` / `"thermal"` / `"temperature"` | Selects `get_generic_config()` in `src/config/platform.c`. |
| `enable` | `true` / `false` | Enables or disables this binding (and therefore `temperature_monitoring_test`). |
| `compatible` | `"tmp102"` | Sensor identifier; also used as fallback `sensor_name` when `hwmon` is used without explicit `hwmon_path` or `sensor_name`. |

### `configuration` Object Fields

#### Common Fields

| Field | Type | Default / Example | Description |
| :--- | :--- | :--- | :--- |
| `backend` | `string` | `"auto"` / `"hwmon"` / `"thermal"` | Selects sysfs backend (`"auto"` picks `thermal` if `thermal_zone`/`thermal_type` is set, otherwise `hwmon`). |
| `samples` | `int` | `5` | Number of consecutive temperature samples read during `execute()`. |
| `sample_interval_ms` | `int` | `50` | Delay in milliseconds between samples. |
| `min_temp_c` | `number` | `-40.0` | Minimum valid ambient temperature in °C. |
| `max_temp_c` | `number` | `85.0` | Maximum valid ambient temperature in °C. |
| `max_spread_c` | `number` | `5.0` | Maximum allowed difference (`max - min`) across samples in °C. |

#### `hwmon` Backend Fields (`/sys/class/hwmon/hwmonN`)

| Field | Type | Default / Example | Description |
| :--- | :--- | :--- | :--- |
| `hwmon_path` / `hwmon` | `string` | `"/sys/class/hwmon/hwmon0"` | Direct hwmon sysfs directory (short names like `"hwmon0"` expand under `hwmon_root`). |
| `sensor_name` / `name` | `string` | `"tmp102"` | Matches `<hwmon_root>/hwmon*/name` when `hwmon_path` is not specified. |
| `channel` | `int` | `1` | Temperature channel index (`temp<channel>_input`, e.g. `1` → `temp1_input`). |
| `hwmon_root` | `string` | `"/sys/class/hwmon"` | Optional override for the hwmon sysfs root directory. |

#### `thermal` Backend Fields (`/sys/class/thermal/thermal_zoneN`)

| Field | Type | Default / Example | Description |
| :--- | :--- | :--- | :--- |
| `thermal_zone` / `zone` | `string` | `"/sys/class/thermal/thermal_zone0"` | Direct thermal zone sysfs directory (short names like `"thermal_zone0"` expand under `thermal_root`). |
| `thermal_type` / `type` | `string` | `"soc-thermal"` | Matches `<thermal_root>/thermal_zone*/type` when `thermal_zone` is not specified. |
| `thermal_root` | `string` | `"/sys/class/thermal"` | Optional override for the thermal sysfs root directory. |
| `device` | `string` | `"/sys/class/thermal/thermal_zone0"` | Optional alias routed to `thermal_zone` (if path contains `"thermal"`) or `hwmon_path`. |
