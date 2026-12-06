#include "common.h"

#include <errno.h>
#include <getopt.h>
#include <inttypes.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

struct FactorialTask {
  struct Range range;
  uint64_t mod;
  uint64_t result;
  pthread_t thread;
};

static void *ThreadFactorial(void *arg) {
  struct FactorialTask *task = arg;
  uint64_t result = 1 % task->mod;
  uint64_t factor = task->range.begin;
  while (result != 0) {
    result = MultModulo(result, factor, task->mod);
    if (factor == task->range.end)
      break;
    ++factor;
  }
  task->result = result;
  return NULL;
}

static bool Compute(struct Range range, uint64_t mod, size_t count,
                    uint64_t *result) {
  uint64_t size = range.end - range.begin + 1;
  if (size < count)
    count = (size_t)size;

  struct FactorialTask *tasks = calloc(count, sizeof(*tasks));
  if (tasks == NULL) {
    perror("calloc");
    return false;
  }

  size_t started = 0;
  for (; started < count; ++started) {
    struct FactorialTask *task = &tasks[started];
    task->range = SplitRange(range, count, started);
    task->mod = mod;
    int error = pthread_create(&task->thread, NULL, ThreadFactorial, task);
    if (error != 0) {
      fprintf(stderr, "pthread_create: %s\n", strerror(error));
      break;
    }
  }

  *result = 1 % mod;
  for (size_t i = 0; i < started; ++i) {
    pthread_join(tasks[i].thread, NULL);
    *result = MultModulo(*result, tasks[i].result, mod);
  }
  free(tasks);
  return started == count;
}

static void ServeClient(int fd, size_t threads) {
  uint64_t request[3];
  int received;
  while ((received = RecvAll(fd, request, 3)) == 1) {
    struct Range range = {request[0], request[1]};
    uint64_t mod = request[2];
    if (range.begin == 0 || range.end < range.begin || mod == 0) {
      fprintf(stderr, "Invalid range or modulus\n");
      return;
    }
    printf("Receive: %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
           range.begin, range.end, mod);

    uint64_t total;
    if (!Compute(range, mod, threads, &total))
      return;
    printf("Total: %" PRIu64 "\n", total);
    fflush(stdout);

    if (!SendAll(fd, &total, 1)) {
      perror("send");
      return;
    }
  }
  if (received < 0)
    perror("recv");
}

int main(int argc, char **argv) {
  static const struct option options[] = {
      {"port", required_argument, NULL, 'p'},
      {"tnum", required_argument, NULL, 't'},
      {0, 0, NULL, 0},
  };
  uint64_t port = 0;
  uint64_t threads = 0;
  bool valid = true;
  int option;

  while ((option = getopt_long(argc, argv, "", options, NULL)) != -1) {
    switch (option) {
    case 'p':
      valid = ParseUint64(optarg, &port) && valid;
      break;
    case 't':
      valid = ParseUint64(optarg, &threads) && valid;
      break;
    default:
      valid = false;
    }
  }
  if (!valid || port == 0 || port > UINT16_MAX ||
      threads == 0 || threads > SIZE_MAX / sizeof(struct FactorialTask) ||
      optind != argc) {
    fprintf(stderr, "Usage: %s --port 20001 --tnum 4\n", argv[0]);
    return EXIT_FAILURE;
  }

  int server_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (server_fd < 0) {
    perror("socket");
    return EXIT_FAILURE;
  }

  struct sockaddr_in address = {
      .sin_family = AF_INET,
      .sin_port = htons((uint16_t)port),
      .sin_addr.s_addr = htonl(INADDR_ANY),
  };
  int reuse = 1;
  if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) {
    perror("setsockopt");
  } else if (bind(server_fd, (const struct sockaddr *)&address,
                  sizeof(address)) < 0) {
    perror("bind");
  } else if (listen(server_fd, 128) < 0) {
    perror("listen");
  } else {
    printf("Server listening at %" PRIu64 "\n", port);
    fflush(stdout);
    while (true) {
      int fd = accept(server_fd, NULL, NULL);
      if (fd < 0) {
        if (errno == EINTR)
          continue;
        perror("accept");
        break;
      }
      ServeClient(fd, (size_t)threads);
      close(fd);
    }
  }

  close(server_fd);
  return EXIT_FAILURE;
}
