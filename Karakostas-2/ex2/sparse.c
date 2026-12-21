#include <omp.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>
//This program tests the efficiency of parallelism when creating indexes for sparse matrices
//The matrices this program uses contain only small integer values between 0-10
//For all parallel implementations we will use OpenMP 

int** create_sparse(int size, float sparsity);
void create_csc(int** matrix, int* values, int* rows, int* col_ptr, int size);
void parallel_csc(int** matrix, int* values, int* rows, int* col_ptr, int size, int threads);

int* create_vec(int size);
void csc_serial(int* values, int* rows, int* col_ptr, int* vec_init, int* vec_out, int size, int loops);
void csc_parallel(int* values, int* rows, int* col_ptr, int* vec_init, int* vec_out, int size, int loops, int threads);
void dense_serial(int** matrix, int* vec_init, int* vec_out, int size, int loops);
void dense_parallel(int** matrix, int* vec_init, int* vec_out, int size, int loops, int num_threads);

int main(int argc, char** argv){
    struct timespec start,end;
    double time_elapsed;
    srand(time(NULL));

    if (argc != 5){
        fprintf(stderr, "Usage: %s <matrix_size> <sparsity - (0-1)> <multiplication loops> <num_threads>\n", argv[0]);
        return 1;
    }

    int size = atoi(argv[1]);
    if (size <=0){
        fprintf(stderr, "Size must be greater that 0\n");
        return 1;
    }


    float sparsity = atof(argv[2]);
    if (sparsity < 0) sparsity = 0.9;

    int loops = atoi(argv[3]); 
    int num_threads = atoi(argv[4]);

    //ammount of nonzero elements
    int nnz = size*size - floor(size*size*sparsity);
    int** sparse_matrix = create_sparse(size, sparsity);

    int* values = malloc(nnz*sizeof(int));
    int* rows = malloc(nnz*sizeof(int));
    int* col_ptr = malloc((size+1)*sizeof(int));
    if(!values || !rows || !col_ptr){
        fprintf(stderr, "Memory allocation failed\n");
        exit(1);
    }

    //construct csc sequentially
    clock_gettime(CLOCK_MONOTONIC, &start);
    create_csc(sparse_matrix, values, rows, col_ptr, size);
    clock_gettime(CLOCK_MONOTONIC, &end);
    time_elapsed = (end.tv_sec - start.tv_sec)+(end.tv_nsec - start.tv_nsec) / 1e9;
    printf("Sequential CSC creation: %lf\n", time_elapsed);

    //do it parallel and compare results
    int* par_values = malloc(nnz * sizeof(int));
    int* par_rows = malloc(nnz * sizeof(int));
    int* par_col_ptr = malloc((size + 1) * sizeof(int));
    if (!par_values || !par_rows || !par_col_ptr) {
        fprintf(stderr, "Memory allocation failed\n");
        exit(1);
    }

    clock_gettime(CLOCK_MONOTONIC, &start);
    parallel_csc(sparse_matrix, par_values, par_rows, par_col_ptr, size, num_threads);
    clock_gettime(CLOCK_MONOTONIC, &end);
    time_elapsed = (end.tv_sec - start.tv_sec)+(end.tv_nsec - start.tv_nsec) / 1e9;
    printf("Parallel CSC creation: %lf seconds\n", time_elapsed);


    int correct = memcmp(col_ptr, par_col_ptr, (size + 1) * sizeof(int)) == 0 &&
        memcmp(values, par_values, nnz * sizeof(int)) == 0 && memcmp(rows, par_rows, nnz * sizeof(int)) == 0;

    if (correct)
        printf("CSC results match\n");
    else
        printf("ERROR: CSC results do not match\n");


    int* vector = create_vec(size);
    int* csc_ser_out = malloc(size*sizeof(int));
    int* csc_par_out = malloc(size*sizeof(int));
    int* dense_ser_out = malloc(size*sizeof(int));
    int* dense_par_out = malloc(size*sizeof(int));


    clock_gettime(CLOCK_MONOTONIC, &start);
    csc_serial(values, rows, col_ptr, vector, csc_ser_out, size, loops);
    clock_gettime(CLOCK_MONOTONIC, &end);
    time_elapsed = (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;
    printf("Sequential CSC multiplication: %lf seconds\n", time_elapsed);

    // Parallel CSC sparse matrix-vector multiplication 
    clock_gettime(CLOCK_MONOTONIC, &start);
    csc_parallel(par_values, par_rows, par_col_ptr, vector, csc_par_out, size, loops, num_threads);
    clock_gettime(CLOCK_MONOTONIC, &end);
    time_elapsed = (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;
    printf("Parallel CSC multiplication: %lf seconds\n", time_elapsed);

    // Serial dense matrix-vector multiplication
    clock_gettime(CLOCK_MONOTONIC, &start);
    dense_serial(sparse_matrix, vector, dense_ser_out, size, loops);
    clock_gettime(CLOCK_MONOTONIC, &end);
    time_elapsed = (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;
    printf("Sequential Dense multiplication: %lf seconds\n", time_elapsed);

    // Parallel dense matrix-vector multiplication 
    clock_gettime(CLOCK_MONOTONIC, &start);
    dense_parallel(sparse_matrix, vector, dense_par_out, size, loops, num_threads);
    clock_gettime(CLOCK_MONOTONIC, &end);
    time_elapsed = (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;
    printf("Parallel Dense multiplication: %lf seconds\n", time_elapsed);

    int mv_correct = (memcmp(csc_ser_out, csc_par_out, size * sizeof(int)) == 0) &&
                     (memcmp(dense_ser_out, dense_par_out, size * sizeof(int)) == 0) &&
                     (memcmp(csc_ser_out, dense_ser_out, size * sizeof(int)) == 0);
    if (mv_correct)
        printf("Multiplication results match\n");
    else
        printf("ERROR: Multiplication results do not match\n");



    for (int i = 0; i < size; i++){
        free(sparse_matrix[i]);
    }
    free(sparse_matrix);
    free(values);
    free(rows);
    free(col_ptr);
    free(par_values);
    free(par_rows);
    free(par_col_ptr);
    free(vector);
    free(csc_ser_out);
    free(csc_par_out);
    free(dense_ser_out);
    free(dense_par_out);
    return 0;
}

int** create_sparse(int size, float sparsity){
    int** matrix = malloc(size*sizeof(int*));
    if(!matrix){
        fprintf(stderr, "Memory allocation failed\n");
        exit(1);
    }
    for (int i = 0; i < size; i++){
        matrix[i] = malloc(size*sizeof(int));
        if(!matrix[i]){
            fprintf(stderr, "Memory allocation failed\n");
            free(matrix);
            exit(1);
        }
    }
    //now we populate the index
    //since sparsity is a percentage we do zeroes = floor(size^2*sparsity)
    int total = size * size;
    int zeroes = floor(total * sparsity);
    // Initially populate every element with a non-zero value
    for (int i = 0; i < size; i++) {
        for (int j = 0; j < size; j++) {
            matrix[i][j] = (rand() % 10) + 1;
        }
    }
    //Randomly select exactly zeroes positions to 
    //replace with 0
    int count = 0;
    while (count < zeroes) {
        int i = rand() % size;
        int j = rand() % size;
        if (matrix[i][j] != 0) {
            matrix[i][j] = 0;
            count++;
        }
    }
    return matrix;
}


void create_csc(int** matrix, int* values, int* rows, int* col_ptr, int size){
    //variables for indexing of the arrays to be filled
    //with the info of the non zero elements of the sparse array
    int value_count = 0;
    int row_count = 0;
    int count = 0;
    for (int j = 0; j < size; j++){
        col_ptr[j] = count;
        for (int i = 0; i < size; i++){
            if (matrix[i][j] != 0){
                values[value_count++] = matrix[i][j];
                rows[row_count++] = i;
                count++;
            }
        }
    }
    col_ptr[size] = count;
}

void parallel_csc(int** matrix, int* values, int* rows, int* col_ptr, int size, int threads){
    int* col_count = calloc(size, sizeof(int));
    #pragma omp parallel num_threads(threads)\
    shared(matrix, values, rows, col_ptr, size)
    {
        #pragma omp for
        for (int j = 0; j < size; j++) {
            for (int i = 0; i < size; i++) {
                if (matrix[i][j] != 0) {
                    col_count[j]++;
                }
            }
        }
        #pragma omp single
        {
            col_ptr[0] = 0;
            for (int j = 0; j < size; j++) {
                col_ptr[j + 1] = col_ptr[j] + col_count[j];
            }
        }
        #pragma omp for
        for (int j = 0; j < size; j++) {
            int pos = col_ptr[j];
            for (int i = 0; i < size; i++) {
                if (matrix[i][j] != 0) {
                    values[pos] = matrix[i][j];
                    rows[pos] = i;
                    pos++;
                }
            }
        }
    }
    free(col_count);
}

//Vector allocation and initialization 
int* create_vec(int size){
    int* vec = malloc(size*sizeof(int));
    if(!vec){
        fprintf(stderr,"Memory allocation failed");
        exit(1);
    }
    for(int i=0; i<size; i++){
        vec[i] = (rand() % 10) + 1;
    }
    return vec;
}


//Serial iterative sparse matrix-vector multiplication using CSC
void csc_serial(int* values, int* rows, int* col_ptr, int* vec_init, int* vec_out, int size, int loops){
    int* x = malloc(size*sizeof(int));
    int* y = malloc(size*sizeof(int));
    memcpy(x,vec_init,size*sizeof(int));

    for(int i=0; i<loops; i++){
        memset(y,0, size*sizeof(int));

        for(int j=0; j<size; j++){
            int xj = x[j];
            for(int k=col_ptr[j]; k<col_ptr[j+1]; k++){
                y[rows[k]] += values[k] * xj;
            }
        }
        // Swap pointers so the result of this iteration becomes the input of the next
        int* tmp = x;
        x = y;
        y = tmp;
    }
    //Copy final result
    memcpy(vec_out,x,size*sizeof(int));
    free (x);
    free(y);
}

// Parallel iterative sparse matrix-vector multiplication using CSC.
void csc_parallel(int* values, int* rows, int* col_ptr, int* vec_init, int* vec_out, int size, int loops, int threads) {
    int* x = malloc(size*sizeof(int));
    int* y = malloc(size*sizeof(int));
    memcpy(x, vec_init, size * sizeof(int));

    // Allocate one private output vector per thread
    int** local_y = malloc(threads*sizeof(int*));
    for(int t=0; t<threads; t++){
        local_y[t] = malloc(size*sizeof(int));
    }

    #pragma omp parallel num_threads(threads)
    {
        int thread_id = omp_get_thread_num();
        int* my_y = local_y[thread_id];

        for(int l=0; l<loops; l++){
            memset(my_y,0,size*sizeof(int));

            // Distribute columns statically across threads
            #pragma omp for schedule(static)
            for (int j = 0; j < size; j++) {
                int xj = x[j];
                for (int k = col_ptr[j]; k < col_ptr[j + 1]; k++) {
                    my_y[rows[k]] += (int)values[k] * xj;
                }
            }

            //Combine all threads local_y vectors into the global y vector
            #pragma omp for schedule(static)
            for (int i = 0; i < size; i++) {
                int sum = 0;
                for (int t = 0; t < threads; t++) {
                    sum += local_y[t][i];
                }
                y[i] = sum;
            }
            #pragma omp single
            {
                int* tmp = x;
                x = y;
                y = tmp;
            }
        }
        
    }
    memcpy(vec_out, x, size * sizeof(int));
    for (int t = 0; t < threads; t++) {
        free(local_y[t]);
    }
    free(local_y);
    free(x);
    free(y);
}


// Serial iterative dense matrix-vector multiplication 
void dense_serial(int** matrix, int* vec_init, int* vec_out, int size, int loops){
    int* x = malloc(size*sizeof(int));
    int* y = malloc(size*sizeof(int));
    memcpy(x,vec_init,size*sizeof(int));

    for(int l=0; l<loops; l++){
        for (int i = 0; i < size; i++) {
            int sum = 0;
            for (int j = 0; j < size; j++) {
                sum += matrix[i][j] * x[j];
            }
            y[i] = sum;
        }
        // Swap pointers for the next iteration
        int* tmp = x;
        x = y;
        y = tmp;
    }
    memcpy(vec_out, x, size * sizeof(int));
    free(x);
    free(y);
}

// Parallel iterative dense matrix-vector multiplication.
void dense_parallel(int** matrix, int* vec_init, int* vec_out, int size, int loops, int num_threads){
    int* x = malloc(size*sizeof(int));
    int* y = malloc(size*sizeof(int));
    memcpy(x, vec_init, size * sizeof(int));

    #pragma omp parallel num_threads(num_threads)
    {
        for(int l=0; l<loops; l++){
            #pragma omp for schedule(static)
            for (int i = 0; i < size; i++) {
                int sum = 0;
                for (int j = 0; j < size; j++) {
                    sum += (int)matrix[i][j] * x[j];
                }
            y[i] = sum;
            }

            #pragma omp single
            {
                int* tmp = x;
                x = y;
                y = tmp;
            }

        }
    }

    memcpy(vec_out,x,size*sizeof(int));
    free(x);
    free(y);
}