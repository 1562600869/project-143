CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -O2

TARGET = bmp_palette

all: $(TARGET)

$(TARGET): bmp_palette.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f $(TARGET) *.h.gch

.PHONY: all clean
