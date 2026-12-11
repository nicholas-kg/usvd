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
  {                           \
    BF_ErrorCode code = call; \
    if (code != BF_OK) {      \
      BF_PrintError(code);    \
      return HP_ERROR;        \
    }                         \
  }

/*Remember to put function prototypes in ISAM.h and in makefile*/

//MAKE SURE TO ALWAYS CHECK WHETHER THIS IS < MAX_OPEN_FILES
static int openCount = 0;
//array that stores block 0 of every open file
static BF_Block *openIsamFiles[BF_MAX_OPEN_FILES] = {NULL};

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
        return ISAM_ERROR;
    }
    if ((strcmp(attrName, "id") == 0 && attrLen != sizeof(int)) ||
        (strcmp(attrName, "firstname") == 0 && attrLen != 25) ||
        (strcmp(attrName, "lastname") == 0 && attrLen != 20) ||
        (strcmp(attrName, "postcode") == 0 && attrLen != sizeof(int)) ||
        (strcmp(attrName, "city") == 0 && attrLen != 20)) {
        return ISAM_ERROR;
    }

    int fileDesc;
    BF_Block*  block;
    ISAM_info* info= malloc(sizeof(ISAM_info));
    if (!info) return ISAM_ERROR;
    //Check if the file we want to base the index on exists
    if(CALL_BF(BF_CreateFile(fileName)) == BF_OK){//This should return an error since file must exist
        CALL_BF(BF_DestroyFile(fileName)); //destroy file 
        return ISAM_ENOFILE;
    }
    char newname[256];
    strcpy(newname, fileName);
    strcat(newname, "-");
    strcat(newname, attrName);
    strcat(newname, ".isam");
	/*We don't add this to the openIndexfiles array since
	it will be closed in the end of this function*/
    CALL_BF(BF_CreateFile(newname));
    CALL_BF(BF_OpenFile(newname, &fileDesc));
    BF_Block_Init(&block);
    CALL_BF(BF_AllocateBlock(fileDesc, block));

    char* data = BF_Block_GetData(block);
    //Metadata initialization (Read more in ISAM.h)
    strncpy(info->fileName, newname, sizeof(info->fileName) - 1);
    info->fileName[sizeof(info->fileName) - 1] = '\0';
    info->filetype = "ISAM_file";
    strncpy(info->attr, attrName, sizeof(info->attr) - 1);
    info->attrlen = attrLen;
    //Calculate max possible entries in an isam block 
    info->entries_per_block = floor(BF_BLOCK_SIZE/sizeof(int)*sizeof(attrLen)); 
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
ISAM_ErrorCode ISAM_DestroyIndex(const char *InexFileName){
    ISAM_info* metadata = malloc(sizeof(ISAM_info));
    //Check if the file is open. If yes->ISAM_Error
    for (int i = 0; i < BF_MAX_OPEN_FILES; i++){
        if (!metadata) return ISAM_ERROR;
        if (!openIndexfiles[i]) continue;
        char* mdata = BF_Block_GetData(openIndexfiles[i]);
        memcpy(metadata, mdata, sizeof(ISAM_info));
        if (strcmp(metadata->fileName, InexFileName) == 0){
            return ISAM_EOPEN;
        }   
    }
    free(metadata);
    CALL_BF(BF_DestroyFile(IndexFileName));     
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
        if (openIndexFiles[i]==NULL) continue;
        char* data = BF_Block_GetData(openIndexFiles[i]);
        memcpy(metadata, data, sizeof(ISAM_info));
        if (strcmp(metadata->fileName, fileName) == 0){
            free(metadata);
            return ISAM_EOPEN;//file is open
        } 
    }
	CALL_BF(BF_OpenFile(fileName, fileDesc));
	if(BF_GetBlock(*fileDesc, 0,first)!=BF_OK){
        BF_Block_Destroy(&first);
        BF_CloseFile(*fileDesc);
        free(metadata);
        return ISAM_ERROR;
    }
    //Read and check metadata 
  	char* mdata = BF_Block_GetData(first);
	memcpy(metadata, mdata, sizeof(ISAM_info));
  	if (strcmp(metadata->filetype, "ISAM_file") != 0){
        BF_Block_Destroy(&first);
		BF_CloseFile(*fileDesc);
        free(metadata);
		return ISAM_ERROR;
	}
    //Add file to the open index array
    openIndexFiles[*fileDesc] = first;
	openCount++;
    free(metadata);
    return ISAM_OK;
}

