# TraceMonitor

Live memory and health monitoring library for the [Trace browser workbench](https://ammar-ishfaq.github.io/Trace/).

**▶ Open Trace: [ammar-ishfaq.github.io/Trace](https://ammar-ishfaq.github.io/Trace/)** (Chrome or Edge), connect your board, and the Memory Profiler shows the live charts.

TraceMonitor runs on ESP8266 and ESP32 and prints a single `@trace` line over serial every interval so Trace can show live RAM, heap, stack, loop timing and uptime charts.

## What it reports

Each interval (default 1000 ms) it emits one line like:

**ESP8266**
```
@trace ram_used=12345 ram_total=81920 heap_free=54321 heap_total=60000 heap_max_block=45000 heap_frag=12 stack_free=1024 loop_hz=1234 loop_max_us=850 uptime_s=3600
```

**ESP32**
```
@trace ram_used=65432 ram_total=327680 heap_free=210000 heap_total=327680 heap_min_free=180000 heap_max_block=131072 stack_free=2048 loop_hz=1234 loop_max_us=420 uptime_s=3600
```

- `ram_used` / `ram_total` -- internal RAM usage.
- `heap_free` / `heap_total` -- heap usage.
- `heap_min_free` (ESP32 only) -- lowest free heap since boot.
- `heap_max_block` -- largest contiguous free block.
- `heap_frag` (ESP8266 only) -- heap fragmentation percentage.
- `stack_free` -- remaining stack of the Arduino `loop` task.
- `loop_hz` / `loop_max_us` -- loop iterations per second and worst-case single-loop time (microseconds). On ESP32 these two keys are only emitted when you call `TraceMonitor.loopTick()` at the end of `loop()`.
- `uptime_s` -- milliseconds since boot divided by 1000.

**Why no CPU %**
A real CPU utilisation percentage is not available on these Arduino cores. The ESP32 Arduino core is built without FreeRTOS run-time stats, and the ESP8266 core has no scheduler idle-time tracking. TraceMonitor therefore does not output a `cpu` key.

## Setup

### PlatformIO (zero code)

Add two lines to your `platformio.ini`:

```ini
lib_deps = https://github.com/Ammar-Ishfaq/TraceMonitor.git#v0.1.0
build_flags = -D TRACE_MONITOR_AUTO=1
```

TraceMonitor will start reporting on `Serial` at 1000 ms as soon as `Serial.begin(...)` has been called by your sketch. You do not need to edit any source file.

How it works: with `TRACE_MONITOR_AUTO=1` the library starts itself from a static constructor. `library.json` sets `"libArchive": false` so the linker keeps it even though your sketch never references the library. Change the interval with `-D TRACE_MONITOR_AUTO_INTERVAL_MS=2000`. Calling `TraceMonitor.begin()` yourself as well is harmless (it only updates the settings).

### Arduino IDE (2-line manual)

1. Download the latest ZIP from the [releases page](https://github.com/Ammar-Ishfaq/TraceMonitor/releases).
2. In Arduino IDE: **Sketch → Include Library → Add .ZIP Library...** and select the ZIP.
3. In your sketch add:

```cpp
#include <TraceMonitor.h>

void setup() {
  Serial.begin(115200);
  TraceMonitor.begin();
}
```

### Optional API

```cpp
TraceMonitor.begin(Serial, 1000);   // start on Serial with 1000 ms interval
TraceMonitor.setInterval(2000);     // change interval at runtime
TraceMonitor.stop();                // stop reporting
TraceMonitor.loopTick();            // on ESP32: call at the end of loop() for loop_hz / loop_max_us
```

## Disable for release builds

Add the following build flag to compile the entire library away to empty inline no-ops (zero flash / zero RAM):

```ini
build_flags = -D TRACE_MONITOR=0
```

## Cost

Measured with PlatformIO build size output (delta with and without the library):

| Board   | Flash | RAM |
|---------|-------|-----|
| ESP8266 | ~2.9 KB | ~176 bytes |
| ESP32   | ~1.8 KB | ~32 bytes |

The ESP8266 delta is slightly higher because `schedule_recurrent_function_us` uses `std::function`, which pulls in a small amount of C++ runtime support code. Both figures are well within the targets for typical firmware.

## Limitations

- TraceMonitor writes plain text to the configured `Stream`. Do **not** enable it on a UART that also carries a binary or industrial protocol such as Modbus RTU, because the `@trace` lines will corrupt the binary stream.
- On ESP32, `loop_hz` and `loop_max_us` are only available when you call `TraceMonitor.loopTick()` at the end of `loop()`.

## License

TraceMonitor is licensed under the Apache License 2.0. See [LICENSE](LICENSE).

The Trace browser application is licensed separately under GPL-3.0-only.
