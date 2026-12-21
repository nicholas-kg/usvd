#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <omp.h>
#include <time.h>


#define TASK_CUTOFF 10000 

static void create_array(int *arr, long n) {
    unsigned int seed = 42;
    for (long i = 0; i < n; i++) {
        arr[i] = (int)rand_r(&seed);
    }
}

static int is_sorted(const int *arr, long n) {
    for (long i = 1; i < n; i++) {
        if (arr[i] < arr[i - 1]) {
            return 0;
        }
    }
    return 1;
}

static void merge(int *arr, int *tmp, long left, long mid, long right) {
    long i = left;
    long j = mid + 1;
    long k = left;

    while (i <= mid && j <= right) {
        if (arr[i] <= arr[j]) {
            tmp[k++] = arr[i++];
        } else {
            tmp[k++] = arr[j++];
        }
    }
    while (i <= mid) {
        tmp[k++] = arr[i++];
    }
    while (j <= right) {
        tmp[k++] = arr[j++];
    }

    memcpy(arr + left, tmp + left, (size_t)(right - left + 1) * sizeof(int));
}

//Serial Mergesort
static void mergesort_serial(int *arr, int *tmp, long left, long right) {
    if (left >= right) return;

    long mid = left + (right - left) / 2;
    mergesort_serial(arr, tmp, left, mid);
    mergesort_serial(arr, tmp, mid + 1, right);
    merge(arr, tmp, left, mid, right);
}


//Parallel mergesort
static void mergesort_parallel(int *arr, int *tmp, long left, long right) {
    if (left >= right) return;

    long mid = left + (right - left) / 2;
    long size = right - left + 1;

    //create task only if size > threshold
    #pragma omp task shared(arr, tmp) if(size > TASK_CUTOFF)
    mergesort_parallel(arr, tmp, left, mid);

    #pragma omp task shared(arr, tmp) if(size > TASK_CUTOFF)
    mergesort_parallel(arr, tmp, mid + 1, right);

    //Waiting for both mergesort to complete
    #pragma omp taskwait
    merge(arr, tmp, left, mid, right);
}

int main(int argc, char **argv) {
    if (argc != 4) {
        fprintf(stderr, "Usage: %s <array_size> <mode: serial|parallel> <num_threads>\n", argv[0]);
        return 1;
    }

    int n = atoi(argv[1]);
    const char *mode = argv[2];
    int num_threads = atoi(argv[3]);

    if (n <= 0 || num_threads <= 0) {
        fprintf(stderr, "Error: array_size and num_threads must be positive\n");
        return 1;
    }

    int *arr = malloc(n * sizeof(int));
    int *tmp = malloc(n * sizeof(int));
    if (!arr || !tmp) {
        fprintf(stderr, "Error: memory allocation failed.\n");
        free(arr);
        free(tmp);
        return 1;
    }

    create_array(arr, n);

    struct timespec start,end;
    double time_elapsed;
    srand(time(NULL));


    if (strcmp(mode, "serial") == 0) {
        clock_gettime(CLOCK_MONOTONIC, &start);
        mergesort_serial(arr, tmp, 0, n - 1);
        clock_gettime(CLOCK_MONOTONIC, &end);
        time_elapsed = (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;
    } else if (strcmp(mode, "parallel") == 0) {
        clock_gettime(CLOCK_MONOTONIC, &start);
        #pragma omp parallel num_threads(num_threads)
        {
            #pragma omp single
            mergesort_parallel(arr, tmp, 0, n - 1);
        }
        clock_gettime(CLOCK_MONOTONIC, &end);
        time_elapsed = (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;
    } else {
        fprintf(stderr, "Error: mode must be 'serial' or 'parallel'.\n");
        free(arr);
        free(tmp);
        return 1;
    }

    int ok = is_sorted(arr, n);
    printf("N=%d | Mode=%s | Threads=%d | Time=%.6f s | Sorted=%s\n",
           n, mode, (strcmp(mode, "serial") == 0) ? 1 : num_threads, time_elapsed, ok ? "OK" : "FAIL");

    free(arr);
    free(tmp);
    return ok ? 0 : 1;
}