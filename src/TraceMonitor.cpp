// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Trace contributors

#include "TraceMonitor.h"

#if !defined(TRACE_MONITOR) || TRACE_MONITOR != 0

#if defined(ESP8266)
#include <Schedule.h>
#include <functional>
#elif defined(ESP32)
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_heap_caps.h>
#endif

void TraceMonitorClass::begin(Stream& out, uint32_t intervalMs) {
    // Already running (e.g. auto mode plus a manual begin()): just update the settings,
    // never start a second reporter.
    if (_running) {
        _out = &out;
        _intervalMs = intervalMs;
        return;
    }
    _out = &out;
    _intervalMs = intervalMs;
    _running = true;
    _lastReportMs = 0;

#if defined(ESP8266)
    _iterations = 0;
    _loopMaxUs = 0;
    _lastLoopUs = 0;
    _heapTotalAtBegin = ESP.getFreeHeap();
    schedule_recurrent_function_us(std::function<bool()>([this]() -> bool {
        return this->_onRecurrent();
    }), 0);
#elif defined(ESP32)
    _loopTaskHandle = nullptr;
    _lastLoopTickUs = 0;
    _tickCount = 0;
    _tickMaxDeltaUs = 0;
    _taskHandle = nullptr;
    xTaskCreateUniversal(
        &TraceMonitorClass::_taskLoopStatic,
        "TraceMon",
        2560,
        this,
        1,
        &_taskHandle,
        ARDUINO_RUNNING_CORE);
#endif
}

void TraceMonitorClass::setInterval(uint32_t intervalMs) {
    _intervalMs = intervalMs;
}

void TraceMonitorClass::stop() {
    _running = false;
#if defined(ESP32)
    if (_taskHandle != nullptr) {
        vTaskDelete(_taskHandle);
        _taskHandle = nullptr;
    }
#endif
}

void TraceMonitorClass::loopTick() {
#if defined(ESP32)
    if (_loopTaskHandle == nullptr) {
        _loopTaskHandle = xTaskGetCurrentTaskHandle();
    }
    uint32_t now = micros();
    if (_lastLoopTickUs != 0) {
        uint32_t delta = now - _lastLoopTickUs;
        if (delta > _tickMaxDeltaUs) {
            _tickMaxDeltaUs = delta;
        }
    }
    _lastLoopTickUs = now;
    _tickCount++;
#endif
}

#if defined(ESP8266)
bool TraceMonitorClass::_onRecurrent() {
    if (!_running) return false;
    uint32_t nowUs = micros();
    if (_lastLoopUs != 0) {
        uint32_t delta = nowUs - _lastLoopUs;
        if (delta > _loopMaxUs) _loopMaxUs = delta;
    }
    _lastLoopUs = nowUs;
    _iterations++;

    uint32_t nowMs = millis();
    if (_lastReportMs == 0) {
        _lastReportMs = nowMs;
    }
    if (nowMs - _lastReportMs >= _intervalMs) {
        _printReport(nowMs);
        _lastReportMs = nowMs;
        _iterations = 0;
        _loopMaxUs = 0;
    }
    return true;
}
#elif defined(ESP32)
void TraceMonitorClass::_taskLoopStatic(void* arg) {
    static_cast<TraceMonitorClass*>(arg)->_taskLoop();
}

void TraceMonitorClass::_taskLoop() {
    while (_running) {
        uint32_t nowMs = millis();
        if (_lastReportMs == 0) {
            _lastReportMs = nowMs;
        }
        if (nowMs - _lastReportMs >= _intervalMs) {
            _printReport(nowMs);
            _lastReportMs = nowMs;
        }
        vTaskDelay(pdMS_TO_TICKS(_intervalMs < 100 ? _intervalMs : 100));
    }
    vTaskDelete(nullptr);
}
#endif

