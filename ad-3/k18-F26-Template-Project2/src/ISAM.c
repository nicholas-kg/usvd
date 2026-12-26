#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "bf.h"
#include "block_records.h"
#include "hp_file.h"
#include "record.h"
#include "ISAM.h"
/* Βοηθητικό macro: καλεί μια συνάρτηση του επιπέδου BF και, σε περίπτωση
   σφάλματος, εκτυπώνει την περιγραφή του και επιστρέφει HP_ERROR */
#define CALL_BF(call)         \
  do{                           \
    BF_ErrorCode code = call; \
    if (code != BF_OK) {      \
      BF_PrintError(code);    \
      return ISAM_ERROR;        \
    }                         \
  }while(0)

/*Remember to put function prototypes in ISAM.h and in makefile*/

//MAKE SURE TO ALWAYS CHECK WHETHER THIS IS < MAX_OPEN_FILES
static int openCount = 0;
//array that stores block 0 of every open file
static BF_Block *openIsamFiles[BF_MAX_OPEN_FILES] = {NULL};

static char isamLastError[256] = "No error";
/*
Creates an index file based on the data file (heap file)
with name filename based on the given attribute 
*/
ISAM_ErrorCode ISAM_CreateIndex(const char *fileName, const char *attrName,const int attrLen){
    //Sanity Checks for argument values
    if ((strcmp(attrName, "id") != 0) && 
        (strcmp(attrName, "firstname") != 0) &&
        (strcmp(attrName, "lastname") != 0) &&
        (strcmp(attrName, "postcode") != 0) &&
        (strcmp(attrName, "city") != 0)){
            snprintf(isamLastError,sizeof(isamLastError),"Invalid arguments");
            return ISAM_ERROR;
    }
    if ((strcmp(attrName, "id") == 0 && attrLen != sizeof(int)) ||
        (strcmp(attrName, "firstname") == 0 && attrLen != 25) ||
        (strcmp(attrName, "lastname") == 0 && attrLen != 20) ||
        (strcmp(attrName, "postcode") == 0 && attrLen != sizeof(int)) ||
        (strcmp(attrName, "city") == 0 && attrLen != 20)) {
            snprintf(isamLastError,sizeof(isamLastError),"Invalid arguments");
            return ISAM_ERROR;
    }

    int fileDesc;
    BF_Block*  block;
    ISAM_info* info= malloc(sizeof(ISAM_info));
    memset(info, 0, sizeof(ISAM_info));
    if (!info) return ISAM_ERROR;
    //Check if the file we want to base the index on exists
    if(BF_CreateFile(fileName) == BF_OK){//This should return an error since file must exist
        remove(fileName);
        snprintf(isamLastError,sizeof(isamLastError),"File does not exist");
        return ISAM_ENOFILE;
    }
    char newname[256];
    strcpy(newname, fileName);
    strcat(newname, "-");
    strcat(newname, attrName);
    strcat(newname, ".isam");
	/*We don't add this to the openIsamFiles array since
	it will be closed in the end of this function*/
    CALL_BF(BF_CreateFile(newname));
    CALL_BF(BF_OpenFile(newname, &fileDesc));
    BF_Block_Init(&block);
    CALL_BF(BF_AllocateBlock(fileDesc, block));

    char* data = BF_Block_GetData(block);
    //Metadata initialization (Read more in ISAM.h)
    strncpy(info->fileName, newname, sizeof(info->fileName) - 1);
    info->fileName[sizeof(info->fileName) - 1] = '\0';
    strncpy(info->filetype, "ISAM_file", sizeof(info->filetype) - 1);
    info->filetype[sizeof(info->filetype) - 1] = '\0';
    strncpy(info->attr, attrName, sizeof(info->attr) - 1);
    info->attrlen = attrLen;
    //Calculate max possible entries in an isam block 
    info->entries_per_block = (BF_BLOCK_SIZE - sizeof(int)) / (attrLen + sizeof(int)); 
    info->entries = 0;
    info->Sorted = 0;
    info->datablocks = 0;
    info->indexblocks = 0;
    info->firstindexblock = 0;
    memcpy(data, info, sizeof(ISAM_info));
    BF_Block_SetDirty(block);
    CALL_BF(BF_UnpinBlock(block));
    BF_Block_Destroy(&block);
    CALL_BF(BF_CloseFile(fileDesc));
    free(info);
    return ISAM_OK;
}

