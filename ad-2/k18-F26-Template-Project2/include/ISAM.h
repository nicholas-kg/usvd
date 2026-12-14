#ifndef ISAM_H
#define ISAM_H

#include "record.h"

#define ISAM_BUFFERS_FOR_SORTING 50 //This can be any number in range [3,200]

#define EQUAL 1
#define LESS_THAN 2
#define GREATER_THAN 3

typedef enum{ 
    ISAM_OK, 
    ISAM_ERROR,
    ISAM_EOVAL, 
    ISAM_EOF,
    ISAM_EOPEN,//File is already open
    ISAM_ENOFILE,//File doesn't exist
    ISAM_ETYPE,//File open is not isam file 
    ISAM_ENOMEM//memory allocation failed
} ISAM_ErrorCode ;

typedef struct{
    char fileName[256];
    char filetype[32];
    char attr[10];
    int attrlen;
    int entries_per_block;
    int entries;
    int datablocks;

    int Sorted; //Logical variable 

    int indexblocks;// # of Second level isam blocks
    int firstindexblock;//Id of first second level isam block
    int lastBlockID;
    
    int activeScan;
    int lastOp;
    char lastValue[32];
    int currBlockID;
    int currEntryIdx;

} ISAM_info;

typedef struct{
    int filedesc;
    int entries;
    int blocks;
    char name[256];
} Run;

/*Function prototypes here*/

/*
Η συνάρτηση ISAM_CreateIndex χρησιμοποιείται για τη δημιουργία και κατάλληλη
αρχικοποίηση ενός άδειου αρχείου δεικτοδότησης με όνομα fileName-attrName.isam.
Το όνομα του αρχείου-ευρετηρίου δημιουργείται από την σύνθεση του ονόματος του
αρχείου με τα δεδομένα και το όνομα του attribute πάνω στο οποίο θα δημιουργηθεί το
.isam index-file
*/
ISAM_ErrorCode ISAM_CreateIndex(const char *fileName, const char *attrName,const int attrLen);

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

/*
Η συνάρτηση ISAM_InsertEntry χρησιμοποιείται για την εισαγωγή μίας εγγραφής
στο αρχείο δεικτοδότησης. Η εγγραφή προστίθεται στο τέλος του
αρχείου, μετά την τρέχουσα τελευταία καταχώρηση. Αν το ευρετήριο έχει ήδη ταξινομηθεί με την
ISAM_SortAscending (παρουσιάζεται πιο κάτω), η ISAM_InsertEntry δεν εισάγει την
καταχώρηση και επιστρέφει ISAM_ERROR.
*/
ISAM_ErrorCode ISAM_InsertEntry(int IndexFileDesc, void *entryValue, void *entryBlockID);

/*
Αν τα περιεχόμενα του ευρετηρίου με περιγραφέα IndexFileDesc δεν είναι
ταξινομημένα, η συνάρτηση ISAM_SortAscending αναδιατάσσει όλες τις καταχωρήσεις
που διαθέτει το αρχείο σε ανιούσα τάξη ακολουθώντας είτε απλό αριθμητικό η άλφααριθμητικό τρόπο ανάλογα με το attribute που έχει χρησιμοποιηθεί στο ορισμό του
αρχείου. Η διαδικασία αυτή γίνεται μέσω external sorting.
*/
ISAM_ErrorCode ISAM_SortAscending(int IndexFileDesc); 

/*
Η συνάρτηση ISAM_GetNextEntry χρησιμοποιείται για να επιστρέψει το επόμενο
αριθμό μπλοκ στο αρχείο δεδομένων που προσδιορίζεται από κλειδί value σε
συγκερασμό με την operation που παρέχεται. Οι διάφοροι τελεστές που μπορούν να δημιουργηθούν για
να “ρωτήσουμε” το αρχείο δεικτοδότησης είναι οι εξής:
(a) 1 ή EQUAL : το κλεδί του ISAM ειναι ίσο με value,
(b) 2 ή LESS THAN: το κλειδί του ISAM είναι < value,
(c) 3 ή GREATER THAN: το κλειδί του ISAM είναι > value.
*/
ISAM_ErrorCode ISAM_GetNextEntry(int IndexFileDesc,void *value, int operation, int *retBlokID);

/*
Η ISAM_PrintError βοηθά στην εκτύπωση σφαλμάτων που μπορεί να υπάρξουν στις
κλήσεις συναρτήσεων του επιπέδου ISAM στο stderr.
*/
void ISAM_PrintError(char *ErrorString);

/*
Η συνάρτηση αυτή χρησιμοποιείται για να καταστρέψει οποιαδήποτε data-structure έχει
υιοθετηθεί στο άνοιγμα του αρχείου-δεικτοδότησης και δεν χρειάζονται πια.
*/
void ISAM_Close();

#endif