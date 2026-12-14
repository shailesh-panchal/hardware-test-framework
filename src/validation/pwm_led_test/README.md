# PWM LED Validation Test

## Test Name

* **Test name**: `pwm_led_test`
* **Function**: `pwm_led_dimming` (defined in `config/json/function.jsonc`)
* **Logical device**: `pwm_status_led` (defined in `config/json/device.jsonc`)
* **Source files**: `src/validation/pwm_led_test/pwm-led-test.c`, `src/validation/pwm_led_test/pwm-led-test.h`
* **Plugin / HAL**: `pwm_linux` (`src/plugins/pwm_linux/`) via `src/hal/pwm/pwm-hal.c`

---

## Test Flow

```text
test-engine
  │
  ├──► pwm_led_setup()
  │      └── validation_runtime_open_pwm("pwm_status_led", &ctx->configuration)
  │            ├── DeviceManager lookup ("pwm_status_led")
  │            ├── PluginManager lookup ("pwm_linux")
  │            ├── Parse backend ("pwm_sysfs" or "led_class") and sysfs parameters
  │            ├── pwm_hal_open(plugin)
  │            └── pwm_hal_configure()
  │                  ├── [pwm_sysfs] export pwm<channel> if needed, set polarity/period/duty
  │                  └── [led_class] read max_brightness, save active trigger & set "none"
  │
  ├──► pwm_led_execute()
  │      ├── pwm_hal_enable(true) & verify state.enabled == true
  │      ├── Sweep duty cycle: 0% → 25% → 50% → 75% → 100% → 50% → 0%
  │      │     ├── pwm_hal_set_duty_percent()
  │      │     ├── pwm_hal_get_state() & verify readback within rounding tolerance
  │      │     └── usleep(step_delay_ms * 1000)
  │      └── pwm_hal_enable(false) & verify state.enabled == false
  │
  └──► pwm_led_cleanup()
         ├── Set 0% duty, disable output
         └── validation_runtime_close_pwm()
               ├── [pwm_sysfs] disable & unexport channel (if exported by test)
               └── [led_class] set brightness=0 & restore saved trigger
```

---

## Test Method

The test validates PWM LED brightness modulation and enable/disable control uniformly across either **Linux PWM sysfs** (`/sys/class/pwm/pwmchipN`) or **Linux LED class sysfs** (`/sys/class/leds/<name>`):

1. **Configure backend (`setup`)**:
   * Selects `pwm_sysfs` or `led_class` explicitly via `backend` or automatically from `chip` / `led_path`.
   * For `pwm_sysfs`: ensures `<chip>/pwm<channel>` is exported, configures `polarity` and `period_ns`, and initializes `duty_cycle` to `0`.
   * For `led_class`: reads `max_brightness`, preserves any active kernel `trigger` (switching temporarily to `none`), and sets `brightness` to `0`.
2. **Enable & brightness sweep (`execute`)**:
   * Enables output (`pwm_hal_enable(true)`) and verifies `pwm_hal_get_state()` reports `enabled == true`.
   * Steps through `{0%, 25%, 50%, 75%, 100%, 50%, 0%}` with `step_delay_ms` (default `200 ms`) per step.
   * At each step, reads back sysfs state (`duty_cycle`/`period` on `pwm_sysfs`, `brightness`/`max_brightness` on `led_class`) and verifies `|readback_percent - target_percent| <= tolerance` (`1%` for `pwm_sysfs`; `(100 / (2 * max_brightness)) + 1` for `led_class` integer rounding).
   * Disables output (`pwm_hal_enable(false)`) and verifies `enabled == false`.
   * **Fail condition**: Any sysfs write/read fails, enable/disable state mismatch occurs, or duty readback falls outside tolerance.
3. **Cleanup (`cleanup`)**:
   * Forces `0%` duty and disables output, unexports `pwm<channel>` (only if exported during `setup`), or restores the original LED `trigger` on `led_class`.

### Run Command

```bash
./build/bin/validator config/json --run pwm_led_test
```

---