//Destroy an ISAM index file. This can't be done if the file is still open 
ISAM_ErrorCode ISAM_DestroyIndex(const char *IndexFileName){
    ISAM_info* metadata = malloc(sizeof(ISAM_info));
    //Check if the file is open. If yes->ISAM_Error
    for (int i = 0; i < BF_MAX_OPEN_FILES; i++){
        if (!metadata) return ISAM_ERROR;
        if (!openIsamFiles[i]) continue;
        char* mdata = BF_Block_GetData(openIsamFiles[i]);
        memcpy(metadata, mdata, sizeof(ISAM_info));
        if (strcmp(metadata->fileName, IndexFileName) == 0){
            snprintf(isamLastError,sizeof(isamLastError),"File is already open");
            return ISAM_EOPEN;
        }   
    }
    free(metadata);
    return ISAM_OK; 
}

/*
Οpen requested file and check if it really is an ISAM 
indexing file. If file is already open return ISAM_EOPEN
else add it to the open index array and pin it till file closes
*/
ISAM_ErrorCode ISAM_OpenIndexFile(const char *IndexFileName, int *IndexFileDesc){
	if(openCount >= BF_MAX_OPEN_FILES) return ISAM_ERROR;
    HP_info* metadata = malloc(sizeof(ISAM_info));
	BF_Block* first = NULL;
  	BF_Block_Init(&first);
    //Check if file is already open
    for (int i = 0; i < BF_MAX_OPEN_FILES; i++){
        if (openIsamFiles[i]==NULL) continue;
        char* data = BF_Block_GetData(openIsamFiles[i]);
        memcpy(metadata, data, sizeof(ISAM_info));
        if (strcmp(metadata->fileName, IndexFileName) == 0){
            free(metadata);
            snprintf(isamLastError,sizeof(isamLastError),"File is already open");
            return ISAM_EOPEN;//file is open
        } 
    }
	CALL_BF(BF_OpenFile(IndexFileName, IndexFileDesc));
	if(BF_GetBlock(*IndexFileDesc, 0,first)!=BF_OK){
        BF_Block_Destroy(&first);
        BF_CloseFile(*IndexFileDesc);
        free(metadata);
        return ISAM_ERROR;
    }
    //Read and check metadata 
  	char* mdata = BF_Block_GetData(first);
	memcpy(metadata, mdata, sizeof(ISAM_info));
  	if (strcmp(metadata->filetype, "ISAM_file") != 0){
        BF_Block_Destroy(&first);
		BF_CloseFile(*IndexFileDesc);
        free(metadata);
        snprintf(isamLastError,sizeof(isamLastError),"Wrong file type");
		return ISAM_ERROR;
	}
    //Add file to the open index array
    openIsamFiles[*IndexFileDesc] = first;
	openCount++;
    free(metadata);
    return ISAM_OK;
}

ISAM_ErrorCode ISAM_CloseIndexFile(int IndexFileDesc) {
    if (IndexFileDesc < 0 || IndexFileDesc >= BF_MAX_OPEN_FILES || openIsamFiles[IndexFileDesc] == NULL) {
        snprintf(isamLastError, sizeof(isamLastError), "Invalid or already closed index file descriptor");
        return ISAM_ERROR;
    }

    CALL_BF(BF_UnpinBlock(openIsamFiles[IndexFileDesc]));
    BF_Block_Destroy(&openIsamFiles[IndexFileDesc]);

    openIsamFiles[IndexFileDesc] = NULL;
    openCount--;

    CALL_BF(BF_CloseFile(IndexFileDesc));

    return ISAM_OK;
}

ISAM_ErrorCode  ISAM_InsertEntry(int IndexFileDesc, void *entryValue, void *entryBlockID){
    if(openCount>BF_MAX_OPEN_FILES || openIsamFiles[IndexFileDesc]==NULL) return ISAM_ERROR;
    if(entryValue == NULL || entryBlockID == NULL) return ISAM_ERROR;

    BF_Block *mdata = openIsamFiles[IndexFileDesc];
    ISAM_info *info = (ISAM_info *)BF_Block_GetData(mdata);
    
    if(info->Sorted){
        snprintf(isamLastError,sizeof(isamLastError),"Cannot insert into an already sorted index");
        return ISAM_ERROR;
    }

    BF_Block *target_block =NULL;
    BF_Block_Init(&target_block);

    int blocks_num = 0;
    if (BF_GetBlockCounter(IndexFileDesc, &blocks_num) != BF_OK) {
        BF_Block_Destroy(&target_block);
        snprintf(isamLastError,sizeof(isamLastError),"Block counter could not be retrieved");
        return ISAM_ERROR;
    }

    int records_in_block = 0;
    int is_new_block = 0;
    int entry_size = info->attrlen + sizeof(int);

    if(blocks_num == 1){
        CALL_BF(BF_AllocateBlock(IndexFileDesc, target_block));
        records_in_block = 0;
        is_new_block = 1;
    }else{
        CALL_BF(BF_GetBlock(IndexFileDesc, blocks_num - 1, target_block));
        char *data = BF_Block_GetData(target_block);
        int *counter = (int *)(data + entry_size * info->entries_per_block);
        records_in_block = *counter;
        if (records_in_block >= info->entries_per_block) {
        CALL_BF(BF_UnpinBlock(target_block));
        CALL_BF(BF_AllocateBlock(IndexFileDesc, target_block));
        records_in_block = 0;
        is_new_block = 1;
        }

    }
    char *data = BF_Block_GetData(target_block);
    int offset = entry_size * records_in_block ;
    memcpy(data+offset,entryValue,info->attrlen);
    memcpy(data+offset+info->attrlen,entryBlockID,sizeof(int));

    records_in_block++;
    int *counter = (int *)(data + entry_size * info->entries_per_block);
    *counter = records_in_block;

    BF_Block_SetDirty(target_block);
    BF_UnpinBlock(target_block);
    BF_Block_Destroy(&target_block);

    info->entries++;
    if (is_new_block) {
        info->datablocks++;
        info->lastBlockID++;
    }

    BF_Block_SetDirty(openIsamFiles[IndexFileDesc]);
    return ISAM_OK;
}
  
