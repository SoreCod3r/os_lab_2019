#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <time.h>
#include <getopt.h>
#include <pthread.h>

#include <utils.h>
#include "sum_lib.h"

void *ThreadSum(void *args) {
    struct SumArgs *sum_args = (struct SumArgs *)args;
    return (void *)(size_t)Sum(sum_args); 
}

int main(int argc, char **argv) {
    uint32_t array_size = 0;
    uint32_t seed = 0;
    uint32_t threads_num = 0;

    while (true) {
        static struct option options[] = {
            {"seed", required_argument, 0, 0},
            {"array_size", required_argument, 0, 0},
            {"threads_num", required_argument, 0, 0},
            {0, 0, 0, 0}
        };

        int option_index = 0;
        int c = getopt_long(argc, argv, "", options, &option_index);
        if (c == -1) break;

        switch (c) {
            case 0:
                switch (option_index) {
                    case 0:
                        seed = atoi(optarg);
                        break;
                    case 1:
                        array_size = atoi(optarg);
                        break;
                    case 2:
                        threads_num = atoi(optarg);
                        break;
                }
                break;
            default:
                printf("Error: unknown option\n");
                return 1;
        }
    }

    if (array_size <= 0 || threads_num <= 0) {
        printf("Error: array_size and threads_num must be positive\n");
        return 1;
    }

    int *array = malloc(sizeof(int) * array_size);
    if (!array) return 1;
    GenerateArray(array, array_size, seed);

    pthread_t *threads = malloc(sizeof(pthread_t) * threads_num);
    struct SumArgs *args = malloc(sizeof(struct SumArgs) * threads_num);

    uint32_t chunk_size = array_size / threads_num;
    uint32_t remainder = array_size % threads_num;
    uint32_t current_start = 0;

    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);

    for (uint32_t i = 0; i < threads_num; i++) {
        args[i].array = array;
        args[i].begin = current_start;
        args[i].end = current_start + chunk_size + (i < remainder ? 1 : 0);
        
        current_start = args[i].end;

        if (pthread_create(&threads[i], NULL, ThreadSum, (void *)&args[i])) {
            printf("Error: pthread_create failed!\n");
            return 1;
        }
    }

    int total_sum = 0;
    for (uint32_t i = 0; i < threads_num; i++) {
        void *thread_result;
        pthread_join(threads[i], &thread_result); 
        total_sum += (int)(size_t)thread_result;
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    
    double time_taken = (end.tv_sec - start.tv_sec) + 
                        (end.tv_nsec - start.tv_nsec) / 1e9;

    printf("Total sum: %d\n", total_sum);
    printf("Time taken: %f seconds\n", time_taken);

    free(array);
    free(threads);
    free(args);

    return 0;
}