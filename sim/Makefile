# Builds the PC preview of the Musy screens.
#   make            build, run checks, render out/*.pbm and out/screens.png
# Needs g++, git and (for the PNG sheet) python3 with Pillow.

U8G2_DIR ?= .deps/u8g2
SRC = ../firmware/src
CXXFLAGS = -std=gnu++17 -O1 -Wall -Wextra -Wno-unused-parameter -I$(U8G2_DIR)/cppsrc -I$(U8G2_DIR)/csrc -I$(SRC)
CFLAGS = -O1 -I$(U8G2_DIR)/csrc

APP_SRC = $(SRC)/app.cpp $(SRC)/model.cpp $(SRC)/keys.cpp $(SRC)/ui.cpp $(SRC)/arrows.cpp

all: run

$(U8G2_DIR):
	git clone --depth 1 https://github.com/olikraus/u8g2.git $(U8G2_DIR)

build/libu8g2.a: | $(U8G2_DIR)
	mkdir -p build/u8g2
	cd build/u8g2 && $(CC) $(CFLAGS:-I%=-I../../%) -c ../../$(U8G2_DIR)/csrc/*.c
	ar rcs $@ build/u8g2/*.o

build/sim: sim.cpp $(APP_SRC) build/libu8g2.a
	$(CXX) $(CXXFLAGS) -o $@ sim.cpp $(APP_SRC) $(U8G2_DIR)/cppsrc/U8g2lib.cpp $(U8G2_DIR)/cppsrc/U8x8lib.cpp build/libu8g2.a -lm

run: build/sim
	mkdir -p out
	./build/sim
	-python3 sheet.py out out/screens.png

clean:
	rm -rf build out

.PHONY: all run clean
