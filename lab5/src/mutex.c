/* Build with -DUSE_MUTEX to protect the shared read-modify-write. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int common;
#ifdef USE_MUTEX
static pthread_mutex_t mut = PTHREAD_MUTEX_INITIALIZER;
#endif
static void check(int error, const char *operation) {
    if (error) {
        fprintf(stderr, "%s: %s\n", operation, strerror(error));
        exit(EXIT_FAILURE);
    }
}
static void *increment(void *argument) {
    const char *name = argument;
    for (int i = 0; i < 50; ++i) {
#ifdef USE_MUTEX
        check(pthread_mutex_lock(&mut), "pthread_mutex_lock");
#endif
        printf("doing %s thing\n", name);
        int work = common;
        printf("counter = %d\n", work);
        ++work;
        /* volatile preserves the delay even in an optimized build.
           It does not synchronize accesses to common. */
        for (volatile unsigned long k = 0; k < 500000; ++k) {}
        common = work;
#ifdef USE_MUTEX
        check(pthread_mutex_unlock(&mut), "pthread_mutex_unlock");
#endif
    }
    return NULL;
}
int main(void) {
    pthread_t first, second;
    check(pthread_create(&first, NULL, increment, "one"), "pthread_create");
    check(pthread_create(&second, NULL, increment, "another"), "pthread_create");
    check(pthread_join(first, NULL), "pthread_join");
    check(pthread_join(second, NULL), "pthread_join");
    printf("All done, counter = %d\n", common);
#ifdef USE_MUTEX
    check(pthread_mutex_destroy(&mut), "pthread_mutex_destroy");
#endif
    return 0;
}