/*
Helpers to use in SortAscending (and wherever needed)
*/

/*
Differentiate between int and character attributes. Then sort
*/
int keycmp(void *key1, void *key2, ISAM_info *metadata) {

    if (strcmp(metadata->attr, "id") == 0 ||
        strcmp(metadata->attr, "postcode") == 0) {

        int k1 = *(int *)key1;
        int k2 = *(int *)key2;

        return (k1 > k2) - (k1 < k2);
    }

    return memcmp(key1, key2, metadata->attrlen);
}

/*
Since we treat the entries as one entity and we access them in SortAscending
using the block data pointer this helps fetch the whole entity in one go.
Note that this works and doesn't oveflow into the adjacent entries or outside of the block
by using the attrlen field defined in ISAM_info.
*/
char* get_entry(char** data, int pos, int entries_per_block,int size){
    int blockIndex = pos / entries_per_block;
    int entryIndex = pos % entries_per_block;

    return data[blockIndex] + entryIndex * size;
}

/*
Using insertion sort like we did in the first case of the sort function
We sort all pinned blocks that can fit into the ISAM_BUFFERS_FOR_SORTING
*/
ISAM_ErrorCode sortLoadedBlocks(char **data, int totalEntries, ISAM_info *metadata) {
    int entry_size = metadata->attrlen + sizeof(int);
    char* tmp = malloc(entry_size);
    if (tmp == NULL){
        snprintf(isamLastError, sizeof(isamLastError), "Memory allocation failed");
        return ISAM_ENOMEM;
    }
    for (int i = 1; i < totalEntries; i++) {
        char* cur = get_entry(data, i, metadata->entries_per_block, entry_size);
        memcpy(tmp, cur, entry_size);
        int j = i - 1;
        while (j >= 0) {
            char* prev = get_entry(data, j, metadata->entries_per_block, entry_size);
            if (keycmp(prev, tmp, metadata) <= 0)
                break;
            char *next = get_entry(data, j + 1, metadata->entries_per_block, entry_size);
            memcpy(next, prev, entry_size);
            j--;
        }
        char* dst = get_entry(data, j + 1, metadata->entries_per_block, entry_size);
        memcpy(dst, tmp, entry_size);
    }
    free(tmp);
    return ISAM_OK;
}

