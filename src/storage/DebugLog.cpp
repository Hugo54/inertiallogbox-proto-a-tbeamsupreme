#include "DebugLog.h"
#include "board_config.h"
#include <SD.h>
#include <stdarg.h>

#if DEBUG_SD_LOG
// Boot lines are kept here until the SD card is mounted (static buffer, no heap).
static char s_boot[6144];
static size_t s_bootLen = 0;
static File s_file;
static bool s_open = false;
static uint32_t s_lastFlushMs = 0;
#endif

// Formats one log line, prints it on Serial and (if enabled) copies it to the SD log.
// Not for use in ISRs. The SD write is short (buffered by the FS) but not zero.
void logEmit(const char *level, const char *tag, const char *fmt, ...) {
  char msg[160];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(msg, sizeof(msg), fmt, ap);
  va_end(ap);
  char line[200];
  int n = snprintf(line, sizeof(line), "[%lu][%s][%s] %s\n", (unsigned long)millis(), level, tag, msg);
  Serial.print(line);
#if DEBUG_SD_LOG
  if (n < 0) return;
  if (n >= (int)sizeof(line)) n = sizeof(line) - 1;
  if (s_open) {
    s_file.write((const uint8_t *)line, n);
  } else if (s_bootLen + n <= sizeof(s_boot)) {
    memcpy(s_boot + s_bootLen, line, n);
    s_bootLen += n;
  }
#else
  (void)n;
#endif
}

namespace DebugLog {
bool attach() {
#if DEBUG_SD_LOG
  char path[24];
  for (uint16_t id = 1; id < 10000; id++) {
    snprintf(path, sizeof(path), "/debug_%04u.log", id);
    if (!SD.exists(path)) break;
  }
  s_file = SD.open(path, FILE_WRITE);
  if (!s_file) {
    Serial.printf("[E][DBG] cannot open %s\n", path);
    return false;
  }
  s_file.write((const uint8_t *)s_boot, s_bootLen);
  s_bootLen = 0;
  s_open = true;
  s_lastFlushMs = millis();
  logEmit("I", "DBG", "debug log: %s", path);
  return true;
#else
  return false;
#endif
}

void service(uint32_t nowMs) {
#if DEBUG_SD_LOG
  if (s_open && (uint32_t)(nowMs - s_lastFlushMs) >= SD_FLUSH_INTERVAL_MS) {
    s_lastFlushMs = nowMs;
    s_file.flush();
  }
#else
  (void)nowMs;
#endif
}
}  // namespace DebugLog
