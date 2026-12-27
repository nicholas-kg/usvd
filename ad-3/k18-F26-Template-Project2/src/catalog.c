#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sys/stat.h>
#include <sys/types.h>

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

//For tracking open catalog files
//0->relations.tabl
//1->rel-attribute.tabl
//2->indx.tabl
static int catfiledesc[3] = NULL;
  
//Helpers to make the init code cleaner
typedef enum{
    REL=0,
    Attr=1,
    indx=2
}CatFiles;

static const char* CatFileNames[CatFiles] = {
    [REL] = "relations.tabl",
    [Attr] = "rel-attribute.tabl",
    [indx] = "indx.tabl"
};

CAT_ErrorCode CAT_GetTableInfo(const char *relName, RelCatEntry *outRel){
    if (!relName) return CAT_EARGS;
    if (!catfiledesc[0]){
        BF_OpenFile(CatFileNames[REL], &catfiledesc[0]);
    }
    int blocks;
    BF_GetBlockCounter(catfiledesc[0], &blocks);
    //Scan all entries in each block 
    for (int i = 0; i < blocks; i++){
        BF_Block* block;
        BF_Block_Init(&block);
        BF_GetBlock(catfiledesc[0], i, block);
        char* data = BF_BlockGetData(block);
        int entries;
        memcpy(&entries, data, sizeof(int));
        for (int j = 0; j < entries; j++){
            char* pos = data+4+j*sizeof(RelCatEntry);//data+counter+index
            RelCatEntry* entry = malloc(sizeof(RelCatEntry));
            if (!entry){
                BF_UnpinBlock(block);
                BF_Block_Destroy(block);
                return CAT_ENOMEM;
            }
            memcpy(entry, pos, sizeof(RelCatEntry));
            if (strcmp(entry->relName, relName) == 0){
                *outRel = *entry;
                free(entry);
                BF_UnpinBlock(block);
                BF_Block_Destroy(block);
                return CAT_OK;
            }
            free(entry);
        }
        BF_UnpinBlock(block);
        BF_Block_Destroy(block);
    }
    return CAT_NOTFOUND;
}

//Helper to use in qsort for attributes based on attribute Position
int compare(const void* a, const void* b){
    const AttrCatEntry *attr1 = a;
    const AttrCatEntry *attr2 = b;

    return attr1->attrPos - attr2->attrPos;
}

//The function will resize the outAttrs array so caller should not stress much 
//about its allocation
CAT_ErrorCode CAT_GetTableSchema(const char *relName, AttrCatEntry *outAttrs, int *outCount){
    if (!relName || !outAttrs) return CAT_EARGS;
    int found = 0;//Boolean flag to determine if a result is found
    *outCount = 0;
    if (!catfiledesc[1]){
        BF_OpenFile(CatFileNames[Attr], &catfiledesc[1]);
    }
    for (int i = 0; i < blocks; i++){
        BF_Block* block;
        BF_Block_Init(&block);
        BF_GetBlock(catfiledesc[1], i, block);
        char* data = BF_BlockGetData(block);
        int entries;
        memcpy(&entries, data, sizeof(int));
        for (int j = 0; j < entries; j++){
            char* pos = data+4+j*sizeof(AttrCatEntry);//data+counter+index
            AttrCatEntry* entry = malloc(sizeof(AttrCatEntry));
            if (!entry){
                BF_UnpinBlock(block);
                BF_Block_Destroy(block);
                return CAT_ENOMEM;
            }
            memcpy(entry, pos, sizeof(AttrCatEntry));
            if (strcmp(entry->relName, relName) == 0){
                outAttrs[*outCount] = *entry;
                (*outCount)++;
                found = 1;
            }
            free(entry);
        }
        BF_UnpinBlock(block);
        BF_Block_Destroy(block);
    }
    //Found data for the Schema of requested relation
    if (found){
        //resize the outAttrs array
        outAttrs = realloc(outAttrs, *outCount*sizeof(AttrCatEntry));
        //Sort results
        qsort(outAttrs, *outCount, sizeof(AttrCatEntry), compare);
        return CAT_OK;
    }
    return CAT_NOTFOUND;
}

//This assumes that the GetTableSchema works
CAT_ErrorCode CAT_GetAttrInfo(const char *relName, const char *attrName, AttrCatEntry *outAttr){
    if (!relName || !attrName) return CAT_EARGS;
    //We arbitrarilly allocate 5 positions only since its neither 
    //logical nor possible that a relation has many more attributes
    AttrCatEntry* relAttrs = malloc(5*sizeof(AttrCatEntry));
    if (!relAttrs) return CAT_ENOMEM;
    int attrCount;
    GetTableSchema(relName, relAttrs, attrCount);
    for (int i = 0; i < attrCount; i++){
        if (strcmp(relAttrs[i]->attrName, attrName) == 0){
            *outAttr = relAttrs[i];
            free(relAttrs);
            return CAT_EXISTS;
        }
    }
    free(relAttrs);
    return CAT_NOTFOUND;
}

//This is the final function to be implemented after RegisterTable and RegisterIndex
//During catalog creation we put a counter of entries at the start of each block for
//each catalog 
CAT_ErrorCode CAT_init(const char* dbdir) {
    //construct catalog directory
    char catdir[256];
    snprintf(catdir, sizeof(catdir), "%s/catalogs", dbdir);
    mkdir(catdir, 0755);
    char catnames[3][256];
    for (int i = 0; i < 3; i++){
        snprintf(catnames[i], sizeof(catnames[i]), "%s/%s", catdir, CatFileNames[i]);
    }
    //Need to construct 3 catalog files
    //Check the same way we did for isam using CreateFile 
    //If the files already exist.
    for (int i = 0; i < 3; i++){
        //if it did the file exists and we just open it right after
        //if it succeeded it created the file we will now attempt to open 
        //Check though if it failed for a random unrelated reason 
        if (BF_CreateFile(catnames[i]) != BF_OK) {
            if (access(catnames[i], F_OK) != 0) {
                return CAT_ERROR;
            }
        }
        if(CALL_BF(BF_OpenFile(catnames[i], &catfiledesc[i])) != BF_OK) {
            return CAT_ERROR;
        }
    }
    //Now we need to registr tables and bootstrap the catalog 
    return CAT_OK;
}  