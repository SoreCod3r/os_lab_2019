#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <getopt.h>
#include <inttypes.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct shared {
    uint64_t mod, result;
    pthread_mutex_t mutex;
};
struct task {
    uint64_t first, count;
    struct shared *shared;
};
static void check(int error, const char *operation) {
    if (error) {
        fprintf(stderr, "%s: %s\n", operation, strerror(error));
        exit(EXIT_FAILURE);
    }
}
/* GCC's 128-bit intermediate prevents overflow before reduction. */
static uint64_t multiply(uint64_t a, uint64_t b, uint64_t mod) {
    return (uint64_t)((__uint128_t)a * b % mod);
}
static void *factorial_part(void *argument) {
    struct task *task = argument;
    struct shared *shared = task->shared;
    uint64_t local = 1 % shared->mod;
    for (uint64_t offset = 0; offset < task->count; ++offset)
        local = multiply(local, task->first + offset, shared->mod);
    check(pthread_mutex_lock(&shared->mutex), "pthread_mutex_lock");
    shared->result = multiply(shared->result, local, shared->mod);
    check(pthread_mutex_unlock(&shared->mutex), "pthread_mutex_unlock");
    return NULL;
}
static int number(const char *text, uint64_t *value) {
    if (!text || !*text) return 0;
    for (const char *p = text; *p; ++p)
        if (*p < '0' || *p > '9') return 0;
    errno = 0;
    char *end;
    uintmax_t parsed = strtoumax(text, &end, 10);
    if (errno || *end || parsed > UINT64_MAX) return 0;
    *value = (uint64_t)parsed;
    return 1;
}
int main(int argc, char **argv) {
    uint64_t k = 0, pnum = 0, mod = 0;
    unsigned seen = 0;
    static const struct option options[] = {
        {"pnum", required_argument, NULL, 'p'},
        {"mod", required_argument, NULL, 'm'},
        {"k", required_argument, NULL, 'k'},
        {NULL, 0, NULL, 0}
    };
    int option;
    while ((option = getopt_long(argc, argv, "k:p:m:", options, NULL)) != -1) {
        uint64_t value;
        if (!number(optarg, &value)) goto usage;
        if (option == 'k' && !(seen & 1)) { k = value; seen |= 1; }
        else if (option == 'p' && !(seen & 2)) { pnum = value; seen |= 2; }
        else if (option == 'm' && !(seen & 4)) { mod = value; seen |= 4; }
        else goto usage;
    }
    if (seen != 7 || optind != argc || !pnum || !mod) goto usage;
    /* Empty ranges need no workers; for 0! keep one empty range. */
    uint64_t workers = k && pnum > k ? k : pnum;
    if (!k) workers = 1;
    if (workers > SIZE_MAX / sizeof(pthread_t) ||
        workers > SIZE_MAX / sizeof(struct task)) goto usage;
    pthread_t *threads = calloc((size_t)workers, sizeof(*threads));
    struct task *tasks = calloc((size_t)workers, sizeof(*tasks));
    if (!threads || !tasks) {
        perror("calloc"); free(threads); free(tasks); return 1;
    }
    struct shared shared = {.mod = mod, .result = 1 % mod};
    check(pthread_mutex_init(&shared.mutex, NULL), "pthread_mutex_init");
    uint64_t base = k / workers, remainder = k % workers, completed = 0;
    size_t created = 0;
    int error = 0;
    for (size_t i = 0; i < (size_t)workers; ++i) {
        uint64_t count = base + (i < remainder);
        tasks[i] = (struct task){completed + 1, count, &shared};
        error = pthread_create(&threads[i], NULL, factorial_part, &tasks[i]);
        if (error) break;
        ++created;
        completed += count;
    }
    for (size_t i = 0; i < created; ++i)
        check(pthread_join(threads[i], NULL), "pthread_join");
    check(pthread_mutex_destroy(&shared.mutex), "pthread_mutex_destroy");
    free(tasks); free(threads);
    if (error) { fprintf(stderr, "pthread_create: %s\n", strerror(error)); return 1; }
    printf("%" PRIu64 "! mod %" PRIu64 " = %" PRIu64 "\n", k, mod, shared.result);
    printf("Threads used: %" PRIu64 " (requested: %" PRIu64 ")\n", workers, pnum);
    return 0;
usage:
    fprintf(stderr, "Usage: %s -k N --pnum=N --mod=N (k >= 0, pnum > 0, mod > 0)\n", argv[0]);
    return 1;
}
