#ifndef HP_FILE_H
#define HP_FILE_H

#include "record.h"

#define ISAM_BUFFERS_FOR_SORTING 50 //This can be any number in range [3,200]

typedef enum{ 
    ISAM_OK, 
    ISAM_ERROR,
    ISAM_EOVAL, 
    ISAM_EOF,
    ISAM_EOPEN,
    ISAM_ENOFILE
} ISAM_ErrorCode ;

typedef struct{
    char fileName[256];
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

/*
Η συνάρτηση ISAM_CreateIndex χρησιμοποιείται για τη δημιουργία και κατάλληλη
αρχικοποίηση ενός άδειου αρχείου δεικτοδότησης με όνομα fileName-attrName.isam.
Το όνομα του αρχείου-ευρετηρίου δημιουργείται από την σύνθεση του ονόματος του
αρχείου με τα δεδομένα και το όνομα του attribute πάνω στο οποίο θα δημιουργηθεί το
.isam index-file
*/
ISAM_ErrorCode ISAM_CreateIndex(const char *fileName, const chat *attrName,const int attrLen);

/*
Η συνάρτηση ISAM_DestroyIndex διαγράφει από το σύστημα αρχείων την οντότητα
με το όνομα IndexFileName.  Δεν μπορεί να διαγραφεί αρχείο εφόσον υπάρχουν ενεργά
ανοίγματα/λειτουργίες σε αυτό
*/
ISAM_ErrorCode ISAM_DestroyIndex(const char *InexFileName);

/*
Η συνάρτηση ISAM_OpenIndexFile ανοίγει το αρχείο με όνομα IndexFileName και διαβάζει από το πρώτο μπλοκ μετα-πληροφορίες
για το εν λόγω αρχείο. Η συνάρτηση επιστρέφει στην μεταβλητή ΙndexFileDesc τον
αναγνωριστικό αριθμό ανοίγματος αρχείου, όπως αυτός επιστράφηκε από το επίπεδο
διαχείρισης μπλοκ.
*/
ISAM_ErrorCode ISAM_OpenIndexFile(const char *IndexFileName, int *IndexFileDesc);

#endif