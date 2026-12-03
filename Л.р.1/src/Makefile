# Збірка під Windows x64 (MinGW-w64): make   (або make CC=x86_64-w64-mingw32-gcc на Linux)
CC      = x86_64-w64-mingw32-gcc
CFLAGS  = -O2 -Wall -Wextra -Wno-unused-function -static
OUT     = ../bin

all: $(OUT)/prog1_sorter.exe $(OUT)/prog2_viewer.exe $(OUT)/prog3_generator.exe $(OUT)/prog4_quicksort.exe

$(OUT):
	mkdir -p $(OUT)

$(OUT)/prog2_viewer.exe: prog2_viewer.c mmf_common.h | $(OUT)
	$(CC) $(CFLAGS) -mwindows -o $@ $<

$(OUT)/%.exe: %.c mmf_common.h | $(OUT)
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f $(OUT)/*.exe
