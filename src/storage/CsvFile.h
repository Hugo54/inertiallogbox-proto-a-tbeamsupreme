#pragma once
// Fichier CSV bufferisé sur SD. Ne connaît pas le contenu : reçoit des lignes formatées.
// Prérequis : SdCard::begin() a réussi.
#include <Arduino.h>
#include <FS.h>

class CsvFile {
public:
  // Ouvre `path` en écriture et écrit l'en-tête. Retourne false en cas d'échec.
  bool open(const char *path, const char *header);

  // Ajoute une ligne (sans '\n'). Bufferisé : écrit sur SD quand le buffer est plein.
  // Une écriture SD peut durer quelques ms.
  bool writeLine(const char *line);

  // Vide buffer + cache SD si SD_FLUSH_INTERVAL_MS s'est écoulé. A appeler dans loop().
  void service(uint32_t nowMs);

  // Vide le buffer et ferme le fichier (appel obligatoire à l'arrêt).
  void close();

  bool isOpen() const { return _open; }
  uint32_t lines() const { return _lines; }

private:
  void drain();

  static constexpr size_t BUF_SIZE = 4096;
  File _file;
  uint8_t _buf[BUF_SIZE];
  size_t _len = 0;
  bool _open = false;
  uint32_t _lines = 0;
  uint32_t _lastFlushMs = 0;
};