ISAM_ErrorCode  ISAM_InsertEntry(int IndexFileDesc, void *entryValue, void *entryBlockID){
    if(openCount>BF_MAX_OPEN_FILES || openIsamFiles[IndexFileDesc]==NULL) return ISAM_ERROR;
    if(entryValue == NULL || entryBlockID == NULL) return ISAM_ERROR;

    BF_Block *mdata = openIsamFiles[IndexFileDesc];
    ISAM_info *info = (ISAM_info *)BF_Block_GetData(mdata);
    
    if(info->Sorted){
        return ISAM_ERROR;
    }

    BF_Block *target_block =NULL;
    BF_Block_Init(&target_block);

    int blocks_num = 0;
    if (BF_GetBlockCounter(IndexFileDesc, &blocks_num) != BF_OK) {
        BF_Block_Destroy(&target_block);
        return ISAM_ERROR;
    }

    int records_in_block = 0;
    int is_new_block = 0;
    int entry_size = info->attrlen + sizeof(int);

    if(blocks_num == 1){
        CALL_BF(BF_AllocateBlock(fileDesc, target_block));
        records_in_block = 0;
        is_new_block = 1;
    }else{
        char* data = BF_Block_GetData(target_block);
        int* counter = (int*)(data+sizeof(Record)*RECORDS_PER_BLOCK);
        records_in_block = *counter;

        if(records_in_block >= info->entries_per_block){
            CALL_BF(BF_UnpinBlock(target_block));
            CALL_BF(BF_AllocateBlock(fileDesc,target_block));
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
char* get_entry(char** data, int pos, int size, int entries_per_block){
    int blockIndex = pos / entriesPerBlock;
    int entryIndex = pos % entriesPerBlock;

    return data[blockIndex] + entryIndex * size;
}

/*
Using insertion sort like we did in the first case of the sort function
We sort all pinned blocks that can fit into the ISAM_BUFFERS_FOR_SORTING
*/
void sortLoadedBlocks(char **data, int totalEntries, ISAM_info *metadata) {
    int entry_size = metadata->attrlen + sizeof(int);
    char* tmp = malloc(entry_size);
    if (tmp == NULL)
        return ISAM_ENOMEM; 
    for (int i = 1; i < totalEntries; i++) {
        char* cur = getEntry(data, i, metadata->entries_per_block, entry_size);
        memcpy(tmp, cur, entry_size);
        int j = i - 1;
        while (j >= 0) {
            char* prev = getEntry(data, j, metadata->entries_per_block, entry_size);
            if (keycmp(prev, tmp, metadata) <= 0)
                break;
            char *next = getEntry(data, j + 1, metadata->entries_per_block, entry_size);
            memcpy(next, prev, entry_size);
            j--;
        }
        char* dst = getEntry(data, j + 1, metadata->entries_per_block, entry_size);
        memcpy(dst, tmp, entry_size);
    }
    free(tmp);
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
    if (!runs) return ISAM_ENOMEM;
    int processed = 0;
    for (int r = 0; r < *runCount; r++) {
        int startBlock = r * B;
        int count = metadata->datablocks - startBlock;
        if (count > B) count = B;
        BF_Block** blocks = calloc(count, sizeof(BF_Block *));
        char** data = calloc(count, sizeof(char *));
        if (!blocks || !data) return ISAM_ENOMEM;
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
        // Release the original blocks before writing the run.
        for (int i = 0; i < count; i++) {
            BF_Block_SetDirty(blocks[i]);
            BF_UnpinBlock(blocks[i]);
            BF_Block_Destroy(&blocks[i]);
        }
        free(blocks);
        // Create the temporary run file.
        snprintf(runs[r].filename, sizeof(runs[r].filename),"%s_run_%d", metadata->filename, r);
        if (BF_CreateFile(runs[r].filename) != BF_OK)
            return ISAM_ERROR;
        if (BF_OpenFile(runs[r].filename, &runs[r].fileDesc) != BF_OK)
            return ISAM_ERROR;
        runs[r].entries = groupEntries;
        runs[r].blocks = (groupEntries + metadata->entries_per_block - 1) / metadata->entries_per_block;
        // Write the sorted entries into the temporary file.
        BF_Block* outputBlock;
        BF_Block_Init(&outputBlock);
        int outputPos = 0;
        int copied = 0;
        if (BF_AllocateBlock(runs[r].fileDesc, outputBlock) != BF_OK)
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
                if (BF_AllocateBlock(runs[r].fileDesc, outputBlock) != BF_OK)
                    return ISAM_ERROR;
                outputData = BF_Block_GetData(outputBlock);
                outputPos = 0;
            }
        }
        BF_Block_SetDirty(outputBlock);
        BF_UnpinBlock(outputBlock);
        BF_Block_Destroy(&outputBlock);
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
    if (!pos || !inputBlocks || !inputData)
        return ISAM_ENOMEM;
    // Open the first input block of each run.
    for (int i = 0; i < count; i++) {
        BF_Block_Init(&inputBlocks[i]);
        if (BF_GetBlock(runs[i].fileDesc, 0, inputBlocks[i]) != BF_OK)
            return ISAM_ERROR;
        inputData[i] = BF_Block_GetData(inputBlocks[i]);
    }
    // Create output run.
    snprintf(result->filename, sizeof(result->filename),"%s.merged.%d.%d",metadata->filename, pass, group);
    if (BF_CreateFile(result->filename) != BF_OK)
        return ISAM_ERROR;
    if (BF_OpenFile(result->filename, &result->fileDesc) != BF_OK)
        return ISAM_ERROR;
    result->entries = totalEntries;
    result->blocks = (totalEntries + metadata->entries_per_block - 1) / metadata->entries_per_block;
    BF_Block* outputBlock;
    BF_Block_Init(&outputBlock);
    if (BF_AllocateBlock(result->fileDesc, outputBlock) != BF_OK)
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
            if (BF_AllocateBlock(result->fileDesc, outputBlock) != BF_OK)
                return ISAM_ERROR;
            outputData = BF_Block_GetData(outputBlock);
            outputPos = 0;
        }
        // Load the next input block when necessary.
        if (pos[smallest] < runs[smallest].entries && pos[smallest] % metadata->entries_per_block == 0) {
            BF_UnpinBlock(inputBlocks[smallest]);
            BF_Block_Destroy(&inputBlocks[smallest]);
            BF_Block_Init(&inputBlocks[smallest]);
            int nextBlock = pos[smallest] / metadata->entries_per_block;
            if (BF_GetBlock(runs[smallest].fileDesc, nextBlock, inputBlocks[smallest]) != BF_OK)
                return ISAM_ERROR;
            inputData[smallest] = BF_Block_GetData(inputBlocks[smallest]);
        }
    }
    //Result WB and Mem cleanup.
    BF_Block_SetDirty(outputBlock);
    BF_UnpinBlock(outputBlock);
    BF_Block_Destroy(&outputBlock);
    for (int i = 0; i < count; i++) {
        BF_UnpinBlock(inputBlocks[i]);
        BF_Block_Destroy(&inputBlocks[i]);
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
    if (BF_GetBlock(run->fileDesc, 0, inputBlock) != BF_OK) return ISAM_ERROR;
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
            if (BF_GetBlock(run->fileDesc, nextRunBlock, inputBlock) != BF_OK)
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
    if (!openIndexFiles[IndexFileDesc]){
        return ISAM_ERROR;
    }
    ISAM_info* metadata = malloc(sizeof(ISAM_info));
    char* data = BF_Block_GetData(openIndexFiles[IndexFileDesc]);
    memcpy(metadata, data, sizeof(ISAM_info));
    if (strcmp(metadata->filetype, "ISAM_file") != 0){
        free(metadata);
        return ISAM_ETYPE;//file open is not ISAM file.
    } 
    if(metadata->Sorted == 1){
        return ISAM_OK;
    }
    if(metadata->entries == 0){
        return ISAM_EOF;
    }
    //If available blocks are more or the same as 
    //the blocks in the file just sort the whole file in main mem
    //Else sort externally
    int entry_size = metadata->attrlen + sizeof(int);
    if(metadata->datablocks <= ISAM_BUFFERS_FOR_SORTING){
        char** data = malloc(metadata->datablocks*sizeof(char*));
        BF_Block** blocks = malloc(metadata->datablocks*sizeof(BF_Block*));
        //Get all blocks and their data
        for (int i = 0; i < metadata->datablocks; i++){
            blocks[i] = BF_Block_Init(&block[i]);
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
            return ISAM_ENOMEM;
        } 
        //In place sorting using insertion sort
        //We treat the whole entry as one entity despite actual representation
        //as two variables in succession
        for (int i = 1; i < metadata->entries; i++){
            char* cur = get_entry(data, i, entry_size, metadata->entries_per_block);
            memcpy(tmp, cur, entry_size);
            int j = i - 1;
            while (j >= 0) {
                char* prev = get_entry(data, j, entry_size, metadata->entries_per_block);
                if (keycmp(prev, tmp, metadata) <= 0)
                    break;
                char *next = get_entry(data, j+1, entry_size, metadata->entries_per_block);
                memcpy(next, prev, entry_size);
                j--;
            }
            char* dst = get_entry(data, j+1, entry_size, metadata->entries_per_block);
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
        int pass;
        while(runcount > 1){
            int maxgroup = B - 1;
            int newcount = 0;
            int newcap = (runCount + maxGroup - 1) / maxGroup;
            Run* newruns = calloc(newcap, sizeof(Run));
            if(!newruns){
                free(metadata);
                return ISAM_ENOMEM;
            }
            for (int i = 0; i < runcount; i++){
                int groupsize = runcount -1;
                if (groupsize > maxgroup) groupsize = maxgroup;
                if (groupsize != 1){
                    Run merged;
                    if (mergeRuns(&runs[i], groupsize, metadata, &merged, pass, newcount) != ISAM_OK){
                        free(metadata);
                        return ISAM_ERROR;
                    }
                    newruns[newcount++] = merged;
                    for (int j = 0; j < groupsize; j++){
                        BF_CloseFile(runs[i+j]->fileDesc);
                        BF_DestroyFile(runs[i+j]->filename);
                    }
                }    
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
        BF_CloseFile(runs[0]->fileDesc);
        BF_DestroyFile(runs[0]->filename);
        free(runs);
    }
    //Need to construct the second level now 
    int entries_per_block = BF_BLOCK_SIZE / entry_size;
    int block_count = (metadata->datablocks + entries_per_block - 1) / entries_per_block
    int Blockid;
    int entry_count = 0;
    BF_Block* dataBlock;
    BF_Block* dirBlock;
    BF_Block_Init(&directoryBlock);
    for (int blockID = 1; blockID <= metadata->datablocks; blockID++){
        BF_Block_Init(&dataBlock);
        if (BF_GetBlock(fileDesc, blockID, dataBlock) != BF_OK) return ISAM_ERROR;
        char* data = BF_Block_GetData(dataBlock);
        if (entry_count % entries_per_block == 0){
            if (BF_AllocateBlock(fileDesc, directoryBlock) != BF_OK) return ISAM_ERROR;
            Blockid = BF_GetBlockCounter(fileDesc) - 1;
        }
        char* directoryData = BF_Block_GetData(directoryBlock);
        int pos = (entry_count % entries_per_block)* entry_size;
        memcpy(directoryData + pos, data, metadata->attrlen);
        memcpy(directoryData + pos + metadata->attrlen, &blockID, sizeof(int));
        BF_Block_SetDirty(directoryBlock);
        entry_count++;
        if (BF_UnpinBlock(dataBlock) != BF_OK) return ISAM_ERROR;
        BF_Block_Destroy(&dataBlock);
    }
    BF_UnpinBlock(directoryBlock);
    metadata->indexblocks = block_count;
    metadata->firstindexblock = block_count > 0 ? metadata->datablocks + 1 : -1;
    metadata->Sorted = 1;
    
    // Update the pinned metadata block.
    memcpy(BF_Block_GetData(openIndexFiles[IndexFileDesc]), metadata, sizeof(ISAM_info));
    BF_Block_SetDirty(openIndexFiles[IndexFileDesc]);
    free(metadata);
    return ISAM_OK;
}