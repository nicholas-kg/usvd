CC = gcc
CFLAGS = -Wall -O2 -fopenmp
TARGET = matrix_pow
SRC = matrix_pow.c

.PHONY: all clean

all: $(TARGET)

$(TARGET) : $(SRC)
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET)
clean:
	rm -f $(TARGET)