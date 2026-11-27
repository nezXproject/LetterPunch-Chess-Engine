# LetterPunch V1 "Pocker" - build file (Linux / macOS / Windows via MinGW or MSYS2)
#   make                  -> fastest build for THIS computer (-march=native)
#   make ARCH=x86-64-v3   -> portable build for any CPU from ~2013 (AVX2/BMI2)
#   make ARCH=x86-64-v2   -> portable build for older CPUs
CXX      ?= g++
ARCH     ?= native
CXXFLAGS ?= -std=c++17 -O3 -march=$(ARCH) -flto -fno-plt -DNDEBUG -pthread
ifeq ($(OS),Windows_NT)
  EXE = LetterPunch.exe
  LDFLAGS += -static
else
  EXE = LetterPunch
endif

all: $(EXE)
$(EXE): letterpunch.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ letterpunch.cpp
bench: $(EXE)
	./$(EXE) bench 13
clean:
	rm -f LetterPunch LetterPunch.exe
.PHONY: all bench clean
