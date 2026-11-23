#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static pthread_mutex_t first = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t second = PTHREAD_MUTEX_INITIALIZER;
static pthread_barrier_t barrier;
static void check(int error) {
    if (error) { fprintf(stderr, "pthread: %s\n", strerror(error)); exit(1); }
}
static void *worker(void *argument) {
    int id = *(int *)argument;
    pthread_mutex_t *own = id == 1 ? &first : &second;
    pthread_mutex_t *other = id == 1 ? &second : &first;
    check(pthread_mutex_lock(own));
    printf("Thread %d: locked mutex %d\n", id, id);
    int error = pthread_barrier_wait(&barrier);
    if (error != PTHREAD_BARRIER_SERIAL_THREAD) check(error);
    printf("Thread %d: waiting for mutex %d\n", id, 3 - id);
    check(pthread_mutex_lock(other));
    check(pthread_mutex_unlock(other));
    check(pthread_mutex_unlock(own));
    return NULL;
}
int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    puts("Deadlock demo: stop with Ctrl+C or run with timeout 3s ./deadlock");
    check(pthread_barrier_init(&barrier, NULL, 2));
    pthread_t threads[2];
    int ids[] = {1, 2};
    for (int i = 0; i < 2; ++i) check(pthread_create(&threads[i], NULL, worker, &ids[i]));
    for (int i = 0; i < 2; ++i) check(pthread_join(threads[i], NULL));
    check(pthread_barrier_destroy(&barrier));
    check(pthread_mutex_destroy(&first));
    check(pthread_mutex_destroy(&second));
    return 0;
}