/*
Function that actually utilizes the above to create the runs by calculating their number
based on the available buffers and then loading B-1 blocks sorting them and then putting them in
a temporary file that acts as the run. 
*/
ISAM_ErrorCode createSortedRuns(int fileDesc, ISAM_info *metadata, Run **result, int *runCount) {
    int B = ISAM_BUFFERS_FOR_SORTING;
    int entry_size = metadata->attrlen + sizeof(int);
    *runCount = (metadata->datablocks + B - 1) / B;
    Run* runs = calloc(*runCount, sizeof(Run));
    if (!runs){
        snprintf(isamLastError, sizeof(isamLastError), "Memory allocation failed");
        return ISAM_ENOMEM;
    }
    int processed = 0;
    for (int r = 0; r < *runCount; r++) {
        int startBlock = r * B;
        int count = metadata->datablocks - startBlock;
        if (count > B) count = B;
        BF_Block** blocks = calloc(count, sizeof(BF_Block *));
        char** data = calloc(count, sizeof(char *));
        if (!blocks || !data){
            snprintf(isamLastError, sizeof(isamLastError), "Memory allocation failed");
            return ISAM_ENOMEM;
        }
        for (int i = 0; i < count; i++) {
            BF_Block_Init(&blocks[i]);
            if (BF_GetBlock(fileDesc, startBlock + i + 1, blocks[i]) != BF_OK) return ISAM_ERROR;
            data[i] = BF_Block_GetData(blocks[i]);
        }
        // Calculate how many valid entries are in this group.
        int groupEntries = metadata->entries - processed;
        if (groupEntries > count * metadata->entries_per_block) groupEntries = count * metadata->entries_per_block;
        // Sort the group in memory.
        sortLoadedBlocks(data, groupEntries, metadata);
        // Create the temporary run file.
        snprintf(runs[r].name, sizeof(runs[r].name),"%.*s_run_%d",(int)sizeof(runs[r].name) - 16,metadata->fileName, r);
        if (BF_CreateFile(runs[r].name) != BF_OK)
            return ISAM_ERROR;
        if (BF_OpenFile(runs[r].name, &runs[r].filedesc) != BF_OK)
            return ISAM_ERROR;
        runs[r].entries = groupEntries;
        runs[r].blocks = (groupEntries + metadata->entries_per_block - 1) / metadata->entries_per_block;
        // Write the sorted entries into the temporary file.
        BF_Block* outputBlock;
        BF_Block_Init(&outputBlock);
        int outputPos = 0;
        int copied = 0;
        if (BF_AllocateBlock(runs[r].filedesc, outputBlock) != BF_OK)
            return ISAM_ERROR;
        char* outputData = BF_Block_GetData(outputBlock);
        while (copied < groupEntries) {
            int sourceBlock = copied / metadata->entries_per_block;
            int sourceEntry = copied % metadata->entries_per_block;
            char* src = data[sourceBlock] +sourceEntry * entry_size;
            memcpy(outputData + outputPos * entry_size, src, entry_size);
            copied++;
            outputPos++;
            if (outputPos == metadata->entries_per_block && copied < groupEntries) {
                BF_Block_SetDirty(outputBlock);
                BF_UnpinBlock(outputBlock);
                BF_Block_Destroy(&outputBlock);
                BF_Block_Init(&outputBlock);
                if (BF_AllocateBlock(runs[r].filedesc, outputBlock) != BF_OK)
                    return ISAM_ERROR;
                outputData = BF_Block_GetData(outputBlock);
                outputPos = 0;
            }
        }
        BF_Block_SetDirty(outputBlock);
        BF_UnpinBlock(outputBlock);
        BF_Block_Destroy(&outputBlock);

        // Release the original blocks after copying their entries.
        for (int i = 0; i < count; i++) {
            BF_Block_SetDirty(blocks[i]);
            BF_UnpinBlock(blocks[i]);
            BF_Block_Destroy(&blocks[i]);
        }

        free(blocks);
        free(data);
        processed += groupEntries;
    }
    *result = runs;
    return ISAM_OK;
}

