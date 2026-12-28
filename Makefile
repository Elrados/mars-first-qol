# Builds version.dll with MinGW-w64. "make DEBUG=1" adds the local test server.
CXX := x86_64-w64-mingw32-g++
VERSION := $(shell cat VERSION)
ifdef DEBUG
OUT := build-debug
OPT := -O1 -DDEBUG_SERVER
LIBS := -lws2_32
else
OUT := build
OPT := -O2
endif
FLAGS := -std=c++17 $(OPT) -DMOD_VERSION='"$(VERSION)"' -Wall -Wno-cast-function-type \
	-fno-exceptions -fno-rtti -fasynchronous-unwind-tables -fno-strict-aliasing
OBJECTS := $(patsubst src/%.cpp,$(OUT)/%.o,$(wildcard src/*.cpp))

$(OUT)/version.dll: $(OBJECTS) src/version.def
	$(CXX) -shared -static -s -o $@ $^ $(LIBS)

$(OUT)/%.o: src/%.cpp VERSION Makefile
	@mkdir -p $(OUT)
	$(CXX) $(FLAGS) -MMD -c -o $@ $<

clean:
	rm -rf build build-debug

.PHONY: clean
-include $(OBJECTS:.o=.d)
