CC = gcc
CFLAGS = -O3 -Wall -Wextra -fopenmp
TARGET = merge

all: $(TARGET)

$(TARGET): merge.c
	$(CC) $(CFLAGS) -o $(TARGET) merge.c

clean:
	rm -f $(TARGET)

.PHONY: all clean