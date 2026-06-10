CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -pedantic
SRC = src/bmp_palette.c
BIN = bmp_palette

all: $(BIN)

$(BIN): $(SRC)
	$(CC) $(CFLAGS) -o $@ $<

test: $(BIN) src/gen_test_bmp.c
	$(CC) $(CFLAGS) -o gen_test_bmp src/gen_test_bmp.c
	./gen_test_bmp test_4colors.bmp
	./$(BIN) test_4colors.bmp test_output.h
	@echo ""
	@echo "=== Generated header file ==="
	@cat test_output.h

clean:
	rm -f $(BIN) gen_test_bmp test_4colors.bmp test_output.h

.PHONY: all test clean