ISAM_ErrorCode mergeRuns(Run *runs, int count, ISAM_info *metadata, Run *result, int pass, int group) {
    int entry_size = metadata->attrlen + sizeof(int);
    int totalEntries = 0;
    for (int i = 0; i < count; i++)
        totalEntries += runs[i].entries;
    int* pos = calloc(count, sizeof(int));
    BF_Block** inputBlocks = calloc(count, sizeof(BF_Block *));
    char** inputData = calloc(count, sizeof(char *));
    if (!pos || !inputBlocks || !inputData){
        snprintf(isamLastError, sizeof(isamLastError), "Memory allocation failed");
        return ISAM_ENOMEM;
    }
    // Open the first input block of each run.
    for (int i = 0; i < count; i++) {
        BF_Block_Init(&inputBlocks[i]);
        if (BF_GetBlock(runs[i].filedesc, 0, inputBlocks[i]) != BF_OK)
            return ISAM_ERROR;
        inputData[i] = BF_Block_GetData(inputBlocks[i]);
    }
    // Create output run.
    snprintf(result->name, sizeof(result->name),"%.*s.merged.%d.%d",(int)sizeof(result->name) - 32,metadata->fileName, pass, group);
    if (BF_CreateFile(result->name) != BF_OK)
        return ISAM_ERROR;
    if (BF_OpenFile(result->name, &result->filedesc) != BF_OK)
        return ISAM_ERROR;
    result->entries = totalEntries;
    result->blocks = (totalEntries + metadata->entries_per_block - 1) / metadata->entries_per_block;
    BF_Block* outputBlock;
    BF_Block_Init(&outputBlock);
    if (BF_AllocateBlock(result->filedesc, outputBlock) != BF_OK)
        return ISAM_ERROR;
    char* outputData = BF_Block_GetData(outputBlock);
    int outputPos = 0;
    int outputCount = 0;
    while (outputCount < totalEntries) {
        int smallest = -1;
        // Find the run containing the smallest current entry.
        for (int i = 0; i < count; i++) {
            if (pos[i] >= runs[i].entries)
                continue;
            int localpos = pos[i] % metadata->entries_per_block;
            char* candidate = inputData[i] + localpos * entry_size;
            if (smallest == -1) {
                smallest = i;
            } 
            else {
                int smallestLocal = pos[smallest] % metadata->entries_per_block;
                char *currentSmallest =
                    inputData[smallest] +
                    smallestLocal * entry_size;
                if (keycmp(candidate, currentSmallest, metadata) < 0)
                    smallest = i;
            }
        }
        // Copy the smallest entry to the output.
        int localpos = pos[smallest] % metadata->entries_per_block;
        char* src = inputData[smallest] +localpos * entry_size;
        memcpy(outputData + outputPos * entry_size, src, entry_size);
        pos[smallest]++;
        outputPos++;
        outputCount++;
        // Output block is full.
        if (outputPos == metadata->entries_per_block && outputCount < totalEntries) {
            BF_Block_SetDirty(outputBlock);
            BF_UnpinBlock(outputBlock);
            BF_Block_Destroy(&outputBlock);
            BF_Block_Init(&outputBlock);
            if (BF_AllocateBlock(result->filedesc, outputBlock) != BF_OK)
                return ISAM_ERROR;
            outputData = BF_Block_GetData(outputBlock);
            outputPos = 0;
        }
        // Load the next input block when necessary.
        if (pos[smallest] < runs[smallest].entries && pos[smallest] % metadata->entries_per_block == 0) {
            BF_UnpinBlock(inputBlocks[smallest]);
            BF_Block_Destroy(&inputBlocks[smallest]);
            inputBlocks[smallest] = NULL;
            BF_Block_Init(&inputBlocks[smallest]);
            int nextBlock = pos[smallest] / metadata->entries_per_block;
            if (BF_GetBlock(runs[smallest].filedesc, nextBlock, inputBlocks[smallest]) != BF_OK) {
                return ISAM_ERROR;
            }
            inputData[smallest] = BF_Block_GetData(inputBlocks[smallest]);
        }
    }
    //Result WB and Mem cleanup.
    BF_Block_SetDirty(outputBlock);
    BF_UnpinBlock(outputBlock);
    BF_Block_Destroy(&outputBlock);
    for (int i = 0; i < count; i++) {
        if (inputBlocks[i] != NULL) {
            BF_UnpinBlock(inputBlocks[i]);
            BF_Block_Destroy(&inputBlocks[i]);
        }
    }
    free(pos);
    free(inputBlocks);
    free(inputData);
    return ISAM_OK;
}

/*
Call when all runs have merged into a single one to copy them back to the original Index file 
*/
ISAM_ErrorCode copyRunToOriginal(int fileDesc, Run *run, ISAM_info *metadata) {
    int entrySize = metadata->attrlen + sizeof(int);
    BF_Block *inputBlock;
    BF_Block *outputBlock;
    BF_Block_Init(&inputBlock);
    BF_Block_Init(&outputBlock);
    int copied = 0;
    if (BF_GetBlock(run->filedesc, 0, inputBlock) != BF_OK) return ISAM_ERROR;
    if (BF_GetBlock(fileDesc, 1, outputBlock) != BF_OK) return ISAM_ERROR;
    char* inputData = BF_Block_GetData(inputBlock);
    char* outputData = BF_Block_GetData(outputBlock);
    while (copied < run->entries) {
        int inputPosition = copied % metadata->entries_per_block;
        int outputPosition = copied % metadata->entries_per_block;
        memcpy(outputData + outputPosition * entrySize, inputData + inputPosition * entrySize, entrySize);
        copied++;
        // Move to next original entry block.
        if (copied < run->entries && copied % metadata->entries_per_block == 0) {
            BF_Block_SetDirty(outputBlock);
            BF_UnpinBlock(outputBlock);
            BF_Block_Destroy(&outputBlock);
            BF_Block_Init(&outputBlock);
            int nextOriginalBlock = 1 + copied / metadata->entries_per_block;
            if (BF_GetBlock(fileDesc, nextOriginalBlock, outputBlock) != BF_OK)
                return ISAM_ERROR;

            outputData = BF_Block_GetData(outputBlock);
        }
        // Move to next temporary run block.
        if (copied < run->entries && copied % metadata->entries_per_block == 0) {
            BF_UnpinBlock(inputBlock);
            BF_Block_Destroy(&inputBlock);
            BF_Block_Init(&inputBlock);
            int nextRunBlock = copied / metadata->entries_per_block;
            if (BF_GetBlock(run->filedesc, nextRunBlock, inputBlock) != BF_OK)
                return ISAM_ERROR;
            inputData = BF_Block_GetData(inputBlock);
        }
    }
    BF_Block_SetDirty(outputBlock);
    BF_UnpinBlock(outputBlock);
    BF_Block_Destroy(&outputBlock);
    BF_UnpinBlock(inputBlock);
    BF_Block_Destroy(&inputBlock);
    return ISAM_OK;
}

