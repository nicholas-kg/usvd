#ifndef HP_FILE_H
#define HP_FILE_H

#include "record.h"

#define ISAM_BUFFERS_FOR_SORTING 50 //This can be any number in range [3,200]

typedef enum{ 
    ISAM_OK, 
    ISAM_ERROR,
    ISAM_EOVAL, 
    ISAM_EOF
} ISAM_ErrorCode ;

typedef struct{
    char filename[256];
    char filetype[32];
    char attr[10];
    int attrlen;
    int entries_per_block;
    int entries;
    int datablocks;

    int Sorted //Logical variable 

    int indexblocks;// # of Second level isam blocks
    int firstindexblock;//Id of first second level isam block
    //Would need metadata for iterator too
    //Do it as you write iterator
} ISAM_info;

/*Put function prototypes here*/

#endif