CC = gcc
CFLAGS = -O3 -Wall -Wextra -fopenmp
LDFLAGS = -lm
TARGET = sparse

all: $(TARGET)

$(TARGET): sparse.c
	$(CC) $(CFLAGS) -o $(TARGET) sparse.c $(LDFLAGS)

clean:
	rm -f $(TARGET) results.csv *.png

.PHONY: all clean