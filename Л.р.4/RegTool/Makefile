# Збірка RegTool під Windows x64 (MinGW-w64): make
CXX      = x86_64-w64-mingw32-g++
CXXFLAGS = -O2 -Wall -Wextra -Wno-cast-function-type -std=c++11 -static -static-libgcc -static-libstdc++
SRC      = main.cpp utils.cpp RegUtil.cpp Startup.cpp TaskCache.cpp RegExport.cpp RegDemo.cpp
OUT      = ../bin/RegTool.exe

all: $(OUT)

$(OUT): $(SRC) $(wildcard *.h)
	mkdir -p ../bin
	$(CXX) $(CXXFLAGS) -o $@ $(SRC) -ladvapi32 -lshlwapi -lshell32

clean:
	rm -f $(OUT)
