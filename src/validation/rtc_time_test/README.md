# RTC Time Validation Test

## Test Name

* **Test name**: `rtc_time_test`
* **Function**: `rtc_time` (defined in `config/json/function.jsonc`)
* **Logical device**: `system_rtc` (defined in `config/json/device.jsonc`)
* **Source files**: `src/validation/rtc_time_test/rtc-time-test.c`, `src/validation/rtc_time_test/rtc-time-test.h`
* **Plugin / HAL**: `rtc_linux` (`src/plugins/rtc_linux/`) via `src/hal/rtc/rtc-hal.c`

---

## Test Flow

```text
test-engine
  │
  ├──► rtc_time_setup()
  │      └── validation_runtime_open_rtc("system_rtc", &configuration)
  │            ├── DeviceManager lookup ("system_rtc")
  │            ├── PluginManager lookup ("rtc_linux")
  │            ├── Extract "device" parameter (e.g. "/dev/rtc0")
  │            ├── rtc_hal_open(plugin)
  │            └── rtc_hal_configure() → open(device, O_RDWR)
  │
  ├──► rtc_time_execute()
  │      ├── rtc_hal_set_time() → ioctl(fd, RTC_SET_TIME, 2026-12-08 12:00:00 UTC)
  │      └── Loop 3 times:
  │            ├── nanosleep(5s)
  │            ├── rtc_hal_get_time() → ioctl(fd, RTC_RD_TIME, &read_time)
  │            └── Compare UTC epoch == expected_epoch (+5s per iteration)
  │
  └──► rtc_time_cleanup()
         └── rtc_hal_close(ctx->rtc) → close(fd)
```

---

## Test Method

The test validates Linux Real-Time Clock write/read ioctls and 1-second timekeeping accuracy:

1. **Open RTC device (`setup`)**:
   * Opens the configured `/dev/rtc*` character device with `O_RDWR` through `rtc_linux`.
2. **Set known UTC timestamp (`execute`)**:
   * Sets the RTC to `2026-12-08 12:00:00 UTC` (`tm_year = 126`, `tm_mon = 11`, `tm_mday = 8`, `tm_hour = 12`, `tm_min = 0`, `tm_sec = 0`) using `RTC_SET_TIME`.
3. **Verify 5-second progression (`execute`)**:
   * Performs 3 consecutive 5-second `nanosleep()` intervals (15 seconds total).
   * After each interval, reads the RTC via `RTC_RD_TIME`, converts both expected and read `struct rtc_time_value` values to `time_t` via `timegm()`, and verifies `read_epoch == expected_epoch` (incremented by `+5` seconds per check).
   * **Fail condition**: `RTC_SET_TIME` fails, `RTC_RD_TIME` fails, or `read_epoch != expected_epoch` on any check.
4. **Cleanup (`cleanup`)**:
   * Closes the RTC file descriptor and frees plugin device state.

> **Note**: Opening `/dev/rtc0` with `O_RDWR` and calling `RTC_SET_TIME` generally requires `root` / `CAP_SYS_TIME` privileges, and will overwrite the current RTC clock value.

### Run Command

```bash
./build/bin/validator config/json --run rtc_time_test
```

---

## How to Enable and Disable the Test from JSON

* **Enable the test**:
  1. In `config/json/platform.json`, set `"enable": true` on the `"system_rtc"` binding.
  2. Ensure `"system_rtc"` is defined in `config/json/device.jsonc`, `"rtc_time"` references `["system_rtc"]` in `config/json/function.jsonc`, and `"rtc_time_test"` references `"rtc_time"` in `config/json/test.jsonc`.
* **Disable the test**:
  * Set `"enable": false` on the `"system_rtc"` binding in `config/json/platform.json`. The binding is ignored by `DeviceManager` and `PluginManager`, causing `rtc_time` to be unavailable and `rtc_time_test` to be listed under `Unavailable on this platform tests`.
  * Alternatively, remove the `"rtc_time_test"` entry from `config/json/test.jsonc`.

---

## `platform.json` Field Descriptions

### Binding-Level Fields

| Field | Example Value | Description |
| :--- | :--- | :--- |
| `device` | `"system_rtc"` | Logical device name; must match `"name"` in `device.jsonc` and `"device-name"` in `function.jsonc`. |
| `plugin` | `"rtc_linux"` | Shared library plugin name (`rtc_linux.so`) loaded by `PluginManager`. |
| `interface` | `"rtc"` | Selects `get_rtc()` in `src/config/platform.c`. |
| `enable` | `true` / `false` | Enables or disables this binding (and therefore `rtc_time_test`). |
| `compatible` | `"linux-rtc"` | Descriptive hardware/driver compatibility string stored in `Device_t.binding.compatible`. |

### `configuration` Object Fields

| Field | Type | Example Value | Description |
| :--- | :--- | :--- | :--- |
| `device` | `string` | `"/dev/rtc0"` | Required Linux RTC character device node opened with `O_RDWR` by `rtc_linux`. Parsed by `get_rtc()` and validated non-empty by `validation_runtime_open_rtc()`. |
