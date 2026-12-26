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
static int openCount = 0;
static int catfiledesc[3];
  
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

    return CAT_OK;
}  