ISAM_ErrorCode ISAM_SortAscending(int IndexFileDesc){
    //Sanity checks
    if (!openIsamFiles[IndexFileDesc]){
        return ISAM_ERROR;
    }
    ISAM_info* metadata = malloc(sizeof(ISAM_info));
    char* data = BF_Block_GetData(openIsamFiles[IndexFileDesc]);
    memcpy(metadata, data, sizeof(ISAM_info));
    if (strcmp(metadata->filetype, "ISAM_file") != 0){
        free(metadata);
        snprintf(isamLastError, sizeof(isamLastError), "File is of the wrong type");
        return ISAM_ETYPE;//file open is not ISAM file.
    } 
    if(metadata->Sorted == 1){
        return ISAM_OK;
    }
    if(metadata->entries == 0){
        snprintf(isamLastError, sizeof(isamLastError), "File is empty");
        return ISAM_EOF;
    }
    //If available blocks are more or the same as 
    //the blocks in the file just sort the       whole file in main mem
    //Else sort externally
    int entry_size = metadata->attrlen + sizeof(int);
    if(metadata->datablocks <= ISAM_BUFFERS_FOR_SORTING){
        char** data = malloc(metadata->datablocks*sizeof(char*));
        BF_Block** blocks = malloc(metadata->datablocks*sizeof(BF_Block*));
        //Get all blocks and their data
        for (int i = 0; i < metadata->datablocks; i++){
            BF_Block_Init(&blocks[i]);
            CALL_BF(BF_GetBlock(IndexFileDesc, i + 1, blocks[i]));
            data[i] = BF_Block_GetData(blocks[i]);
        }
        char* tmp = malloc(entry_size);
        if (!tmp){
            for (int i = 0; i<metadata->datablocks; i++){
                BF_Block_Destroy(&blocks[i]);
            }
            free(data);
            free(blocks);
            snprintf(isamLastError, sizeof(isamLastError), "Memory allocation failed");
            return ISAM_ENOMEM;
        } 
        //In place sorting using insertion sort
        //We treat the whole entry as one entity despite actual representation
        //as two variables in succession
        for (int i = 1; i < metadata->entries; i++){
            char* cur = get_entry(data, i, metadata->entries_per_block, entry_size);
            memcpy(tmp, cur, entry_size);
            int j = i - 1;
            while (j >= 0) {
                char* prev = get_entry(data, j, metadata->entries_per_block, entry_size);
                if (keycmp(prev, tmp, metadata) <= 0)
                    break;
                char *next = get_entry(data, j+1, metadata->entries_per_block, entry_size);
                memcpy(next, prev, entry_size);
                j--;
            }
            char* dst = get_entry(data, j+1, metadata->entries_per_block, entry_size);
            memcpy(dst, tmp, entry_size);
        }    
        //Unpin/setdirty/destroy local instances of blocks
        for (int i = 0; i<metadata->datablocks; i++){
                BF_Block_SetDirty(blocks[i]);
                BF_UnpinBlock(blocks[i]);
                BF_Block_Destroy(&blocks[i]);
        }
        free(data);
        free(blocks);
    }
    else{//External sorting
        int B = ISAM_BUFFERS_FOR_SORTING;//Defined in ISAM.h
        Run* runs;
        int runcount;
        if(createSortedRuns(IndexFileDesc, metadata, &runs, &runcount) != ISAM_OK){
            free(metadata);
            return ISAM_ERROR;
        }
        int pass = 0;

        while (runcount > 1) {
            int maxgroup = B - 1;
            int newcount = 0;
            int newcap = (runcount + maxgroup - 1) / maxgroup;
            Run* newruns = calloc(newcap, sizeof(Run));
            if (!newruns) {
                free(metadata);
                snprintf(isamLastError, sizeof(isamLastError), "Memory allocation failed");
                return ISAM_ENOMEM;
            }
            for (int i = 0; i < runcount; ) {
                int groupsize = runcount - i;
                if (groupsize > maxgroup) groupsize = maxgroup;
                if (groupsize == 1) {
                    newruns[newcount++] = runs[i];
                    i++;
                    continue;
                }
                Run merged;
                if (mergeRuns(&runs[i], groupsize, metadata, &merged, pass, newcount) != ISAM_OK) {
                    free(metadata);
                    free(newruns);
                    return ISAM_ERROR;
                }
                newruns[newcount++] = merged;
                for (int j = 0; j < groupsize; j++) {
                    BF_CloseFile(runs[i + j].filedesc);
                    remove(runs[i + j].name);
                }
                i += groupsize;
            }
            free(runs);
            runs = newruns;
            runcount = newcount;
            pass++;
        }
        if (copyRunToOriginal(IndexFileDesc, &runs[0], metadata) != ISAM_OK){
            free(metadata);
            return ISAM_ERROR;
        }
        BF_CloseFile(runs[0].filedesc);
        if (remove(runs[0].name) != 0) {
            free(metadata);
            return ISAM_ERROR;
        }
        free(runs);
    }
    //Need to construct the second level now 
    int entries_per_block = metadata->entries_per_block;
    int block_count = (metadata->datablocks + entries_per_block - 1) / entries_per_block;
    int entry_count = 0;
    int dirEntries = 0;
    BF_Block *dataBlock = NULL;
    BF_Block *dirBlock = NULL;
    BF_Block_Init(&dirBlock);
    for (int blockID = 1; blockID <= metadata->datablocks; blockID++) {
        BF_Block_Init(&dataBlock);
        if (BF_GetBlock(IndexFileDesc, blockID, dataBlock) != BF_OK) return ISAM_ERROR;
        if (entry_count % entries_per_block == 0) {
            if (entry_count > 0) {
                int *counter = (int *)(BF_Block_GetData(dirBlock) + entry_size * entries_per_block);
                *counter = dirEntries;
                BF_Block_SetDirty(dirBlock);
                BF_UnpinBlock(dirBlock);
                BF_Block_Destroy(&dirBlock);
                BF_Block_Init(&dirBlock);
            }
            if (BF_AllocateBlock(IndexFileDesc, dirBlock) != BF_OK) return ISAM_ERROR;
            dirEntries = 0;
        }
        char *data = BF_Block_GetData(dataBlock);
        char *directoryData = BF_Block_GetData(dirBlock);
        int pos = dirEntries * entry_size;
        memcpy(directoryData + pos, data, metadata->attrlen);
        memcpy(directoryData + pos + metadata->attrlen, &blockID, sizeof(int));
        dirEntries++;
        entry_count++;
        BF_UnpinBlock(dataBlock);
        BF_Block_Destroy(&dataBlock);
    }
    int *counter = (int *)(BF_Block_GetData(dirBlock) + entry_size * entries_per_block);
    *counter = dirEntries;
    BF_Block_SetDirty(dirBlock);
    BF_UnpinBlock(dirBlock);
    BF_Block_Destroy(&dirBlock);
    metadata->indexblocks = block_count;
    metadata->firstindexblock = block_count > 0 ? metadata->datablocks + 1 : -1;
    metadata->Sorted = 1;
    memcpy(BF_Block_GetData(openIsamFiles[IndexFileDesc]), metadata, sizeof(ISAM_info));
    BF_Block_SetDirty(openIsamFiles[IndexFileDesc]);
    free(metadata);
    return ISAM_OK;
}





