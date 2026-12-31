#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "bf.h"
#include "block_records.h"
#include "hp_file.h"
#include "record.h"
#include "ISAM.h"
#include "catalog.h"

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

#define REL "relations.tabl"  
#define ATTR "rel-attribute.tabl"  
#define IDX "indx.tabl"  

//For tracking open catalog files
//0->relations.tabl
//1->relName-attribute.tabl
//2->indx.tabl
static int catfiledesc[3] = {-1,-1,-1};
  

//Helpers presented bellow and used to insert and delete entries in the catalog files 
//Works for all 3 catalogs
CAT_ErrorCode CAT_AppendEntry(int fileDesc, const void* entry, int size){
    int blocks;
    CALL_BF(BF_GetBlockCounter(fileDesc, &blocks));
    int cap = (BF_BLOCK_SIZE - sizeof(int)) / size;
    BF_Block* block;
    BF_Block_Init(&block);
    int entries = 0;
    int need_new = 0;//Boolean flag to determine whether new block is needed
    //Checks for block capacity 
    if (blocks == 0) need_new = 1;
    else if (BF_GetBlock(fileDesc, blocks-1, block) != BF_OK) {
        BF_Block_Destroy(&block);
        return CAT_ERROR;
    }
    char* data = BF_Block_GetData(block);
    memcpy(&entries, data, sizeof(int));
    if (entries == cap) need_new = 1;
    //Last block is full or no blocks exist yet
    if (need_new){
        BF_UnpinBlock(block);
        BF_Block_Destroy(&block);
        BF_Block_Init(&block);
        if (BF_AllocateBlock(fileDesc, block) != BF_OK) {
            BF_Block_Destroy(&block);
            return CAT_ERROR;
        }
        data = BF_Block_GetData(block);
        memset(data, 0, BF_BLOCK_SIZE);
        entries = 0;
    }

    //Finally copy and cleanup
    memcpy(data + sizeof(int) + entries * size, entry, size);
    entries++;
    memcpy(data, &entries, sizeof(int));
    BF_Block_SetDirty(block);
    BF_UnpinBlock(block);
    BF_Block_Destroy(&block);
    return CAT_OK;
}

