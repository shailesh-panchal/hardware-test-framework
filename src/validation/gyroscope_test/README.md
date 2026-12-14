# Gyroscope Validation Test

## Test Name

* **Test name**: `gyroscope_test`
* **Function**: `angular_rate_measurement` (defined in `config/json/function.jsonc`)
* **Logical device**: `primary_gyroscope` (defined in `config/json/device.jsonc`)
* **Source files**: `src/validation/gyroscope_test/gyroscope-test.c`, `src/validation/gyroscope_test/gyroscope-test.h`
* **Plugin / HAL**: `gyroscope_iio` (`src/plugins/gyroscope_iio/`) via `src/hal/gyroscope/gyroscope-hal.c`

---

## Test Flow

```text
test-engine
  │
  ├──► gyroscope_setup()
  │      └── validation_runtime_open_gyroscope("primary_gyroscope", &ctx->configuration)
  │            ├── DeviceManager lookup ("primary_gyroscope")
  │            ├── PluginManager lookup ("gyroscope_iio")
  │            ├── Parse configuration parameters (IIO path, scale unit, thresholds, sampling)
  │            ├── gyroscope_hal_open(plugin)
  │            └── gyroscope_hal_configure() → verifies IIO "name" and "in_anglvel_{x,y,z}_raw"
  │
  ├──► gyroscope_execute()
  │      ├── Pass 1: Collect N stationary X/Y/Z samples, check ±max_absolute_dps bounds, compute mean
  │      └── Pass 2: Collect N stationary X/Y/Z samples, compute mean-square noise vs. max_noise_dps²
  │
  └──► gyroscope_cleanup()
         └── gyroscope_hal_close(ctx->gyroscope)
```

---

## Test Method

The test validates stationary IIO gyroscope communication, scaling, range, and noise stability:

1. **Device & sysfs validation (`setup`)**:
   * Opens the configured IIO sysfs directory and verifies `<iio_device_path>/name` and `<iio_device_path>/in_anglvel_{x,y,z}_raw` are readable.
   * Optionally writes `sampling_frequency` if configured (`> 0`).
2. **Range & mean collection (`execute` pass 1)**:
   * Reads `stationary_samples` samples (default `50`) spaced by `sample_interval_ms` (default `20 ms`).
   * Each axis reading is computed from `<iio_device_path>/in_anglvel_{x,y,z}_raw` × scale (`in_anglvel_{x,y,z}_scale` or `in_anglvel_scale`), converted to deg/s if `scale_unit` is rad/s (default), and multiplied by `axis_sign_{x,y,z}`.
   * **Fail condition**: Any sample fails to read or falls outside `±max_absolute_dps` (default `250.0` deg/s).
3. **Stationary RMS noise check (`execute` pass 2)**:
   * Reads another `stationary_samples` samples and computes mean-square deviation from the Pass 1 mean on X, Y, and Z.
   * **Fail condition**: Any axis variance exceeds `max_noise_dps²` (default `max_noise_dps = 2.0` deg/s).
4. **Cleanup (`cleanup`)**:
   * Closes the HAL handle and releases plugin context memory.

### Run Command

```bash
./build/bin/validator config/json --run gyroscope_test
```

---

## How to Enable and Disable the Test from JSON

The framework resolves availability through the chain:
`platform.json` (`bindings[].enable`) → `DeviceManager` → `FunctionManager` (`function.jsonc`) → `TestManager` (`test.jsonc`).

* **Enable the test**:
  1. In `config/json/platform.json`, ensure the `"primary_gyroscope"` binding has `"enable": true`.
  2. Ensure `"primary_gyroscope"` exists in `config/json/device.jsonc`, `"angular_rate_measurement"` maps to `["primary_gyroscope"]` in `config/json/function.jsonc`, and `"gyroscope_test"` maps to `"angular_rate_measurement"` in `config/json/test.jsonc`.
* **Disable the test**:
  * Set `"enable": false` on the `"primary_gyroscope"` binding in `config/json/platform.json`. `DeviceManager` skips disabled bindings, `FunctionManager` marks `angular_rate_measurement` unavailable, and `gyroscope_test` moves to `Unavailable on this platform tests` (not run by `--run-all`).
  * Alternatively, remove the `"gyroscope_test"` entry from `config/json/test.jsonc` to exclude it from `TestManager` completely.

---

## `platform.json` Field Descriptions

### Binding-Level Fields

| Field | Example Value | Description |
| :--- | :--- | :--- |
| `device` | `"primary_gyroscope"` | Logical device name; must match `"name"` in `device.jsonc` and `"device-name"` in `function.jsonc`. |
| `plugin` | `"gyroscope_iio"` | Shared library plugin name (`gyroscope_iio.so`) loaded by `PluginManager`. |
| `interface` | `"iio"` | Selects the IIO generic key-value parameter parser in `src/config/platform.c`. |
| `enable` | `true` / `false` | Enables or disables this binding (and therefore `gyroscope_test`). |
| `compatible` | `"mpu6050"` | Hardware model / compatible identifier copied into `gyroscope_configuration_t.compatible`. |

### `configuration` Object Fields

> **Note**: `validation_runtime_open_gyroscope()` (`src/services/validation-runtime.c`) requires `iio_device` or `iio_device_path` (pointing to the sysfs directory, e.g. `/sys/bus/iio/devices/iio:device0`). Currently `config/json/platform.json` uses `"device": "/dev/iio:device0"`, which must be updated to `"iio_device"` / `"iio_device_path"` for live sysfs execution.

| Field | Type | Default / Example | Description |
| :--- | :--- | :--- | :--- |
| `iio_device` / `iio_device_path` | `string` | `"/sys/bus/iio/devices/iio:device0"` | Required IIO sysfs device directory containing `name`, `in_anglvel_*_raw`, and scale attributes. |
| `scale_unit` | `string` | `"rad_per_second"` (default if empty) | Unit of sysfs `in_anglvel_*_scale`. `"rad_per_second"`, `"radian_per_second"`, or `"rad/s"` multiplies by `180/π`; other values use raw scale directly. |
| `sampling_frequency` | `number` | `0.0` (skip write) | If `> 0`, written to `<iio_device_path>/sampling_frequency` during setup. |
| `axis_sign_x` / `axis_sign_y` / `axis_sign_z` | `int` | `1` (or `-1`) | Sign multiplier applied to X, Y, Z angular rate readings (`0` falls back to `1`). |
| `stationary_samples` | `int` | `50` | Number of samples collected in each pass of `gyroscope_execute()`. |
| `sample_interval_ms` | `int` | `20` | Delay in milliseconds (`usleep`) between consecutive samples. |
| `max_noise_dps` | `double` | `2.0` | Maximum allowed stationary RMS noise per axis in deg/s. |
| `max_absolute_dps` | `double` | `250.0` | Maximum allowed absolute angular rate per sample in `±deg/s`. |