static int matchesOp(int cmp, int operation) {
    if (operation == EQUAL) return (cmp == 0);
    if (operation == LESS_THAN) return (cmp < 0);
    if (operation == GREATER_THAN) return (cmp > 0);
    return 0;
}

static int findStartBlock(int fd, ISAM_info *info, void *value) {
    if (info->indexblocks <= 0 || info->firstindexblock <= 0) return 1;

    int entry_size = info->attrlen + sizeof(int);
    int target_1st_block = 1; // Default to the very first data block

    BF_Block *idx_block = NULL;
    BF_Block_Init(&idx_block);

    // Scan through all 2nd-level index blocks sequentially
    for (int b = 0; b < info->indexblocks; b++) {
        int block_id = info->firstindexblock + b;
        if (BF_GetBlock(fd, block_id, idx_block) != BF_OK) break;

        char *data = BF_Block_GetData(idx_block);
        // Retrieve local entry count stored at the end of the block
        int count = *(int *)(data + entry_size * info->entries_per_block);

        for (int i = 0; i < count; i++) {
            char *key_ptr = data + i * entry_size;
            int pointed_block;
            memcpy(&pointed_block, key_ptr + info->attrlen, sizeof(int));

            // Keep updating target block while directory key < search value
            if (keycmp(key_ptr, value, info) < 0) {
                target_1st_block = pointed_block;
            } else {
                // Directory is sorted, so no subsequent entry can be < value
                BF_UnpinBlock(idx_block);
                BF_Block_Destroy(&idx_block);
                return target_1st_block;
            }
        }
        BF_UnpinBlock(idx_block);
    }

    BF_Block_Destroy(&idx_block);
    return target_1st_block;
}

