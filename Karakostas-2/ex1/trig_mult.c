#include <omp.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

void trig_mult(int N, double** first, double** second, double** result); 
void trig_pow(double** A, double** out, int pow, int N);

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
    double** A = malloc(N*sizeof(double*));
    double** out = malloc(N*sizeof(double*));
    double** outp = malloc(N*sizeof(double*));
    if (!A || !out){
        fprintf(stderr, "Error during matrix allocation\n");
        return 1;
    }
    //Complete allocation and initialize the matrix to store normalized 
    //values in range [0,1]
    for (int i = 0; i < N; i++){
        A[i] = malloc(N*sizeof(double));
        out[i] = malloc(N*sizeof(double));
        outp[i] = malloc(N*sizeof(double));
        if (!A[i] || !out[i]){
            fprintf(stderr, "Error during matrix allocation\n");
            if (A[i]) free(A);
            if (out[i]) free(out);
            if (outp[i]) free(outp);
            free(A);
            free(out);
            free(outp);
            return 1;    
        }
        for (int j = 0; j < N; j++){
            A[i][j] = (double)rand() / RAND_MAX;
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    time_elapsed = (end.tv_sec - start.tv_sec)+(end.tv_nsec - start.tv_nsec) / 1e9;
    printf("Time elapsed during matrix allocation and initialization: %lf\n", time_elapsed);
}

void trig_mult(int N, double** first, double** second, double** result){
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++)
            result[i][j] = 0.0;
    //Optimized loop to skip 0 elements
    for (int i = 0; i < N; i++) {
        for (int k = 0; k < N; k++) {
            if (first[i][k] == 0.0)
                continue;
            for (int j = 0; j < N; j++) {
                if (second[k][j] != 0.0)
                    result[i][j] += first[i][k] * second[k][j];
            }
        }
    }
}

void trig_pow(double** A, double** out, int pow, int N){
    //Allocation and sanity checks
    double** res = malloc(N*sizeof(double*));
    double** tmp = malloc(N*sizeof(double*));
    double** base = malloc(N*sizeof(double*));
    if (!res || !tmp || !base){
        if(res) free(res);
        if(base) free(base);
        if(tmp) free(tmp);
    }
    for (int i = 0; i < N; i++){
        res[i] = malloc(N * sizeof(double));
        tmp[i] = malloc(N * sizeof(double));
        base[i] = malloc(N * sizeof(double));
        if (!res[i] || !tmp[i] || !base[i]){
            if (base) {
            for (int i = 0; i < N; i++) {
                free(base[i]); // free(NULL) is safely ignored in C
            }
            free(base);
            }
            if (tmp) {
                for (int i = 0; i < N; i++) {
                free(tmp[i]);
                }
                free(tmp);
            }
            if (res) {
            for (int i = 0; i < N; i++) {
                free(res[i]);
            }
            free(res);
            }
        }
    }
    //Initialization of res and base
    for (int i=0; i<N; i++){
        for (int j=0; j<N; j++){
            res[i][j] = (i==j) ? 1 : 0;
            base[i][j] = A[i][j];
        }
    }
    int has_res = 0; //logical variable to skip first loop mult since it is IA=A
    while(pow > 0){
        if (p % 2 == 1) {
            if (!has_result) {
                for (int i = 0; i < N; i++)
                    for (int j = 0; j < N; j++)
                        temp[i][j] = base[i][j];
                has_result = 1;
            }
            else{
                trig_mult(N, res, base, temp);
            }
            double** tmp = res;
            res = temp;
            temp = tmp;
        }
        if (p > 1){
            trig_mult(N, base, base, temp);
            double** tmp = base;
            base = temp;
            temp = tmp;
        }
        p /= 2;
    }
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++)
            Out[i][j] = res[i][j];
}