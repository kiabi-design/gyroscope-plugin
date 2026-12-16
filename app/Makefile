# App Makefile - builds gyro_config homebrew ELF/PRX
#
# Prerequisites (same as plugin):
#   OO_PS4_TOOLCHAIN  - path to illusion0001/PS4Toolchain release
#   GOLDHEN_SDK       - path to GoldHEN_Plugins_SDK
#
# Build: make
# Output: build/app/gyro_config.elf -> build/app/gyro_config.prx (homebrew)

DEBUG_FLAGS := -D__FINAL__=1
BUILD_TYPE  := _final

ifeq ($(DEBUG),1)
    DEBUG_FLAGS := -D__FINAL__=0
    BUILD_TYPE  := _debug
endif

TOOLCHAIN  := $(OO_PS4_TOOLCHAIN)
GH_SDK     := $(GOLDHEN_SDK)

ifneq ($(MAKECMDGOALS),clean)
ifeq ($(TOOLCHAIN),)
$(error OO_PS4_TOOLCHAIN is not set. Clone illusion0001/PS4Toolchain and export OO_PS4_TOOLCHAIN=/path/to/it)
endif
ifeq ($(GH_SDK),)
$(error GOLDHEN_SDK is not set. Clone GoldHEN/GoldHEN_Plugins_SDK and export GOLDHEN_SDK=/path/to/it)
endif
endif

OUTPUT_ELF  := gyro_config
BUILD_DIR   := build
APP_DIR     := $(BUILD_DIR)/app$(BUILD_TYPE)
ELF_DIR     := $(BUILD_DIR)/elf$(BUILD_TYPE)
OBJ_DIR     := $(BUILD_DIR)/obj$(BUILD_TYPE)

TARGET_ELF  := $(ELF_DIR)/$(OUTPUT_ELF).elf
TARGET_PRX  := $(APP_DIR)/$(OUTPUT_ELF).prx

SRC_DIR     := source
INC_DIR     := include
SHADER_DIR  := shaders

# Libraries: GNMX, Pad, Sysmodule, Kernel, VideoOut, Libc
LIBS := -lSceLibcInternal -lSceGnmDriver -lScePad -lSceSysmodule -lSceVideoOut -lkernel

EXTRAFLAGS := $(DEBUG_FLAGS) -D__USE_PRINTF__ -DPLUGIN_PLATFORM_PS4 -O2 -Wall -fcolor-diagnostics

# C++ sources (app uses C++ GNM/GNMX API)
CPPFILES := $(wildcard $(SRC_DIR)/*.c)
OBJS     := $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(CPPFILES))

# Shader compilation (psslc produces .o files)
SHADER_SRCS := $(wildcard $(SHADER_DIR)/*.pssl)
SHADER_OBJS := $(patsubst $(SHADER_DIR)/%.pssl,$(OBJ_DIR)/%.o,$(SHADER_SRCS))

ALL_OBJS := $(OBJS) $(SHADER_OBJS)

# C++ flags - GNM/GNMX is C++ only
CXXFLAGS := $(EXTRAFLAGS) --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -c \
            -std=c++17 -fno-exceptions -fno-rtti \
            -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include \
            -I$(GH_SDK)/include -I$(INC_DIR) -I../shared

LDFLAGS := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x -e _start --eh-frame-hdr \
           -L$(TOOLCHAIN)/lib -L$(GH_SDK) $(LIBS)

UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Linux)
    CXX  := clang++
    LD   := ld.lld
    CDIR := linux
    CREATE_FSELF_BIN := create-fself
    PSSL_COMPILER := psslc
endif
ifeq ($(UNAME_S),Darwin)
    LLVM_PREFIX := $(shell brew --prefix llvm 2>/dev/null)
    ifeq ($(LLVM_PREFIX),)
        ifneq ($(wildcard /opt/homebrew/opt/llvm/bin/clang++),)
            LLVM_PREFIX := /opt/homebrew/opt/llvm
        else
            LLVM_PREFIX := /usr/local/opt/llvm
        endif
    endif
    LLD_PREFIX := $(shell brew --prefix lld 2>/dev/null)
    ifeq ($(LLD_PREFIX),)
        ifneq ($(wildcard /opt/homebrew/opt/lld/bin/ld.lld),)
            LLD_PREFIX := /opt/homebrew/opt/lld
        else
            LLD_PREFIX := /usr/local/opt/lld
        endif
    endif
    CXX  := $(LLVM_PREFIX)/bin/clang++
    LD   := $(LLD_PREFIX)/bin/ld.lld
    CDIR := macos
    CREATE_FSELF_BIN := create-fself-macos
    PSSL_COMPILER := $(TOOLCHAIN)/bin/$(CDIR)/psslc
endif

.PHONY: all clean dirs shaders

all: dirs shaders $(TARGET_PRX)

dirs:
	@mkdir -p $(OBJ_DIR) $(ELF_DIR) $(APP_DIR)

# Compile C++ sources
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	$(CXX) $(CXXFLAGS) -o $@ $<

# Compile PSSL shaders to object files
$(OBJ_DIR)/%.o: $(SHADER_DIR)/%.pssl
	@mkdir -p $(dir $@)
	$(PSSL_COMPILER) -o $@ $<

# Link ELF
$(TARGET_ELF): $(ALL_OBJS) $(GH_SDK)/build/crt0.o
	$(LD) $(GH_SDK)/build/crt0.o $(ALL_OBJS) -o $@ $(LDFLAGS)

# Package as homebrew PRX (fself with homebrew paid)
$(TARGET_PRX): $(TARGET_ELF)
	$(TOOLCHAIN)/bin/$(CDIR)/$(CREATE_FSELF_BIN) -in=$< -out=$<.oelf --lib=$@ --paid 0x3800000000000011

# Also create param.sfo for homebrew launcher
$(APP_DIR)/param.sfo:
	@mkdir -p $(APP_DIR)/sce_sys
	@echo "Creating param.sfo..."
	@# Would use orbis-pub-sfo or similar tool
	@echo "TITLE_ID=GYROCONF0" > $(APP_DIR)/sce_sys/param.sfo
	@echo "TITLE=Gyro Aim Config" >> $(APP_DIR)/sce_sys/param.sfo
	@echo "VERSION=01.00" >> $(APP_DIR)/sce_sys/param.sfo

clean:
	rm -rf $(BUILD_DIR)