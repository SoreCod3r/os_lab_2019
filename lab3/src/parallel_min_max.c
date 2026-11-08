#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>

#include <getopt.h>

#include "find_min_max.h"
#include "utils.h"

static volatile sig_atomic_t g_timed_out = 0;
static volatile sig_atomic_t g_child_count = 0;
static pid_t *g_child_pids = NULL;

void my_handler(int signum)
{
    (void)signum;
    g_timed_out = 1;
    for (int i = 0; i < g_child_count; i++) {
        kill(g_child_pids[i], SIGKILL);
    }
}

int main(int argc, char **argv)
{
    int seed = -1;
    int array_size = -1;
    int pnum = -1;
    int timeout = 0;
    bool with_files = false;

    while (true) {
        static struct option options[] = {
            {"seed",       required_argument, 0, 0},
            {"array_size", required_argument, 0, 0},
            {"pnum",       required_argument, 0, 0},
            {"timeout",    required_argument, 0, 0},
            {"by_files",   no_argument,       0, 'f'},
            {0, 0, 0, 0}
        };

        int option_index = 0;
        int c = getopt_long(argc, argv, "f", options, &option_index);
        if (c == -1) break;

        switch (c) {
        case 0:
            switch (option_index) {
            case 0:
                seed = atoi(optarg);
                if (seed < 0) { printf("Seed cannot be negative\n"); return -1; }
                break;
            case 1:
                array_size = atoi(optarg);
                if (array_size <= 0) { printf("Array_size should be more than 0\n"); return -1; }
                break;
            case 2:
                pnum = atoi(optarg);
                if (pnum <= 0) { printf("pnum should be positive\n"); return -1; }
                break;
            case 3:
                timeout = atoi(optarg);
                if (timeout <= 0) { printf("timeout should be positive\n"); return -1; }
                break;
            case 4:
                with_files = true;
                break;
            default:
                printf("Index %d is out of options\n", option_index);
            }
            break;
        case 'f':
            with_files = true;
            break;
        case '?':
            break;
        default:
            printf("getopt returned character code 0%o?\n", c);
        }
    }

    if (optind < argc) {
        printf("Has at least one no option argument\n");
        return 1;
    }
    if (seed == -1 || array_size == -1 || pnum == -1) {
        printf("Usage: %s --seed \"num\" --array_size \"num\" --pnum \"num\" [--timeout \"sec\"] [-f]\n",
               argv[0]);
        return 1;
    }

    int *array = malloc(sizeof(int) * array_size);
    GenerateArray(array, array_size, seed);
    int active_child_processes = 0;

    int pipes[pnum][2];
    if (!with_files) {
        for (int i = 0; i < pnum; i++) {
            if (pipe(pipes[i]) == -1) {
                perror("pipe");
                free(array);
                return 1;
            }
        }
    }

    if (timeout > 0) {
        g_child_pids = malloc(sizeof(pid_t) * pnum);
        if (!g_child_pids) {
            perror("malloc");
            if (!with_files) {
                for (int i = 0; i < pnum; i++) { close(pipes[i][0]); close(pipes[i][1]); }
            }
            free(array);
            return 1;
        }
    }

    struct timeval start_time;
    gettimeofday(&start_time, NULL);

    for (int i = 0; i < pnum; i++) {
        pid_t child_pid = fork();
        if (child_pid >= 0) {
            active_child_processes += 1;

            if (child_pid == 0) {
                /* ============== ДОЧЕРНИЙ ПРОЦЕСС ============== */
                unsigned int start = i * (array_size / pnum);
                unsigned int end = (i == pnum - 1) ? array_size
                                                   : (i + 1) * (array_size / pnum);
                struct MinMax local = GetMinMax(array, start, end);

                if (with_files) {
                    char filename[64];
                    snprintf(filename, sizeof(filename), "min_max_%d.tmp", i);
                    FILE *f = fopen(filename, "w");
                    if (!f) { perror("fopen for write"); _exit(1); }
                    fprintf(f, "%d %d\n", local.min, local.max);
                    fclose(f);
                } else {
                    for (int j = 0; j < pnum; j++) {
                        if (j != i) { close(pipes[j][0]); close(pipes[j][1]); }
                    }
                    close(pipes[i][0]);
                    if (write(pipes[i][1], &local.min, sizeof(int)) != sizeof(int) ||
                        write(pipes[i][1], &local.max, sizeof(int)) != sizeof(int)) {
                        perror("write to pipe");
                        _exit(1);
                    }
                    close(pipes[i][1]);
                }
                _exit(0);
            }

            /* ============== РОДИТЕЛЬ после fork ============== */
            if (timeout > 0) {
                g_child_pids[g_child_count++] = child_pid;
            }
        } else {
            printf("Fork failed!\n");
            if (!with_files) {
                for (int j = 0; j < pnum; j++) { close(pipes[j][0]); close(pipes[j][1]); }
            }
            free(g_child_pids);
            free(array);
            return 1;
        }
    }

    /* ============== РОДИТЕЛЬСКИЙ ПРОЦЕСС ============== */
    if (!with_files) {
        for (int i = 0; i < pnum; i++) close(pipes[i][1]);
    }

    if (timeout > 0) {
        signal(SIGALRM, my_handler);
        alarm((unsigned)timeout);
    }

    while (active_child_processes > 0) {
        pid_t w = wait(NULL);
        if (w > 0) {
            active_child_processes -= 1;
        } else if (w < 0) {
            if (errno == EINTR) continue;   /* прервал SIGALRM — обработчик уже разослал SIGKILL */
            if (errno == ECHILD) break;
            break;
        }
    }

    if (timeout > 0) alarm(0);

    if (g_timed_out) {
        fprintf(stderr, "Timeout exceeded (%d s): all children killed\n", timeout);
        if (!with_files) {
            for (int i = 0; i < pnum; i++) close(pipes[i][0]);
        } else {
            for (int i = 0; i < pnum; i++) {
                char filename[64];
                snprintf(filename, sizeof(filename), "min_max_%d.tmp", i);
                remove(filename);
            }
        }
        free(g_child_pids);
        free(array);
        return 124;
    }

    struct MinMax min_max;
    min_max.min = INT_MAX;
    min_max.max = INT_MIN;

    for (int i = 0; i < pnum; i++) {
        int min = INT_MAX;
        int max = INT_MIN;

        if (with_files) {
            char filename[64];
            snprintf(filename, sizeof(filename), "min_max_%d.tmp", i);
            FILE *f = fopen(filename, "r");
            if (!f) { perror("fopen for read"); continue; }
            if (fscanf(f, "%d %d", &min, &max) != 2) {
                perror("fscanf");
                fclose(f);
                remove(filename);
                continue;
            }
            fclose(f);
            remove(filename);
        } 
        else 
        {
            if (read(pipes[i][0], &min, sizeof(int)) != sizeof(int) ||
                read(pipes[i][0], &max, sizeof(int)) != sizeof(int)){
                perror("read from pipe");
                continue;
            }
            close(pipes[i][0]);
        }

        if (min < min_max.min) min_max.min = min;
        if (max > min_max.max) min_max.max = max;
    }

    struct timeval finish_time;
    gettimeofday(&finish_time, NULL);

    double elapsed_time = (finish_time.tv_sec - start_time.tv_sec) * 1000.0;
    elapsed_time += (finish_time.tv_usec - start_time.tv_usec) / 1000.0;

    free(g_child_pids);
    free(array);

    printf("Min: %d\n", min_max.min);
    printf("Max: %d\n", min_max.max);
    printf("Elapsed time: %fms\n", elapsed_time);
    fflush(NULL);
    return 0;
}