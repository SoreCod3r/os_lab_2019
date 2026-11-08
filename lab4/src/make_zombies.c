#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main() {
    pid_t pid = fork();

    if (pid < 0) {
        perror("fork failed");
        return 1;
    }

    if (pid == 0) {
        sleep(5);
        printf("Ребенок (PID: %d) родился и сразу умирает.\n", getpid());
        _exit(0); // Завершаемся. (Используем _exit, чтобы не дублировать буферы)
    } else {
        printf("Родитель (PID: %d) создал ребенка (PID: %d).\n", getpid(), pid);
        printf("Родитель НЕ вызывает wait() и уходит в сон на 60 секунд.\n");
        sleep(5); // Спим. В это время ребенок будет зомби.
    }

    return 0;
}