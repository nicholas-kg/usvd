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
        fprintf(stderr, "Error. File the index is supposed to be based on doesn't exist\n");
        CALL_BF(BF_DestroyFile(fileName)); //destroy file 
        return ISAM_ERROR;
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
    info->filetype = "ISAM file";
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