CAT_ErrorCode CAT_RemoveEntry(int fileDesc, int size, const char* relName){
    int blocks;
    CALL_BF(BF_GetBlockCounter(fileDesc, &blocks))
    //Loop that scans and deletes all targets
    while (1){
        int block_target = -1;
        int index_target = -1;
        //Loop over each block of the catalog
        for (int i = 0; i < blocks; i++){
            BF_Block* block;
            BF_Block_Init(&block);
            CALL_BF(BF_GetBlock(fileDesc, i, block));
            char* data = BF_Block_GetData(block);
            int entries;
            memcpy(&entries, data, sizeof(int));
            //Loop over each entry of the current block
            for (int j = 0; j < entries; j++){
                char* pos = data + sizeof(int) + j * size;
                if (strcmp(pos, relName) == 0){
                    block_target = i;
                    index_target = j;
                    break;
                }
            }
            BF_UnpinBlock(block);
            BF_Block_Destroy(&block);
            if (block_target == -1) break;
        }
        //No more matches
        if (block_target == -1)
            return CAT_OK;

        //Find the last occupied entry
        int block_last = -1;
        int index_last = -1;
        for (int i = blocks - 1; i >= 0; i--){
            BF_Block *block;
            BF_Block_Init(&block);
            if (BF_GetBlock(fileDesc, i, block) != BF_OK){
                BF_Block_Destroy(&block);
                return CAT_ERROR;
            }
            char *data = BF_Block_GetData(block);
            int entries;
            memcpy(&entries, data, sizeof(int));
            BF_UnpinBlock(block);
            BF_Block_Destroy(&block);
            if (entries > 0) {
                block_last = i;
                index_last = entries - 1;
                break;
            }
        }
        if (block_last == -1)
            return CAT_ERROR;

        // Load the target block
        BF_Block *target;
        BF_Block_Init(&target);

        if (BF_GetBlock(fileDesc, block_target, target) != BF_OK) {
            BF_Block_Destroy(&target);
            return CAT_ERROR;
        }
        //If target and last entry are in the same block
        if (block_target == block_last) {
            char *data = BF_Block_GetData(target);
            int entries;
            memcpy(&entries, data, sizeof(int));
            if (index_target != index_last){
                char *lastPos = data + sizeof(int) + index_last * size;
                char *targetPos = data + sizeof(int) + index_target * size;
                memcpy(targetPos, lastPos, size);
            }
            entries--;
            memcpy(data, &entries, sizeof(int));
            BF_Block_SetDirty(target);
            BF_UnpinBlock(target);
            BF_Block_Destroy(&target);
        }
        else {
            BF_Block *last;
            BF_Block_Init(&last);
            if (BF_GetBlock(fileDesc, block_last, last) != BF_OK){
                BF_UnpinBlock(target);
                BF_Block_Destroy(&target);
                BF_Block_Destroy(&last);
                return CAT_ERROR;
            }
            char *targetData = BF_Block_GetData(target);
            char *lastData = BF_Block_GetData(last);
            int entries;
            memcpy(&entries, lastData, sizeof(int));
            char *lastPos = lastData + sizeof(int) + index_last * size;
            char *targetPos = targetData + sizeof(int) + index_target * size;
            memcpy(targetPos, lastPos, size);
            entries--;
            memcpy(lastData, &entries, sizeof(int));
            BF_Block_SetDirty(target);
            BF_Block_SetDirty(last);
            BF_UnpinBlock(target);
            BF_UnpinBlock(last);
            BF_Block_Destroy(&target);
            BF_Block_Destroy(&last);
        }
    }
}


