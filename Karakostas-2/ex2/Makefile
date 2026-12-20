CC = gcc
CFLAGS = -Wall -O2 -fopenmp
LDFLAGS = -lm
TARGET = sparse
SRC = sparse.c

.PHONY: all clean

all: $(TARGET)

$(TARGET) : $(SRC)
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET) $(LDFLAGS)
clean:
	rm -f $(TARGET)