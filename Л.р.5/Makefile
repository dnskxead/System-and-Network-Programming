# Збірка трьох модулів (MinGW-w64, POSIX-потоки для std::thread): make
CXX      = x86_64-w64-mingw32-g++-posix
CXXFLAGS = -O2 -Wall -Wextra -Wno-cast-function-type -std=c++14 -static-libgcc -static-libstdc++
BIN      = bin

all: $(BIN)/Interface.dll $(BIN)/Compute.dll $(BIN)/MainApp.exe

$(BIN):
	mkdir -p $(BIN)

# Interface.dll + бібліотека імпорту libInterface.dll.a (для статичного підключення)
$(BIN)/Interface.dll: Interface/Interface.cpp Interface/Interface.h | $(BIN)
	$(CXX) $(CXXFLAGS) -shared -o $@ Interface/Interface.cpp -Wl,--out-implib,$(BIN)/libInterface.dll.a -static -lwinpthread

# Compute.dll використовує Interface.dll (журнал) через бібліотеку імпорту
$(BIN)/Compute.dll: Compute/Compute.cpp Interface/Interface.h $(BIN)/Interface.dll
	$(CXX) $(CXXFLAGS) -shared -o $@ Compute/Compute.cpp $(BIN)/libInterface.dll.a -static -lwinpthread

# MainApp.exe: статичний імпорт Interface.dll; Compute.dll завантажується в коді через LoadLibraryW
$(BIN)/MainApp.exe: MainApp/MainApp.cpp Interface/Interface.h $(BIN)/Interface.dll
	$(CXX) $(CXXFLAGS) -o $@ MainApp/MainApp.cpp $(BIN)/libInterface.dll.a -lpsapi -static -lwinpthread

clean:
	rm -rf $(BIN)