CAT_ErrorCode CAT_GetTableInfo(const RelCatEntry *relName, RelCatEntry *outRel){
    if (!relName) return CAT_EARGS;
    if (catfiledesc[0] == -1){
        BF_OpenFile(REL, &catfiledesc[0]);
    }
    int blocks;
    BF_GetBlockCounter(catfiledesc[0], &blocks);
    //Scan all entries in each block 
    for (int i = 0; i < blocks; i++){
        BF_Block* block;
        BF_Block_Init(&block);
        BF_GetBlock(catfiledesc[0], i, block);
        char* data = BF_Block_GetData(block);
        int entries;
        memcpy(&entries, data, sizeof(int));
        for (int j = 0; j < entries; j++){
            char* pos = data+4+j*sizeof(RelCatEntry);//data+counter+index
            RelCatEntry* entry = malloc(sizeof(RelCatEntry));
            if (!entry){
                BF_UnpinBlock(block);
                BF_Block_Destroy(&block);
                return CAT_ENOMEM;
            }
            memcpy(entry, pos, sizeof(RelCatEntry));
            if (strcmp(entry->relName, relName->relName) == 0){
                *outRel = *entry;
                free(entry);
                BF_UnpinBlock(block);
                BF_Block_Destroy(&block);
                return CAT_OK;
            }
            free(entry);
        }
        BF_UnpinBlock(block);
        BF_Block_Destroy(&block);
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
    if (catfiledesc[1] == -1){
        BF_OpenFile(ATTR, &catfiledesc[1]);
    }
    int blocks;
    BF_GetBlockCounter(catfiledesc[1], &blocks);
    for (int i = 0; i < blocks; i++){
        BF_Block* block;
        BF_Block_Init(&block);
        BF_GetBlock(catfiledesc[1], i, block);
        char* data = BF_Block_GetData(block);
        int entries;
        memcpy(&entries, data, sizeof(int));
        for (int j = 0; j < entries; j++){
            char* pos = data+4+j*sizeof(AttrCatEntry);//data+counter+index
            AttrCatEntry* entry = malloc(sizeof(AttrCatEntry));
            if (!entry){
                BF_UnpinBlock(block);
                BF_Block_Destroy(&block);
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
        BF_Block_Destroy(&block);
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
    CAT_GetTableSchema(relName, relAttrs, &attrCount);
    for (int i = 0; i < attrCount; i++){
        if (strcmp(relAttrs[i].attrName, attrName) == 0){
            *outAttr = relAttrs[i];
            free(relAttrs);
            return CAT_OK;
        }
    }
    free(relAttrs);
    return CAT_NOTFOUND;
}

CAT_ErrorCode CAT_RegisterTable(const RelCatEntry* relName, const AttrCatEntry* attrs, int attrCount){
    if (!relName || attrCount == 0 || !attrs) return CAT_EARGS;
    RelCatEntry exists;
    if (CAT_GetTableInfo(relName, &exists) != CAT_NOTFOUND){
        return CAT_EXISTS;
    }
    AttrCatEntry* valid = malloc(attrCount * sizeof(AttrCatEntry));
    if (!valid) return CAT_ENOMEM;
    int recordSize = 0;
    //Validate attributes and calculate record size loop
    for (int i = 0; i < attrCount; i++) {
        valid[i] = attrs[i];
        if (valid[i].attrName[0] == '\0' ||
            strnlen(valid[i].attrName, sizeof(valid[i].attrName)) >= sizeof(valid[i].attrName)) {
            free(valid);
            return CAT_EARGS;
        }
        //Sanity check for attribute names
        for (int j = 0; j < i; j++) {
            if (strcmp(valid[i].attrName,
                       valid[j].attrName) == 0) {
                free(valid);
                return CAT_ERROR;
            }
        }
        strcpy(valid[i].relName, relName->relName);
        valid[i].attrPos = i;
        valid[i].HasISAM = 0;
        /* Validate attribute length */
        switch (valid[i].attrType) {
            case TYPE_INT:
                if (valid[i].attrLen <= 0)
                    valid[i].attrLen = sizeof(int);
                if (valid[i].attrLen != sizeof(int)) {
                    free(valid);
                    return CAT_ERROR;
                }
                break;
            case TYPE_FLOAT:
                if (valid[i].attrLen <= 0)
                    valid[i].attrLen = sizeof(float);

                if (valid[i].attrLen != sizeof(float)) {
                    free(valid);
                    return CAT_ERROR;
                }
                break;
            case TYPE_CHAR:
                if (valid[i].attrLen <= 0) {
                    free(valid);
                    return CAT_ERROR;
                }
                break;
            default:
                free(valid);
                return CAT_ERROR;
        }
        recordSize += valid[i].attrLen;
    }
    RelCatEntry newRel = *relName;
    newRel.recordSize = recordSize;
    newRel.recordCount = 0;
    newRel.blockCount = 0;
    newRel.indexCount = 0;
    //Insert relation into relations.tabl
    CAT_AppendEntry(catfiledesc[0], &newRel, sizeof(RelCatEntry));
    //Insert attributes into relName-attribute.tabl 
    for (int i = 0; i < attrCount; i++) {
        CAT_AppendEntry(catfiledesc[1], &valid[i], sizeof(AttrCatEntry));
    }
    free(valid);
    return CAT_OK;
}

CAT_ErrorCode CAT_DropTable(const char* relName){
    if (!relName) return CAT_EARGS;
    RelCatEntry rel = {0};//Dummy entry to store result and make comparisons
    strcpy(rel.relName, relName);
    if (CAT_GetTableInfo(&rel, &rel) == CAT_NOTFOUND){
        return CAT_NOTFOUND;
    }
    CAT_RemoveEntry(catfiledesc[1], sizeof(AttrCatEntry),relName);
    CAT_RemoveEntry(catfiledesc[0], sizeof(RelCatEntry), relName);
    return CAT_OK;
}