# JoyRomName (조이런처 보조 프로그램): 리눅스 joyromname, 윈도우 JoyRomName.exe (mingw 교차 빌드)
CXXFLAGS = -O2 -std=c++17 -Wall
all: joyromname JoyRomName.exe
joyromname: joyromname.cpp
	g++ $(CXXFLAGS) -static-libstdc++ -static-libgcc -o $@ $<
JoyRomName.exe: joyromname.cpp
	x86_64-w64-mingw32-g++ $(CXXFLAGS) -municode -static -s -o $@ $<
clean:
	rm -f joyromname JoyRomName.exe
