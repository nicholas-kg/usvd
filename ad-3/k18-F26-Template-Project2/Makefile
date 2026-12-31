# ---------------------------------------------------------------------------
# Όλα τα paths είναι σχετικά με τη ρίζα του project.
#   make         -> μεταγλώττιση των object files του ISAM (χωρίς main)
#   make bf      -> μόνο το ./bin/bf_main
#   make test    -> δημιουργία εκτελέσιμου ./bin/myisam (αν έχεις main στο driver.c)
#   make clean   -> διαγραφή εκτελέσιμων, object files και αρχείων βάσης
# ---------------------------------------------------------------------------

# Κατάλογοι του project
SRC_DIR := src
INC_DIR := include
EX_DIR  := examples
LIB_DIR := lib
OBJ_DIR := build
BIN_DIR := bin
DB_DIR  := DBs

# Σημαίες μεταγλώττισης
CC      := gcc
CFLAGS  := -Wall -g -I$(INC_DIR)
LDFLAGS := -L$(LIB_DIR) -Wl,-rpath,$(LIB_DIR)
LDLIBS  := -lbf -lm

# Εκτελέσιμα
BF_TARGET     := $(BIN_DIR)/bf_main
MYISAM_TARGET := $(BIN_DIR)/myisam
TARGETS       := $(BF_TARGET) $(MYISAM_TARGET)

# Object files
COMMON_OBJS := $(OBJ_DIR)/record.o $(OBJ_DIR)/block_records.o $(OBJ_DIR)/hp_file.o
ISAM_OBJS := $(COMMON_OBJS) $(OBJ_DIR)/ISAM.o
CAT_OBJS  := $(COMMON_OBJS) $(OBJ_DIR)/catalog.o
TEST_OBJS := $(COMMON_OBJS) $(OBJ_DIR)/ISAM.o \
             $(OBJ_DIR)/catalog.o $(OBJ_DIR)/driver.o
BF_OBJS     := $(OBJ_DIR)/record.o $(OBJ_DIR)/block_records.o $(OBJ_DIR)/bf_main.o

# Κάθε object ξαναμεταγλωττίζεται όταν αλλάξει οποιοδήποτε header
HEADERS := $(wildcard $(INC_DIR)/*.h)

.PHONY: all catalog isam bf test clean

# Default: ελέγχει ότι όλα τα .c (μαζί με το ISAM.c) κάνουν compile χωρίς σφάλματα
all: isam catalog

catalog: $(CAT_OBJS)

isam: $(ISAM_OBJS)

bf: $(BF_TARGET)

test: $(MYISAM_TARGET)

# Σύνδεση

$(BF_TARGET): $(BF_OBJS) | $(BIN_DIR) $(DB_DIR)
	@echo "Linking bf_main ..."
	$(CC) $^ $(LDFLAGS) $(LDLIBS) -o $@

$(MYISAM_TARGET): $(TEST_OBJS) | $(BIN_DIR) $(DB_DIR)
	@echo "Linking myisam ..."
	$(CC) $^ $(LDFLAGS) $(LDLIBS) -o $@

# Μεταγλώττιση

# Πηγαία αρχεία της υλοποίησης
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c $(HEADERS) | $(OBJ_DIR)
	@echo "Compiling $< ..."
	$(CC) $(CFLAGS) -c $< -o $@

# Πρόγραμμα παραδείγματος / test
$(OBJ_DIR)/%.o: $(EX_DIR)/%.c $(HEADERS) | $(OBJ_DIR)
	@echo "Compiling $< ..."
	$(CC) $(CFLAGS) -c $< -o $@

# Κατάλογοι εξόδου
$(BIN_DIR) $(OBJ_DIR) $(DB_DIR):
	mkdir -p $@

# Καθαρισμός
clean:
	@echo "Removing executables, object files and database files ..."
	rm -f $(TARGETS)
	rm -f $(OBJ_DIR)/*.o
	rm -f $(DB_DIR)/*.db $(DB_DIR)/*.isam *.isam