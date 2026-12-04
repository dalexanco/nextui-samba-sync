# Host tests of the pure layout and pixel maths of the UI framework, copied
# with it from nextui-music-player (test.h and the four tests). They compile
# the real sources with the host compiler, as C++17 like the pak; SDL is
# needed for its types only (SDL_Rect, SDL_Color), no SDL library is linked.
#
# Run from the repo root:  make -C test        (build + run)
#                          make -C test clean

CXX      ?= c++
CXXFLAGS ?= -std=c++17 -O0 -g -Wall -Wextra -fno-exceptions -fno-rtti
INC       = -I../src $(shell pkg-config --cflags sdl2)
SRC       = ../src
BIN       = bin

TESTS = $(BIN)/test_detail_panel_layout $(BIN)/test_options_panel_layout \
        $(BIN)/test_rounded_rect $(BIN)/test_source_gradient

.PHONY: all run clean

all: run

$(BIN):
	mkdir -p $(BIN)

$(BIN)/test_detail_panel_layout: test_detail_panel_layout.cpp $(SRC)/ui/view/detail_panel_layout.cpp \
                                 $(SRC)/ui/view/source_gradient.cpp test.h | $(BIN)
	$(CXX) $(CXXFLAGS) $(INC) -o $@ test_detail_panel_layout.cpp $(SRC)/ui/view/detail_panel_layout.cpp \
	  $(SRC)/ui/view/source_gradient.cpp

$(BIN)/test_options_panel_layout: test_options_panel_layout.cpp $(SRC)/ui/view/options_panel_layout.cpp test.h | $(BIN)
	$(CXX) $(CXXFLAGS) $(INC) -o $@ test_options_panel_layout.cpp $(SRC)/ui/view/options_panel_layout.cpp

$(BIN)/test_rounded_rect: test_rounded_rect.cpp $(SRC)/ui/view/rounded_rect.cpp test.h | $(BIN)
	$(CXX) $(CXXFLAGS) $(INC) -o $@ test_rounded_rect.cpp $(SRC)/ui/view/rounded_rect.cpp

$(BIN)/test_source_gradient: test_source_gradient.cpp $(SRC)/ui/view/source_gradient.cpp test.h | $(BIN)
	$(CXX) $(CXXFLAGS) $(INC) -o $@ test_source_gradient.cpp $(SRC)/ui/view/source_gradient.cpp

run: $(TESTS)
	@set -e; for t in $(TESTS); do echo "== $$t"; ./$$t; done

clean:
	rm -rf $(BIN)