void TraceMonitorClass::_printReport(uint32_t nowMs) {
    if (!_out) return;
    if (_out == &Serial && Serial.baudRate() == 0) return;

    char buf[256];
    size_t len = 0;

#if defined(ESP8266)
    uint32_t heapFree = ESP.getFreeHeap();
    uint32_t heapMaxBlock = ESP.getMaxFreeBlockSize();
    int heapFrag = ESP.getHeapFragmentation();
    int stackFree = ESP.getFreeContStack();
    uint32_t elapsedMs = nowMs - _lastReportMs;
    float loopHz = elapsedMs > 0 ? (_iterations * 1000.0f / elapsedMs) : 0;
    len = (size_t)snprintf(buf, sizeof(buf),
        "@trace ram_used=%u ram_total=81920 heap_free=%u heap_total=%u heap_max_block=%u heap_frag=%d stack_free=%d loop_hz=%.0f loop_max_us=%u uptime_s=%u\r\n",
        81920U - heapFree,
        heapFree,
        _heapTotalAtBegin,
        heapMaxBlock,
        heapFrag,
        stackFree,
        loopHz,
        _loopMaxUs,
        nowMs / 1000);
#elif defined(ESP32)
    uint32_t ramTotal = heap_caps_get_total_size(MALLOC_CAP_INTERNAL);
    uint32_t ramFree = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    uint32_t ramUsed = ramTotal - ramFree;
    uint32_t heapFree = esp_get_free_heap_size();
    uint32_t heapTotal = heap_caps_get_total_size(MALLOC_CAP_DEFAULT);
    uint32_t heapMinFree = esp_get_minimum_free_heap_size();
    uint32_t heapMaxBlock = heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT);

    TaskHandle_t loopTask = xTaskGetHandle("loopTask");
    int stackFree = 0;
    if (loopTask != nullptr) {
        stackFree = uxTaskGetStackHighWaterMark(loopTask);
    }

    bool hasLoopTicks = (_tickCount > 0 || _tickMaxDeltaUs > 0);
    float loopHz = 0;
    uint32_t loopMaxUs = 0;
    if (hasLoopTicks) {
        uint32_t elapsedMs = nowMs - _lastReportMs;
        if (elapsedMs > 0) {
            loopHz = (_tickCount * 1000.0f) / elapsedMs;
        }
        loopMaxUs = _tickMaxDeltaUs;
        _tickCount = 0;
        _tickMaxDeltaUs = 0;
    }

    if (hasLoopTicks) {
        len = (size_t)snprintf(buf, sizeof(buf),
            "@trace ram_used=%u ram_total=%u heap_free=%u heap_total=%u heap_min_free=%u heap_max_block=%u stack_free=%d loop_hz=%.0f loop_max_us=%u uptime_s=%u\r\n",
            ramUsed, ramTotal, heapFree, heapTotal, heapMinFree, heapMaxBlock, stackFree, loopHz, loopMaxUs, nowMs / 1000);
    } else {
        len = (size_t)snprintf(buf, sizeof(buf),
            "@trace ram_used=%u ram_total=%u heap_free=%u heap_total=%u heap_min_free=%u heap_max_block=%u stack_free=%d uptime_s=%u\r\n",
            ramUsed, ramTotal, heapFree, heapTotal, heapMinFree, heapMaxBlock, stackFree, nowMs / 1000);
    }
#else
    len = (size_t)snprintf(buf, sizeof(buf),
        "@trace uptime_s=%u\r\n",
        nowMs / 1000);
#endif

    if (len > 0 && len < sizeof(buf)) {
        _out->write((const uint8_t*)buf, len);
    }
}

TraceMonitorClass TraceMonitor;

// Zero-code mode: build with -D TRACE_MONITOR_AUTO=1 and the library starts itself,
// without any change to the sketch. Defined after TraceMonitor in this same file, so it
// is constructed after it. Nothing is printed until the sketch calls Serial.begin().
// library.json sets "libArchive": false so the linker keeps this object even though
// the sketch never references the library.
#if defined(TRACE_MONITOR_AUTO) && TRACE_MONITOR_AUTO
#ifndef TRACE_MONITOR_AUTO_INTERVAL_MS
#define TRACE_MONITOR_AUTO_INTERVAL_MS 1000
#endif
namespace {
struct TraceMonitorAutoStart {
    TraceMonitorAutoStart() { TraceMonitor.begin(Serial, TRACE_MONITOR_AUTO_INTERVAL_MS); }
};
TraceMonitorAutoStart traceMonitorAutoStart;
}  // namespace
#endif

#endif
