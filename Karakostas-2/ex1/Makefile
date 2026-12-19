CC = gcc
CFLAGS = -Wall -O2 -fopenmp
LDFLAGS = -lm
TARGETS = matrix_pow trig_pow
SRC = matrix_pow.c trig_pow.c

.PHONY: all run plot clean

all: $(TARGETS)

matrix_pow: matrix_pow.c
	$(CC) $(CFLAGS) matrix_pow.c -o matrix_pow $(LDFLAGS)
trig_pow: trig_pow.c
	$(CC) $(CFLAGS) trig_pow.c -o trig_pow $(LDFLAGS)

clean:
	rm -f $(TARGETS) *.png *.csv && rm -rf graphs