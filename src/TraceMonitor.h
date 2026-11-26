// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Trace contributors

#ifndef TRACEMONITOR_H
#define TRACEMONITOR_H

#include <Arduino.h>

#if defined(TRACE_MONITOR) && TRACE_MONITOR == 0

struct TraceMonitorClass {
    void begin(Stream& = Serial, uint32_t = 1000) {}
    void setInterval(uint32_t) {}
    void stop() {}
    void loopTick() {}
};

namespace {
    TraceMonitorClass TraceMonitor;
}

#else

class TraceMonitorClass {
public:
    void begin(Stream& out = Serial, uint32_t intervalMs = 1000);
    void setInterval(uint32_t intervalMs);
    void stop();
    void loopTick();

private:
    Stream* _out = nullptr;
    uint32_t _intervalMs = 1000;
    volatile bool _running = false;
    uint32_t _lastReportMs = 0;

#if defined(ESP8266)
    uint32_t _iterations = 0;
    uint32_t _loopMaxUs = 0;
    uint32_t _lastLoopUs = 0;
    uint32_t _heapTotalAtBegin = 0;
    bool _onRecurrent();
#elif defined(ESP32)
    TaskHandle_t _taskHandle = nullptr;
    TaskHandle_t _loopTaskHandle = nullptr;
    uint32_t _lastLoopTickUs = 0;
    volatile uint32_t _tickCount = 0;
    volatile uint32_t _tickMaxDeltaUs = 0;
    static void _taskLoopStatic(void* arg);
    void _taskLoop();
#endif

    void _printReport(uint32_t nowMs);
};

extern TraceMonitorClass TraceMonitor;

#endif

#endif
