// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Trace contributors

#include <TraceMonitor.h>

void setup() {
  Serial.begin(115200);
  TraceMonitor.begin(Serial, 2000);
}

void loop() {
  TraceMonitor.loopTick();

  Serial.println("Hello from Trace!");
  delay(100);
}
