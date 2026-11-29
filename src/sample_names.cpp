#include "sample_names.h"

#include <string.h>
#include <strings.h>

void samples::basename(const char* path, char* out, size_t out_len) {
  if (out_len == 0) return;
  const char* slash = strrchr(path, '/');
  const char* start = slash ? slash + 1 : path;
  const char* dot   = strrchr(start, '.');
  size_t      n     = dot ? (size_t)(dot - start) : strlen(start);
  if (n >= out_len) n = out_len - 1;
  memcpy(out, start, n);
  out[n] = '\0';
}

bool samples::isWav(const char* name) {
  size_t n = strlen(name);
  return n > 4 && strcasecmp(name + n - 4, ".wav") == 0;
}

void samples::sortPaths(char (*paths)[MAX_PATH], int count) {
  // At most a dozen entries: insertion sort, rows moved whole.
  char tmp[MAX_PATH];
  for (int i = 1; i < count; ++i) {
    memcpy(tmp, paths[i], MAX_PATH);
    int j = i - 1;
    for (; j >= 0 && strcasecmp(paths[j], tmp) > 0; --j) memcpy(paths[j + 1], paths[j], MAX_PATH);
    memcpy(paths[j + 1], tmp, MAX_PATH);
  }
}