## How to Enable and Disable the Test from JSON

* **Enable the test**:
  1. In `config/json/platform.json`, set `"enable": true` on the `"pwm_status_led"` binding.
  2. Ensure `"pwm_status_led"` exists in `config/json/device.jsonc`, `"pwm_led_dimming"` references `["pwm_status_led"]` in `config/json/function.jsonc`, and `"pwm_led_test"` references `"pwm_led_dimming"` in `config/json/test.jsonc`.
* **Disable the test**:
  * Set `"enable": false` on the `"pwm_status_led"` binding in `config/json/platform.json`. `DeviceManager` skips the binding, `FunctionManager` marks `pwm_led_dimming` unavailable, and `pwm_led_test` is categorized under `Unavailable on this platform tests`.
  * Alternatively, remove the `"pwm_led_test"` entry from `config/json/test.jsonc`.

---

## `platform.json` Field Descriptions

### Binding-Level Fields

| Field | Example Value | Description |
| :--- | :--- | :--- |
| `device` | `"pwm_status_led"` | Logical device name; must match `"name"` in `device.jsonc` and `"device-name"` in `function.jsonc`. |
| `plugin` | `"pwm_linux"` | Shared library plugin name (`pwm_linux.so`) loaded by `PluginManager`. |
| `interface` | `"pwm"` | Selects `get_generic_config()` in `src/config/platform.c`. |
| `enable` | `true` / `false` | Enables or disables this binding (and therefore `pwm_led_test`). |
| `compatible` | `"linux-pwm-led"` | Descriptive hardware/driver compatibility string stored in `Device_t.binding.compatible`. |

### `configuration` Object Fields

#### Common Fields

| Field | Type | Default / Example | Description |
| :--- | :--- | :--- | :--- |
| `backend` | `string` | `"auto"` / `"pwm_sysfs"` / `"led_class"` | Selects sysfs backend (`"pwm_sysfs"`/`"sysfs"`/`"pwm"`, `"led_class"`/`"led"`/`"leds"`, or `"auto"` inferred from `led_path` vs. `chip`). |
| `duty_percent` | `int` | `0` | Initial duty cycle / brightness percentage (`0–100`) set during configuration. |
| `step_delay_ms` | `int` | `200` | Delay in milliseconds between brightness sweep steps during `execute()`. |

#### `pwm_sysfs` Backend Fields (`/sys/class/pwm/pwmchipN`)

| Field | Type | Default / Example | Description |
| :--- | :--- | :--- | :--- |
| `chip` / `chip_path` / `pwm_chip` | `string` | `"/sys/class/pwm/pwmchip0"` | PWM chip sysfs directory (short names like `"pwmchip0"` expand to `/sys/class/pwm/pwmchip0`). |
| `channel` | `int` | `0` | PWM channel index (`pwm<channel>`) exported under `chip`. |
| `period_ns` | `int` | `1000000` | PWM signal period in nanoseconds (e.g. `1000000` ns = 1 kHz; if `0`, reads existing `period` or defaults to `1000000`). |
| `duty_cycle_ns` | `int` | `0` | Initial active high/low duration in nanoseconds (overrides `duty_percent` if `> 0`; clamped to `period_ns`). |
| `polarity` | `string` or `int` | `"normal"` | PWM polarity: `"normal"` (`0`) or `"inversed"` (`1`). |

#### `led_class` Backend Fields (`/sys/class/leds/<name>`)

| Field | Type | Default / Example | Description |
| :--- | :--- | :--- | :--- |
| `led_path` / `led` | `string` | `"/sys/class/leds/status_led"` | LED class sysfs directory (short names like `"status_led"` expand to `/sys/class/leds/status_led`). |
| `max_brightness` | `int` | `0` (auto-read) | Override for `max_brightness`; when `0`, the plugin reads `<led_path>/max_brightness` from sysfs. |
| `device` | `string` | `"/sys/class/leds/status_led"` | Fallback alias for `led_path` (when `backend` is `"led_class"` or path contains `"leds"`) or `chip_path`. |
