#include "CsvFile.h"
#include "board_config.h"
#include <SD.h>

static const char *TAG = "CSV";

bool CsvFile::open(const char *path, const char *header) {
  close();
  _file = SD.open(path, FILE_WRITE);
  if (!_file) {
    LOGE(TAG, "ouverture impossible : %s", path);
    return false;
  }
  _open = true;
  _len = 0;
  _lines = 0;
  _lastFlushMs = millis();
  _file.println(header);
  LOGI(TAG, "ouvert : %s", path);
  return true;
}

// Écrit le buffer interne sur la carte.
void CsvFile::drain() {
  if (_len == 0) return;
  _file.write(_buf, _len);
  _len = 0;
}

bool CsvFile::writeLine(const char *line) {
  if (!_open) return false;
  size_t n = strlen(line);
  if (n + 1 > BUF_SIZE) return false;
  if (_len + n + 1 > BUF_SIZE) drain();
  memcpy(_buf + _len, line, n);
  _len += n;
  _buf[_len++] = '\n';
  _lines++;
  return true;
}

void CsvFile::service(uint32_t nowMs) {
  if (!_open) return;
  if ((uint32_t)(nowMs - _lastFlushMs) < SD_FLUSH_INTERVAL_MS) return;
  _lastFlushMs = nowMs;
  drain();
  _file.flush();
}

void CsvFile::close() {
  if (!_open) return;
  drain();
  _file.flush();
  _file.close();
  _open = false;
}
