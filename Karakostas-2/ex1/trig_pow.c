#include <omp.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include <time.h>
//Program that compares the parallel (with OpenMP) implementation of 
//Binary exponentiation with the sequential implementation of said algorithm.
//This time however it is slightly optimized to avoid redundant calculations
//for triangluar matrices.

double** trig_create(int size);
void trig_mult(int N, double** first, double** second, double** result); 
void trig_pow(double** A, double** out, int pow, int N);
void trig_parallel(double** A, double** out, int N, int pow, int thread_count);

int main(int argc, char** argv){
    struct timespec start,end;
    double time_elapsed;
    srand(time(NULL));
    if (argc != 4){
        fprintf(stderr, "Call this program as: %s <size of matrix> <power> <num of threads>\n", argv[0]);
        return 1;
    }
    int N = atoi(argv[1]);
    int p = atoi(argv[2]);
    int thread_count = atoi(argv[3]);
    clock_gettime(CLOCK_MONOTONIC, &start);
    double** out = malloc(N*sizeof(double*));
    double** outp = malloc(N*sizeof(double*));
    if (!out){
        fprintf(stderr, "Error during matrix allocation\n");
        return 1;
    }

    //Complete allocation and initialize the matrix to store normalized 
    //values in range [0,1]
    double** A = trig_create(N);

    for (int i = 0; i < N; i++){
        out[i] = malloc(N*sizeof(double));
        outp[i] = malloc(N*sizeof(double));
        if (!out[i]){
            fprintf(stderr, "Error during matrix allocation\n");
            if (A[i]) free(A);
            if (out[i]) free(out);
            if (outp[i]) free(outp);
            free(A);
            free(out);
            free(outp);
            return 1;    
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    time_elapsed = (end.tv_sec - start.tv_sec)+(end.tv_nsec - start.tv_nsec) / 1e9;
    printf("Time elapsed during matrix allocation and initialization: %lf\n", time_elapsed);
    //Run non parallel algorithm 
    clock_gettime(CLOCK_MONOTONIC, &start);
    trig_pow(A,out,p,N);
    clock_gettime(CLOCK_MONOTONIC, &end);
    printf("\n");
    time_elapsed = (end.tv_sec - start.tv_sec)+(end.tv_nsec - start.tv_nsec) / 1e9;
    printf("Time elapsed for the non parallel implementation: %lf seconds\n", time_elapsed);

    //Parallel implementation using OpenMP
    clock_gettime(CLOCK_MONOTONIC, &start);
    trig_parallel(A, outp, N, p, thread_count);
    clock_gettime(CLOCK_MONOTONIC, &end);
    printf("\n");
    time_elapsed = (end.tv_sec - start.tv_sec)+(end.tv_nsec - start.tv_nsec) / 1e9;
    printf("Time elapsed for the prallel implementation: %lf seconds\n", time_elapsed);
    //Compare results
    for (int i = 0; i < N; i++){
        for (int j = 0; j < N; j++){
            if (out[i][j] != outp[i][j]){
                printf("Results do not match\n");
                return 1;
            }
        }
    }
    printf("Both implementations yielded the same results\n");
    //Mem cleanup
    for (int i = 0; i < N; i++){
        if (A[i]) free(A[i]);
        if (out[i]) free(out[i]);
        if (outp[i]) free(outp[i]);
    }
    free(A);
    free(outp);
    free(out);
    return 0;
}

double** trig_create(int size){
    double** A = calloc(size, sizeof(double*));
    if(!A){
        fprintf(stderr, "Memory allocation failed\n");
        exit(1);
    }
    for (int i = 0; i < size; i++) {
        A[i] = malloc((size - i) * sizeof(double));
        if (!A[i]) {
            for (int j = 0; j < size; j++)
                free(A[j]);
            free(A);
            exit(1);
        }
        for (int j = 0; j < size - i; j++)
            A[i][j] = ((double)rand() / RAND_MAX) / size;
    }
    return A;
}

void trig_mult(int N, double** first, double** second, double** result) {
    for (int i = 0; i < N; i++) {
        for (int j = i; j < N; j++) {
            double sum = 0.0;
            for (int k = i; k <= j; k++) {
                sum += first[i][k-i] * second[k][j-k];
            }
            result[i][j-i] = sum;
        }
    }
}

void trig_pow(double** A, double** out, int pow, int N){
    //Allocation and sanity checks
    //We will ignore the values initially allocated through the trig_create function
    double** res = trig_create(N);
    double** tmp = trig_create(N);
    double** base = trig_create(N);
    if (!res || !tmp || !base) {
        fprintf(stderr, "Error during matrix allocation\n");
        for (int i = 0; i < N; i++){
            free(res[i]);
            free(base[i]);
            free(tmp[i]);
        }
        free(tmp);
        free(base);
        free(res);
        exit(1);
    }
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N-i; j++) {
            res[i][j] = (j == 0) ? 1.0 : 0.0;
            base[i][j] = A[i][j];
        }
    }
    
    bool has_res = false; //logical variable to skip first loop mult since it is IA=A
    while(pow > 0){
        if (pow % 2 == 1) {
            if (!has_res) {
                for (int i = 0; i < N; i++)
                    memcpy(tmp[i], base[i], (N-i) * sizeof(double));
                has_res = true;
            }
            else{
                trig_mult(N, res, base, tmp);
            }
            double** temp = res;
            res = tmp;
            tmp = temp;
        }
        if (pow > 1){
            trig_mult(N, base, base, tmp);
            double** temp = base;
            base = tmp;
            tmp = temp;
        }
        pow /= 2;
    }
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < i; j++)
            out[i][j] = 0.0;
        memcpy(&out[i][i], res[i], (N-i) * sizeof(double));
    }
    for (int i = 0; i < N; i++){
            free(res[i]);
            free(base[i]);
            free(tmp[i]);
        }
    free(tmp);
    free(base);
    free(res);
}

