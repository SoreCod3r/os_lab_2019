#include "common.h"

#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <getopt.h>
#include <inttypes.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct ServerTask {
  struct sockaddr_in address;
  struct Range range;
  uint64_t mod;
  uint64_t result;
  pthread_t thread;
  int error;
};

static bool LoadServers(const char *path, struct ServerTask **tasks,
                        size_t *count) {
  FILE *file = fopen(path, "r");
  if (file == NULL) {
    perror(path);
    return false;
  }

  char *line = NULL;
  size_t capacity = 0;
  size_t allocated = 0;
  size_t line_number = 0;
  bool ok = true;
  while (getline(&line, &capacity, file) >= 0) {
    ++line_number;
    char *start = line;
    while (isspace((unsigned char)*start))
      ++start;
    char *end = start + strlen(start);
    while (end > start && isspace((unsigned char)end[-1]))
      *--end = '\0';
    if (*start == '\0')
      continue;

    struct sockaddr_in address = {.sin_family = AF_INET};
    char *separator = strchr(start, ':');
    uint64_t port;
    if (separator != NULL)
      *separator = '\0';
    if (separator == NULL ||
        inet_pton(AF_INET, start, &address.sin_addr) != 1 ||
        !ParseUint64(separator + 1, &port) || port == 0 || port > UINT16_MAX) {
      fprintf(stderr, "%s:%zu: expected IPv4:port\n", path, line_number);
      ok = false;
      break;
    }
    address.sin_port = htons((uint16_t)port);

    if (*count == allocated) {
      size_t next = allocated == 0 ? 8 : allocated * 2;
      if (next < allocated || next > SIZE_MAX / sizeof(**tasks)) {
        fprintf(stderr, "Too many servers\n");
        ok = false;
        break;
      }
      struct ServerTask *resized = realloc(*tasks, next * sizeof(**tasks));
      if (resized == NULL) {
        perror("realloc");
        ok = false;
        break;
      }
      *tasks = resized;
      allocated = next;
    }
    (*tasks)[(*count)++] = (struct ServerTask){.address = address};
  }
  if (ok && !feof(file)) {
    perror(path);
    ok = false;
  }
  if (ok && *count == 0) {
    fprintf(stderr, "%s: no servers\n", path);
    ok = false;
  }

  free(line);
  fclose(file);
  return ok;
}

static void *RequestProduct(void *arg) {
  struct ServerTask *task = arg;
  int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0) {
    task->error = errno;
    return NULL;
  }

  uint64_t request[] = {task->range.begin, task->range.end, task->mod};
  if (connect(fd, (const struct sockaddr *)&task->address,
              sizeof(task->address)) < 0 ||
      !SendAll(fd, request, sizeof(request) / sizeof(request[0]))) {
    task->error = errno;
  } else {
    int received = RecvAll(fd, &task->result, 1);
    if (received < 0)
      task->error = errno;
    else if (received == 0)
      task->error = ECONNRESET;
    else if (task->result >= task->mod)
      task->error = EPROTO;
  }

  close(fd);
  return NULL;
}

static bool Compute(struct ServerTask *tasks, size_t count, uint64_t k,
                    uint64_t mod, uint64_t *result) {
  *result = 1 % mod;
  if (k < count)
    count = (size_t)k;

  size_t started = 0;
  for (; started < count; ++started) {
    struct ServerTask *task = &tasks[started];
    task->range = SplitRange((struct Range){1, k}, count, started);
    task->mod = mod;
    int error = pthread_create(&task->thread, NULL, RequestProduct, task);
    if (error != 0) {
      fprintf(stderr, "pthread_create: %s\n", strerror(error));
      break;
    }
  }

  bool ok = started == count;
  for (size_t i = 0; i < started; ++i) {
    struct ServerTask *task = &tasks[i];
    pthread_join(task->thread, NULL);
    if (task->error != 0) {
      char ip[INET_ADDRSTRLEN];
      inet_ntop(AF_INET, &task->address.sin_addr, ip, sizeof(ip));
      fprintf(stderr, "%s:%u: %s\n", ip,
              (unsigned)ntohs(task->address.sin_port), strerror(task->error));
      ok = false;
    } else {
      *result = MultModulo(*result, task->result, mod);
    }
  }
  return ok;
}

int main(int argc, char **argv) {
  static const struct option options[] = {
      {"k", required_argument, NULL, 'k'},
      {"mod", required_argument, NULL, 'm'},
      {"servers", required_argument, NULL, 's'},
      {0, 0, NULL, 0},
  };
  uint64_t k = 0;
  uint64_t mod = 0;
  bool has_k = false;
  bool valid = true;
  const char *path = NULL;
  int option;

  while ((option = getopt_long(argc, argv, "", options, NULL)) != -1) {
    switch (option) {
    case 'k':
      has_k = ParseUint64(optarg, &k);
      valid = valid && has_k;
      break;
    case 'm':
      valid = ParseUint64(optarg, &mod) && valid;
      break;
    case 's':
      path = optarg;
      break;
    default:
      valid = false;
    }
  }
  if (!valid || !has_k || mod == 0 || path == NULL || optind != argc) {
    fprintf(stderr, "Usage: %s --k 20 --mod 1009 --servers servers.txt\n", argv[0]);
    return EXIT_FAILURE;
  }

  struct ServerTask *tasks = NULL;
  size_t count = 0;
  uint64_t answer;
  bool ok = LoadServers(path, &tasks, &count) &&
            Compute(tasks, count, k, mod, &answer);
  free(tasks);
  if (!ok)
    return EXIT_FAILURE;

  printf("answer: %" PRIu64 "\n", answer);
  return EXIT_SUCCESS;
}
