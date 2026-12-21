#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <string>

namespace text_utils {

// Parses "YYYY-MM-DDTHH:MM" into minutes since midnight (0..1439). Returns 0 on invalid input.
inline int parseIsoMinutes(const char *iso) {
  if (!iso || strlen(iso) < 16) return 0;
  if (iso[11] < '0' || iso[11] > '9' || iso[12] < '0' || iso[12] > '9' ||
      iso[14] < '0' || iso[14] > '9' || iso[15] < '0' || iso[15] > '9') {
    return 0;
  }
  int hh = (iso[11] - '0') * 10 + (iso[12] - '0');
  int mm = (iso[14] - '0') * 10 + (iso[15] - '0');
  if (hh < 0 || hh > 23 || mm < 0 || mm > 59) return 0;
  return hh * 60 + mm;
}

// Truncates a UTF-8 string to at most maxChars Unicode codepoints without splitting multi-byte sequences.
inline size_t utf8Truncate(const char *src, char *dst, size_t dstSize, size_t maxChars) {
  if (!dst || dstSize == 0) return 0;
  if (!src) {
    dst[0] = '\0';
    return 0;
  }
  size_t i = 0;
  size_t out = 0;
  size_t chars = 0;
  while (src[i] != '\0' && chars < maxChars) {
    uint8_t c = (uint8_t)src[i];
    size_t seqLen = 1;
    if ((c & 0x80) == 0x00)      seqLen = 1;
    else if ((c & 0xE0) == 0xC0) seqLen = 2;
    else if ((c & 0xF0) == 0xE0) seqLen = 3;
    else if ((c & 0xF8) == 0xF0) seqLen = 4;

    if (out + seqLen >= dstSize) break;
    // Verify remaining bytes exist before copying
    bool complete = true;
    for (size_t k = 1; k < seqLen; k++) {
      if (src[i + k] == '\0') {
        complete = false;
        break;
      }
    }
    if (!complete) break;

    for (size_t k = 0; k < seqLen; k++) {
      dst[out++] = src[i++];
    }
    chars++;
  }
  dst[out] = '\0';
  return out;
}

// Escapes HTML special characters including single quotes (safe for single- and double-quoted attributes).
inline std::string htmlEscapeStd(const char *src) {
  if (!src) return "";
  std::string out;
  out.reserve(strlen(src) + 8);
  for (size_t i = 0; src[i] != '\0'; i++) {
    switch (src[i]) {
      case '&':  out += "&amp;";  break;
      case '<':  out += "&lt;";   break;
      case '>':  out += "&gt;";   break;
      case '"':  out += "&quot;"; break;
      case '\'': out += "&#39;";  break;
      default:   out += src[i];   break;
    }
  }
  return out;
}

}  // namespace text_utils