void trig_parallel(double** A, double** out, int N, int pow, int thread_count){
    if (pow <= 0){
        fprintf(stderr, "Power has to be a positive integer\n");
        exit(1);
    }
    if (N <= 1){
        fprintf(stderr, "Matrix has to have size > 1\n");
        exit(1);
    }
    double** res = trig_create(N);
    double** tmp = trig_create(N);
    double** base = trig_create(N);
    if (!res || !tmp || !base) {
        fprintf(stderr, "Error during matrix allocation\n");
        for (int i = 0; i < N; i++){
            free(res[i]);
            free(base[i]);
            free(tmp[i]);
        }
        free(tmp);
        free(base);
        free(res);
        exit(1);
    }
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N-i; j++) {
            res[i][j] = (j == 0) ? 1.0 : 0.0;
            base[i][j] = A[i][j];
        }
    }
    //Boolean flag for optimization of the first loop
    bool has_res = false;
    //Boolean flags for the loop
    bool odd = false;
    bool square = false;
    //Put the whole while loop under pragma omp so that the same 
    //threads execute the whole procedure. That way we avoid the 
    //extra overhead for creating threads at each loop iteration.
    #pragma omp parallel num_threads(thread_count)\
    shared(res, base, tmp, pow, odd, square, N)
    {
        while (pow > 0){
            #pragma omp single
            {
                odd = (pow % 2 == 1);
                square = (pow > 1);
            }
            if (odd){
                if (!has_res){
                    #pragma omp for 
                    for (int i = 0; i < N; i++)
                        memcpy(tmp[i], base[i], (N-i) * sizeof(double));
                    #pragma omp single
                    {
                        has_res = true;
                        double** temp = res;
                        res = tmp;
                        tmp = temp;
                    } 
                }
                else{
                    #pragma omp for schedule(static)
                    for (int i = 0; i < N; i++) {
                        for (int j = i; j < N; j++) {
                            double sum = 0.0;
                            for (int k = i; k <= j; k++) {
                                sum += res[i][k-i] * base[k][j-k];
                            }
                            tmp[i][j-i] = sum;
                        }
                    }
                    #pragma omp single
                    {
                        double** temp = res;
                        res = tmp;
                        tmp = temp;
                    }
                }
            }
            if (square){
                #pragma omp for schedule(static)
                for (int i = 0; i < N; i++) {
                    for (int j = i; j < N; j++) {
                            double sum = 0.0;
                            for (int k = i; k <= j; k++) {
                                sum += base[i][k-i] * base[k][j-k];
                            }
                            tmp[i][j-i] = sum;
                        }
                }
                #pragma omp single
                {
                    double** temp = base;
                    base = tmp;
                    tmp = temp;
                }
            }
            #pragma omp single
            {
                pow /= 2;
            }
        }
    }
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < i; j++)
            out[i][j] = 0.0;
        memcpy(&out[i][i], res[i], (N-i) * sizeof(double));
    }
    for (int i = 0; i < N; i++){
        free(tmp[i]);
        free(res[i]);
        free(base[i]);
    }
    free(tmp);
    free(res);
    free(base);
}