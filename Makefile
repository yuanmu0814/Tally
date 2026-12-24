CXX = g++
CXXFLAGS = -std=c++20 -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DNOMINMAX -DWIN32_LEAN_AND_MEAN -Wall -Wextra -Wpedantic -Isrc
LDLIBS = -static -Lbuild -lwinsqlite3 -ld2d1 -ldwrite -lwindowscodecs -lole32 -luuid -liphlpapi -lws2_32 -ldwmapi -lwtsapi32 -lcomctl32 -lcomdlg32 -lshell32 -ladvapi32 -lgdi32 -luser32
HEADERS = $(wildcard src/*.hpp) src/resources.h
LDLIBS += -lversion -ltaskschd -loleaut32
WINDRES = windres
PROGRAM ?= dist/Tally.exe
.PHONY: all test preview
all: $(PROGRAM)

build dist:
	mkdir $@

build/libwinsqlite3.a: src/winsqlite3.def | build
	dlltool --def $< --output-lib $@

build/app.ico: tools/icon.cpp | build
	$(CXX) -std=c++20 -O2 -static $< -o build/icon.exe
	build/icon.exe

build/app.res: src/app.rc src/resources.h src/app.manifest build/app.ico assets/regions.bin assets/world.bin LICENSE licenses/COPYING.MinGW-w64-runtime.txt THIRD_PARTY_NOTICES.md
	$(WINDRES) -c 65001 -I . src/app.rc -O coff -o $@

$(PROGRAM): src/main.cpp $(HEADERS) build/app.res build/libwinsqlite3.a | dist
	$(CXX) $(CXXFLAGS) -O2 -municode -mwindows -s src/main.cpp build/app.res -o $@ $(LDLIBS)

build/check.exe: tests/check.cpp $(HEADERS) build/app.res build/libwinsqlite3.a | build
	$(CXX) $(CXXFLAGS) -O0 tests/check.cpp build/app.res -o $@ $(LDLIBS)

test: build/check.exe
	build/check.exe

preview: build/check.exe
	build/check.exe --preview

build/window.exe: tests/window.cpp $(HEADERS) build/app.res build/libwinsqlite3.a | build
	$(CXX) $(CXXFLAGS) -O0 tests/window.cpp build/app.res -o $@ $(LDLIBS)
