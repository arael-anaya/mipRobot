// AI-GENERATED FILE (Claude, Anthropic), at Ari Anaya's request.
// WiFi, over-the-air firmware upload, and the serial console over TCP port 23.
#pragma once
#include <Arduino.h>

// Behaves like Serial, but goes to both USB and the WiFi client.
// Never blocks on the network: if WiFi cannot keep up, output is dropped.
// Use it from setup()/loop() only.
class ConsoleStream : public Stream {
 public:
  int available() override;
  int read() override;
  int peek() override;
  size_t write(uint8_t b) override;
  size_t write(const uint8_t* data, size_t len) override;
  using Print::write;
};

extern ConsoleStream Console;

void wirelessInit(const char* firmware);  // starts a task on core 0, returns immediately
bool wirelessUpdating();         // true while new firmware is being received
bool wirelessLostClient();       // true once after the WiFi console disconnects