ISAM_ErrorCode ISAM_GetNextEntry(int IndexFileDesc, void *value, int operation, int *retBlokID) {
    if (IndexFileDesc >= BF_MAX_OPEN_FILES || openIsamFiles[IndexFileDesc] == NULL) {
        return ISAM_ERROR;
    }
    if (value == NULL || retBlokID == NULL || operation < 1 || operation > 3) {
        return ISAM_ERROR;
    }

    ISAM_info *info = (ISAM_info *)BF_Block_GetData(openIsamFiles[IndexFileDesc]);

    // If the index has no entries yet
    if (info->datablocks == 0 || info->entries == 0) {
        info->activeScan = 0;
        snprintf(isamLastError, sizeof(isamLastError), "Index has no entries");
        return ISAM_EOVAL;
    }

    // Determine whether to start a new scan or resume the previous one
    int isNewSearch = 0;
    if (!info->activeScan || info->lastOp!= operation ||
        keycmp(info->lastValue, value, info) != 0) {
        isNewSearch = 1;
    }

    if (isNewSearch) {
        info->activeScan = 1;
        info->lastOp = operation;
        memset(info->lastValue, 0, sizeof(info->lastValue));
        memcpy(info->lastValue, value, info->attrlen);
        info->currEntryIdx = 0;

        // If sorted and searching for EQUAL or GREATER_THAN, jump via 2nd-level index
        // otherwise start scanning from Block 1.
        if (info->Sorted && (operation == EQUAL || operation == GREATER_THAN)) {
            info->currBlockID = findStartBlock(IndexFileDesc, info, value);
        } else {
            info->currBlockID = 1;
        }
    }

    // Scan 1st-level index blocks starting from saved cursor
    int entry_size = info->attrlen + sizeof(int);
    BF_Block *block = NULL;
    BF_Block_Init(&block);

    while (info->currBlockID <= info->datablocks) {
        if (BF_GetBlock(IndexFileDesc, info->currBlockID, block) != BF_OK) {
            BF_Block_Destroy(&block);
            return ISAM_ERROR;
        }

        char *data = BF_Block_GetData(block);
        int entries_in_block = *(int *)(data + entry_size * info->entries_per_block);

        for (int i = info->currEntryIdx; i < entries_in_block; i++) {
            char *entry_key = data + i * entry_size;
            int cmp = keycmp(entry_key, value, info);

            // Early-exit optimization on sorted indexes:
            // - For EQUAL: stop as soon as entry_key > value
            // - For LESS_THAN: stop as soon as entry_key >= value
            if (info->Sorted) {
                if ((operation == EQUAL && cmp > 0) || (operation == LESS_THAN && cmp >= 0)) {
                    BF_UnpinBlock(block);
                    BF_Block_Destroy(&block);
                    info->activeScan = 0;
                    BF_Block_SetDirty(openIsamFiles[IndexFileDesc]);
                    return ISAM_EOVAL;
                }
            }

            // 4. Match found: extract data blockID, advance cursor for next call, and return
            if (matchesOp(cmp, operation)) {
                memcpy(retBlokID, entry_key + info->attrlen, sizeof(int));

                // Advance cursor to the next entry (or the start of the next block)
                if (i + 1 < entries_in_block) {
                    info->currEntryIdx = i + 1;
                } else {
                    info->currBlockID++;
                    info->currEntryIdx = 0;
                }

                // Unpin data block (never dirty since GetNextEntry is read-only)
                BF_UnpinBlock(block);
                BF_Block_Destroy(&block);
                // Mark Block 0 dirty because iterator cursor fields were updated
                BF_Block_SetDirty(openIsamFiles[IndexFileDesc]);
                return ISAM_OK;
            }
        }

        // Finished scanning current block with no more matches; move to next block
        BF_UnpinBlock(block);
        info->currBlockID++;
        info->currEntryIdx = 0;
    }

    
    BF_Block_Destroy(&block);
    info->activeScan = 0;
    BF_Block_SetDirty(openIsamFiles[IndexFileDesc]);
    return ISAM_EOVAL;
}

void ISAM_PrintError(char *ErrorString) {
    if (ErrorString != NULL && ErrorString[0] != '\0') {
        fprintf(stderr, "%s: %s\n", ErrorString, isamLastError);
    } else {
        fprintf(stderr, "%s\n", isamLastError);
    }
}

void ISAM_Close() {
    for (int i = 0; i < BF_MAX_OPEN_FILES; i++) {
        if (openIsamFiles[i] != NULL) {
            ISAM_CloseIndexFile(i);
        }
    }
}
