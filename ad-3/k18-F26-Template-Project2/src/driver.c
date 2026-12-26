
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "bf.h"
#include "block_records.h"
#include "hp_file.h"
#include "record.h"
#include "ISAM.h"

#define MAX_FILENAME 256
#define MAX_VALUE 64

static int io_count = 0;

static const char *domains[] = {
    "id", "firstname", "lastname", "postcode", "city"
};

/*
Helpers to determinate domain legths, key sizes and types and
methods for key comparison
*/
static int domain_length(int domain) {
    switch (domain) {
        case 0: return sizeof(int);
        case 1: return 25;
        case 2: return 20;
        case 3: return sizeof(int);
        case 4: return 20;
        default: return -1;
    }
}

static void *record_key(Record *record, int domain) {
    switch (domain) {
        case 0: return &record->id;
        case 1: return record->firstname;
        case 2: return record->lastname;
        case 3: return &record->postcode;
        case 4: return record->city;
        default: return NULL;
    }
}

static int parse_key(char *value, int domain, int *int_value, char *string_value) {
    if (domain == 0 || domain == 3) {
        char extra;
        if (sscanf(value, "%d%c", int_value, &extra) != 1)
            return -1;
    } else {
        strcpy(string_value, value);
    }

    return 0;
}

static int compare_record(Record *record, int domain, int int_value, char *string_value) {
    if (domain == 0) {
        return (record->id > int_value) - (record->id < int_value);
    }
    if (domain == 1)
        return strcmp(record->firstname, string_value);
    if (domain == 2)
        return strcmp(record->lastname, string_value);
    if (domain == 3) {
        return (record->postcode > int_value) - (record->postcode < int_value);
    }
    return strcmp(record->city, string_value);
}

static int matches_operation(int cmp, int operation) {
    if (operation == 1) return cmp == 0;
    if (operation == 2) return cmp < 0;
    if (operation == 3) return cmp > 0;
    return 0;
}


// Determine the indexed attribute from the index filename.
static int domain_from_index(char *filename) {
    for (int i = 0; i < 5; i++) {
        char suffix[40];
        snprintf(suffix, sizeof(suffix), "-%s.isam", domains[i]);
        if (strstr(filename, suffix) != NULL) return i;
    }

    return -1;
}

// Insert all records from the input text file into the heap file. 
static int create_heap_file(char *input, char *relation) {
    FILE *fp = fopen(input, "r");
    if (fp == NULL) {
        perror("Could not open input file");
        return -1;
    }
    if (HP_CreateFile(relation) != HP_OK) {
        fprintf(stderr, "Could not create heap file.\n");
        fclose(fp);
        return -1;
    }
    int fd;
    if (HP_OpenFile(relation, &fd) != HP_OK) {
        fprintf(stderr, "Could not open heap file.\n");
        fclose(fp);
        return -1;
    }
    Record record;
    while (fscanf(fp, "%d,%24[^,],%19[^,],%d,%19s",&record.id, record.firstname, record.lastname,&record.postcode, record.city) == 5) {
        if (HP_InsertEntry(fd, record) != HP_OK) {
            fprintf(stderr, "Could not insert record.\n");
            HP_CloseFile(fd);
            fclose(fp);
            return -1;
        }
    }
    if (ferror(fp)) {
        fprintf(stderr, "Error while reading input file.\n");
        HP_CloseFile(fd);
        fclose(fp);
        return -1;
    }
    fclose(fp);
    HP_CloseFile(fd);
    return 0;
}

