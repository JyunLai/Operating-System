#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sched.h>
#include <time.h>

typedef struct {
    int id;
    double time_wait;
    int policy;
    int priority;
    pthread_barrier_t *barrier;
} thread_args_t;

void busy_wait(double sec) {
    struct timespec start, current;
    clock_gettime(CLOCK_MONOTONIC, &start);
    double elapsed;

    while(1) {
        clock_gettime(CLOCK_MONOTONIC, &current);
        elapsed = (current.tv_sec - start.tv_sec) + (current.tv_nsec - start.tv_nsec) / 1e9;
        if (elapsed >= sec) {
            break;
        }
    }
}

void *thread_func(void *arg) {
    thread_args_t *args = (thread_args_t *)arg;
    pthread_barrier_wait(args->barrier);
    for (int i = 0; i < 3; i++) {
        printf("Thread %d is running\n", args->id);
        busy_wait(args->time_wait);
    }
    pthread_exit(NULL);
}

int main(int argc, char *argv[]) {
    int num_thread = 0;
    double time_wait = 0.0;
    char *policy = NULL;
    char *priority = NULL;
    int opt;

    while ((opt = getopt(argc, argv, "n:t:s:p:")) != -1) {
        switch (opt) {
            case 'n':
                num_thread = atoi(optarg);
                break;
            case 't':
                time_wait = atof(optarg);
                break;
            case 's':
                policy = optarg;
                break;
            case 'p':
                priority = optarg;
                break;
            default:
                fprintf(stderr, "Usage: %s -n <num> -t <time> -s <policy> -p <priority>\n", argv[0]);
                exit(EXIT_FAILURE);
        }
    }
    char *policy_saveptr;
    char *priority_saveptr;
    int *policy_num = malloc(num_thread * sizeof(int));
    int *priority_num = malloc(num_thread * sizeof(int));
    char *policy_token = strtok_r(policy, ",", &policy_saveptr);
    char *priority_token = strtok_r(priority, ",", &priority_saveptr);

    for (int i = 0; i < num_thread; i++) {
        if (strcmp(policy_token, "FIFO") == 0) {
            policy_num[i] = 1;
        }
        else {
            policy_num[i] = 0;
        }
        priority_num[i] = atoi(priority_token);
        
        policy_token = strtok_r(NULL, ",", &policy_saveptr);
        priority_token = strtok_r(NULL, ",", &priority_saveptr);
    }

    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(0, &cpuset);
    sched_setaffinity(0, sizeof(cpu_set_t), &cpuset);

    pthread_t *threads = malloc(num_thread * sizeof(pthread_t));
    thread_args_t *args = malloc(num_thread * sizeof(thread_args_t));
    pthread_barrier_t barrier;

    pthread_barrier_init(&barrier, NULL, num_thread+1);
    for (int i = 0; i < num_thread; i++) {
        args[i].id = i;
        args[i].time_wait = time_wait;
        args[i].policy = policy_num[i];
        args[i].priority = priority_num[i];
        args[i].barrier = &barrier;

        pthread_attr_t attr;
        struct sched_param param;
        pthread_attr_init(&attr);
        pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);
        pthread_attr_setschedpolicy(&attr, args[i].policy);

        if (args[i].policy == 1) {
            param.sched_priority = args[i].priority;
            pthread_attr_setschedparam(&attr, &param);
        }
        pthread_attr_setaffinity_np(&attr, sizeof(cpu_set_t), &cpuset);
        pthread_create(&threads[i], &attr, thread_func, &args[i]);
        pthread_attr_destroy(&attr);
    }
    pthread_barrier_wait(&barrier);
    for (int i = 0; i < num_thread; i++) {
        pthread_join(threads[i], NULL);
    }

    pthread_barrier_destroy(&barrier);
    free(threads);
    free(args);
    free(policy_num);
    free(priority_num);

    return 0;
}