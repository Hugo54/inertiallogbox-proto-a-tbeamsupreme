#pragma once
// Debug log on SD (debug_NNNN.log). Only active with -DDEBUG_SD_LOG=1.
// Knows nothing about the other components: receives text lines only.
#include <Arduino.h>

namespace DebugLog {
// Opens /debug_NNNN.log (next free number) and writes the lines buffered in RAM since boot.
// Call once, right after SdCard::begin() succeeded. Returns false on failure (no-op if disabled).
bool attach();

// Flushes the file about once per second (SD_FLUSH_INTERVAL_MS). Call from loop(); non-blocking apart from the SD write.
void service(uint32_t nowMs);
}  // namespace DebugLog
