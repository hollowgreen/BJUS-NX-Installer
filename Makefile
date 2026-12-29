DEVKITPRO ?= /opt/devkitpro
DEVKITA64 ?= $(DEVKITPRO)/devkitA64
PORTLIBS := $(DEVKITPRO)/portlibs/switch
LIBNX := $(DEVKITPRO)/libnx
CXX := $(DEVKITA64)/bin/aarch64-none-elf-g++
CXXFLAGS := -std=gnu++17 -O2 -Wall -Wextra -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE -ffunction-sections -fdata-sections -D__SWITCH__ -I$(LIBNX)/include -I$(PORTLIBS)/include
LDFLAGS := -specs=$(LIBNX)/switch.specs -g -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE -Wl,--gc-sections -L$(LIBNX)/lib -L$(PORTLIBS)/lib
LIBS := -lcurl -lmbedtls -lmbedx509 -lmbedcrypto -lsodium -ljansson -lz -lnx
all: out/BJUS.nro
out/BJUS.elf: src/main.cpp src/core.cpp src/core.hpp src/installer.cpp src/installer.hpp src/progress.hpp src/ui.cpp src/ui.hpp src/font_data.hpp
	mkdir -p out
	$(CXX) $(CXXFLAGS) src/main.cpp src/core.cpp src/installer.cpp src/ui.cpp $(LDFLAGS) $(LIBS) -o $@
out/BJUS.nacp: Makefile
	mkdir -p out
	nacptool --create "BJUS NX - Instalador" "Comunidade / Ikemen NX" 0.1.3 $@
out/BJUS.nro: out/BJUS.elf out/BJUS.nacp assets/icon.jpg
	elf2nro out/BJUS.elf $@ --icon=assets/icon.jpg --nacp=out/BJUS.nacp