/*
Build an ISAM index by reading every record from the heap file.
The index stores the key and the heap data-block ID.
*/
static int build_index(char *relation, int domain) {
    char index_name[MAX_FILENAME];
    snprintf(index_name, sizeof(index_name), "%s-%s.isam", relation, domains[domain]);
    if (ISAM_CreateIndex(relation, domains[domain], domain_length(domain)) != ISAM_OK) {
        ISAM_PrintError("ISAM_CreateIndex");
        return -1;
    }
    int heap_fd;
    if (HP_OpenFile(relation, &heap_fd) != HP_OK) {
        fprintf(stderr, "Could not open heap file.\n");
        return -1;
    }
    int index_fd;
    if (ISAM_OpenIndexFile(index_name, &index_fd) != ISAM_OK) {
        ISAM_PrintError("ISAM_OpenIndexFile");
        HP_CloseFile(heap_fd);
        return -1;
    }
    int block_count;
    if (BF_GetBlockCounter(heap_fd, &block_count) != BF_OK) {
        BF_PrintError(BF_ERROR);
        HP_CloseFile(heap_fd);
        ISAM_Close();
        return -1;
    }
    //Ignore block #0 
    for (int block_id = 1; block_id < block_count; block_id++) {
        BF_Block *block = NULL;
        BF_Block_Init(&block);
        if (BF_GetBlock(heap_fd, block_id, block) != BF_OK) {
            BF_Block_Destroy(&block);
            HP_CloseFile(heap_fd);
            ISAM_Close();
            return -1;
        }
        io_count++;
        char *data = BF_Block_GetData(block);
        int records_in_block;
        memcpy(&records_in_block, data + sizeof(Record) * RECORDS_PER_BLOCK, sizeof(int));
        for (int slot = 0; slot < records_in_block; slot++) {
            Record record;
            if (blockGetRecord(block, slot, &record) != 0) {
                BF_UnpinBlock(block);
                BF_Block_Destroy(&block);
                HP_CloseFile(heap_fd);
                ISAM_Close();
                return -1;
            }
            void *key = record_key(&record, domain);
            if (ISAM_InsertEntry(index_fd, key, &block_id) != ISAM_OK) {
                ISAM_PrintError("ISAM_InsertEntry");
                BF_UnpinBlock(block);
                BF_Block_Destroy(&block);
                HP_CloseFile(heap_fd);
                ISAM_Close();
                return -1;
            }
        }
        BF_UnpinBlock(block);
        BF_Block_Destroy(&block);
    }
    //Comment this out if you want to demonstrate functionality of
    //ISAM_GetNextEntry in an unsorted file
    if (ISAM_SortAscending(index_fd) != ISAM_OK) {
        ISAM_PrintError("ISAM_SortAscending");
        HP_CloseFile(heap_fd);
        ISAM_Close();
        return -1;
    }
    HP_CloseFile(heap_fd);
    ISAM_Close();
    printf("Created index: %s\n", index_name);
    return 0;
}

