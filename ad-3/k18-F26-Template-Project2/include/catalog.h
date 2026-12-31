#ifndef catalog_h
#define catalog_h 

#include "record.h"

typedef enum {
    CAT_OK, 
    CAT_ERROR, 
    CAT_NOTFOUND, 
    CAT_EXISTS,
    CAT_ENOMEM,
    CAT_EARGS//Wrong or invalid arguments
} CAT_ErrorCode;

typedef struct {
    char relName[20]; 
    char fileName[20]; 
    int recordSize;
    int recordCount; 
    int blockCount;
    int isOrdered; 
    char orderedAttr[20];//if isOrdered = 1
    int indexCount;
} RelCatEntry;

typedef enum { 
    TYPE_INT = 0, 
    TYPE_CHAR = 1, 
    TYPE_FLOAT = 2 
} AttrType;

typedef struct {
    char relName[20]; 
    char attrName[20]; 
    AttrType attrType; 
    int attrLen; 
    int attrPos; 
    int HasISAM; //boolean flag 
} AttrCatEntry;

typedef struct {
    char indexFileName[256]; 
    char relName[20]; 
    char attrName[10]; 
    AttrType attrType;
    int attrLen; 
    int isSorted; 
    int blockCount; 
}IdxCatEntry;

#endif