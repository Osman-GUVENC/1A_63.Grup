CC = gcc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wpedantic
SRC := $(wildcard src/*.c src/common/*.c)
HEADERS := $(wildcard src/*.h src/common/*.h)
PYTHON ?= python3

ifeq ($(OS),Windows_NT)
    EXE := sistem.exe
    LDLIBS += -lwinmm
    CLEAN := cmd /C del /Q sistem.exe
else
    EXE := sistem
    CPPFLAGS += -D_POSIX_C_SOURCE=200809L
    LDLIBS += -pthread
    CLEAN := rm -f sistem
endif

.PHONY: all clean test experiments
all: $(EXE)

$(EXE): $(SRC) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SRC) -o $@ $(LDLIBS)

test: $(EXE)
	$(PYTHON) tests/check.py

experiments: $(EXE)
	$(PYTHON) tests/experiments.py

clean:
	$(CLEAN)
