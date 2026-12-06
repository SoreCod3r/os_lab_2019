#include "common.h"

#include <errno.h>
#include <inttypes.h>
#include <stdlib.h>
#include <sys/socket.h>

bool ParseUint64(const char *text, uint64_t *value) {
  if (*text < '0' || *text > '9')
    return false;

  char *end;
  errno = 0;
  uintmax_t parsed = strtoumax(text, &end, 10);
  if (errno == ERANGE || *end != '\0' || parsed > UINT64_MAX)
    return false;

  *value = (uint64_t)parsed;
  return true;
}

static uint64_t AddModulo(uint64_t a, uint64_t b, uint64_t mod) {
  // Both operands are below mod. Subtract first when their sum reaches mod.
  return a >= mod - b ? a - (mod - b) : a + b;
}

uint64_t MultModulo(uint64_t a, uint64_t b, uint64_t mod) {
  uint64_t result = 0;
  a %= mod;
  while (b != 0) {
    if (b % 2 != 0)
      result = AddModulo(result, a, mod);
    a = AddModulo(a, a, mod);
    b /= 2;
  }
  return result;
}

struct Range SplitRange(struct Range range, uint64_t parts, uint64_t index) {
  uint64_t size = range.end - range.begin + 1;
  uint64_t base = size / parts;
  uint64_t remainder = size % parts;
  uint64_t offset = index * base + (index < remainder ? index : remainder);
  uint64_t length = base + (index < remainder);
  uint64_t begin = range.begin + offset;
  return (struct Range){begin, begin + (length - 1)};
}

bool SendAll(int fd, const uint64_t *values, size_t count) {
  const unsigned char *bytes = (const unsigned char *)values;
  size_t remaining = count * sizeof(*values);
  while (remaining > 0) {
    ssize_t sent = send(fd, bytes, remaining, MSG_NOSIGNAL);
    if (sent < 0 && errno == EINTR)
      continue;
    if (sent <= 0) {
      if (sent == 0)
        errno = EPIPE;
      return false;
    }
    bytes += sent;
    remaining -= (size_t)sent;
  }
  return true;
}

int RecvAll(int fd, uint64_t *values, size_t count) {
  unsigned char *bytes = (unsigned char *)values;
  size_t size = count * sizeof(*values);
  size_t remaining = size;
  while (remaining > 0) {
    ssize_t received = recv(fd, bytes, remaining, 0);
    if (received < 0 && errno == EINTR)
      continue;
    if (received < 0)
      return -1;
    if (received == 0) {
      if (remaining == size)
        return 0;
      errno = EPROTO;
      return -1;
    }
    bytes += received;
    remaining -= (size_t)received;
  }
  return 1;
}