/*
Search either through the ISAM index or through all heap data blocks.
ISAM_GetNextEntry returns heap block IDs, so each matching block is
read only once and its records are checked again.
*/
static int search_records(char *relation, char *index_name, int domain, int operation, char *value, int count_only) {
    int int_value = 0;
    char string_value[MAX_VALUE] = {0};
    if (parse_key(value, domain, &int_value, string_value) != 0) {
        fprintf(stderr, "Invalid search value.\n");
        return -1;
    }
    int heap_fd;
    if (HP_OpenFile(relation, &heap_fd) != HP_OK) {
        fprintf(stderr, "Could not open heap file.\n");
        return -1;
    }
    int block_count;
    if (BF_GetBlockCounter(heap_fd, &block_count) != BF_OK) {
        HP_CloseFile(heap_fd);
        return -1;
    }
    int index_fd = -1;
    int *selected_blocks = NULL;
    if (index_name != NULL) {
        if (ISAM_OpenIndexFile(index_name, &index_fd) != ISAM_OK) {
            ISAM_PrintError("ISAM_OpenIndexFile");
            HP_CloseFile(heap_fd);
            return -1;
        }
        selected_blocks = calloc(block_count, sizeof(int));
        if (selected_blocks == NULL) {
            ISAM_Close();
            HP_CloseFile(heap_fd);
            return -1;
        }
        void *key = (domain == 0 || domain == 3) ? (void *)&int_value : (void *)string_value;
        int data_block_id;
        ISAM_ErrorCode result;
        while ((result = ISAM_GetNextEntry(index_fd, key, operation, &data_block_id)) == ISAM_OK) {
            if (data_block_id >= 1 && data_block_id < block_count) selected_blocks[data_block_id] = 1;
        }
        if (result != ISAM_EOVAL) {
            ISAM_PrintError("ISAM_GetNextEntry");
            free(selected_blocks);
            ISAM_Close();
            HP_CloseFile(heap_fd);
            return -1;
        }
    }
    int total = 0;
    for (int block_id = 1; block_id < block_count; block_id++) {
        if (selected_blocks != NULL && !selected_blocks[block_id])
            continue;
        BF_Block *block = NULL;
        BF_Block_Init(&block);
        if (BF_GetBlock(heap_fd, block_id, block) != BF_OK) {
            BF_Block_Destroy(&block);
            free(selected_blocks);
            if (index_fd >= 0) ISAM_Close();
            HP_CloseFile(heap_fd);
            return -1;
        }
        io_count++;
        char *data = BF_Block_GetData(block);
        int records_in_block;
        memcpy(&records_in_block,data + sizeof(Record) * RECORDS_PER_BLOCK, sizeof(int));
        for (int slot = 0; slot < records_in_block; slot++) {
            Record record;
            if (blockGetRecord(block, slot, &record) != 0) {
                BF_UnpinBlock(block);
                BF_Block_Destroy(&block);
                free(selected_blocks);
                if (index_fd >= 0) ISAM_Close();
                HP_CloseFile(heap_fd);
                return -1;
            }
            int cmp = compare_record(&record, domain, int_value, string_value);
            if (matches_operation(cmp, operation)) {
                total++;
                if (!count_only) printRecord(record);
            }
        }

        BF_UnpinBlock(block);
        BF_Block_Destroy(&block);
    }

    printf(">> Total records: %d\n", total);
    printf(">> Total I/Os: %d\n", io_count);

    free(selected_blocks);

    if (index_fd >= 0)
        ISAM_Close();

    HP_CloseFile(heap_fd);
    return 0;
}

static void print_usage(char *program) {
    printf("Usage:\n");
    printf("  %s -i inputfile -r relation [-d domain]\n", program);
    printf("  %s -r relation [-d domain]\n", program);
    printf("  %s -r relation [-x index] [-o operation] -v value [-y]\n", program);
    printf("\n");
    printf("Domains: 0=id, 1=firstname, 2=lastname, 3=postcode, 4=city\n");
    printf("Operations: 1=EQUAL, 2=LESS THAN, 3=GREATER THAN\n");
}

int main(int argc, char **argv) {
    char *input = NULL;
    char *relation = NULL;
    char *index_name = NULL;
    char *value = NULL;

    int domain = 0;
    int operation = 1;
    int count_only = 0;
    int value_given = 0;
    int option;
    while ((option = getopt(argc, argv, "i:r:d:x:o:v:y")) != -1) {
        switch (option) {
            case 'i':
                input = optarg;
                break;
            case 'r':
                relation = optarg;
                break;
            case 'd':
                domain = atoi(optarg);
                break;
            case 'x':
                index_name = optarg;
                break;
            case 'o':
                operation = atoi(optarg);
                break;
            case 'v':
                value = optarg;
                value_given = 1;
                break;
            case 'y':
                count_only = 1;
                break;
            default:
                print_usage(argv[0]);
                return EXIT_FAILURE;
        }
    }
    if (relation == NULL || domain < 0 || domain > 4) {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }
    if (operation < 1 || operation > 3) {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }
    BF_Init(LRU);
    int result = 0;
    if (input != NULL) {
        if (create_heap_file(input, relation) != 0) result = -1;
        else result = build_index(relation, domain);
    }
    else if (value_given) {
        if (index_name != NULL) {
            int index_domain = domain_from_index(index_name);
            if (index_domain == -1) {
                fprintf(stderr, "Could not determine index domain from filename.\n");
                result = -1;
            } else {
                domain = index_domain;
            }
        }
        if (result == 0) result = search_records(relation, index_name, domain, operation, value, count_only);
    }
    else {
        result = build_index(relation, domain);
    }
    BF_Close();
    return (result == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}