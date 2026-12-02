#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "bf.h"
#include "block_records.h"
#include "hp_file.h"
#include "record.h"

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
ISAM_ErrorCode ISAM_CreateIndex(const char *fileName, const chat *attrName,const int attrLen){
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
    if(metadata->datablocks <= ISAM_BUFFERS_FOR_SORTING){
        char** data = malloc(metadata->datablocks*sizeof(char*));
        BF_Block** blocks = malloc(metadata->datablocks*sizeof(BF_Block*));
        //Get all blocks and their data
        for (int i = 0; i < metadata->datablocks; i++){
            blocks[i] = BF_Block_Init(&block[i]);
            data[i] = BF_Block_GetData(blocks[i]);
        }
        //In place sorting 
        for (int i = 0; i < metadata->entries; i++){
            //Allocate a tmp variable and use memcpy

            //curr = entriy at position j
            //j = data[i / metadata->entries_per_block] + i % metadata->entries_per_block*sizeof(ISAM_entry)

            //m = j-1
            //implement insertion sort 
            //Put curr in position j+1

            
        }
        //Unpin/setdirty/destroy local instances of blocks
        free(data);
        free(blocks);
    }
    else{//External sorting

    }
    free(metadata);
    return ISAM_OK;
}