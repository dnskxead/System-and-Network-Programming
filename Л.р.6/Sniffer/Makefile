# Збірка сніфера під Windows x64 (MinGW-w64): make
CC      = x86_64-w64-mingw32-gcc
CFLAGS  = -O2 -Wall -Wextra -std=gnu99 -static
SRC     = main.c utils.c proto.c netutil.c capture.c
OUT     = ../bin/Sniffer.exe

all: $(OUT)

$(OUT): $(SRC) $(wildcard *.h)
	mkdir -p ../bin
	$(CC) $(CFLAGS) -o $@ $(SRC) -lws2_32 -liphlpapi

clean:
	rm -f $(OUT)
