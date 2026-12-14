# Status Indication Validation Test

## Test Name

* **Test name**: `status_indication_test`
* **Function**: `status_indication` (defined in `config/json/function.jsonc`)
* **Logical device**: `status_led` (defined in `config/json/device.jsonc`)
* **Source files**: `src/validation/status_indication_test/status-indication-test.c`, `src/validation/status_indication_test/status-indication-test.h`
* **Plugin / HAL**: `gpio_linux` (`src/plugins/gpio_linux/`) via `src/hal/gpio/gpio-hal.c`

---

## Test Flow

```text
test-engine
  │
  ├──► status_indication_setup()
  │      ├── validation_runtime_open_gpio("status_led", &gpio_config)
  │      │     ├── DeviceManager lookup ("status_led")
  │      │     ├── PluginManager lookup ("gpio_linux")
  │      │     ├── Populate gpio_configuration_t from binding parameters
  │      │     └── gpio_hal_open(plugin)
  │      └── gpio_hal_configure(ctx->gpio_hal, &gpio_config)
  │            └── gpiod_chip_open() + gpiod_chip_request_lines()
  │
  ├──► status_indication_execute()
  │      └── Logs execution status (LED write/delay block is currently #if 0)
  │
  └──► status_indication_cleanup()
         └── gpio_hal_close(ctx->gpio_hal) → release line request & close gpiod chip
```

---

## Test Method

The test validates GPIO-based LED control via `libgpiod` (`gpio_linux` plugin):

1. **Open and configure GPIO line (`setup`)**:
   * Resolves `"status_led"` binding parameters (`chip`, `line`, `direction`, `active_low`) via `validation_runtime_open_gpio()`.
   * Calls `gpio_hal_configure()` which requests the configured line(s) on the target GPIO chip (`/dev/<chip>`) using `libgpiod`.
   * **Fail condition**: Device/plugin lookup fails or `gpio_hal_open()` returns `NULL`.
2. **Execute (`execute`)**:
   * Currently logs start/completion and returns `0` (`PASS`) while the `gpio_hal_write()` toggle sequence is wrapped in `#if 0` in `status-indication-test.c`.
3. **Cleanup (`cleanup`)**:
   * Calls `gpio_hal_close()` to release `gpiod_line_request` handles and close `gpiod_chip` descriptors.

### Run Command

```bash
./build/bin/validator config/json --run status_indication_test
```

---

## How to Enable and Disable the Test from JSON

* **Enable the test**:
  1. In `config/json/platform.json`, set `"enable": true` on the `"status_led"` binding.
  2. Ensure `"status_led"` is present in `config/json/device.jsonc`, `"status_indication"` references `["status_led"]` in `config/json/function.jsonc`, and `"status_indication_test"` references `"status_indication"` in `config/json/test.jsonc`.
* **Disable the test**:
  * Set `"enable": false` on the `"status_led"` binding in `config/json/platform.json`. `DeviceManager` skips the device, `FunctionManager` omits `status_indication`, and `status_indication_test` becomes `Unavailable on this platform tests`.
  * Alternatively, remove the `"status_indication_test"` object from `config/json/test.jsonc`.

---

## `platform.json` Field Descriptions

### Binding-Level Fields

| Field | Example Value | Description |
| :--- | :--- | :--- |
| `device` | `"status_led"` | Logical device name; must match `"name"` in `device.jsonc` and `"device-name"` in `function.jsonc`. |
| `plugin` | `"gpio_linux"` | Shared library plugin name (`gpio_linux.so`) loaded by `PluginManager`. |
| `interface` | `"gpio"` | Selects `get_gpio()` in `src/config/platform.c`. |
| `enable` | `true` / `false` | Enables or disables this binding (and therefore `status_indication_test`). |

### `configuration` Object Fields

Parsed by `get_gpio()` in `src/config/platform.c` and consumed by `validation_runtime_open_gpio()`:

| Field | Type | Default / Example | Description |
| :--- | :--- | :--- | :--- |
| `chip` | `string` | `"gpiochip0"` | GPIO chip name or path (if short name like `"gpiochip0"`, `gpio_linux` opens `/dev/gpiochip0`). |
| `line` | `int` | `24` | Single GPIO line offset on `chip`. |
| `lines` | `int[]` | `[24, 25]` | Optional array of GPIO line offsets (used instead of `line` for multi-line devices, up to `GPIO_MAX_LINES` = 8). |
| `lines_chip` | `string` or `string[]` | `["gpiochip0", "gpiochip0"]` | Optional per-line chip names matching `lines`; falls back to `chip` when omitted. |
| `direction` / `directions` | `int` or `int[]` | `0` (input) or `1` (output) | Line direction (`GPIO_DIRECTION_INPUT = 0`, `GPIO_DIRECTION_OUTPUT = 1`). Defaults to `0` if omitted in JSON. |
| `active_low` / `active_low_lines` | `bool` or `bool[]` | `false` | Inverts logical polarity (`true` = active-low, `false` = active-high). |
