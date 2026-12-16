# App Makefile - builds gyro_config homebrew ELF/PRX/PKG
#
# Prerequisites (same as plugin):
#   OO_PS4_TOOLCHAIN  - path to illusion0001/PS4Toolchain release
#   GOLDHEN_SDK       - path to GoldHEN_Plugins_SDK
#
# Build: make
# Output: build/app/gyro_config.elf -> build/app/gyro_config.prx -> build/pkg/gyro_config.pkg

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
PKG_DIR     := $(BUILD_DIR)/pkg$(BUILD_TYPE)
PKG_STAGE   := $(PKG_DIR)/stage

TARGET_ELF  := $(ELF_DIR)/$(OUTPUT_ELF).elf
TARGET_PRX  := $(APP_DIR)/$(OUTPUT_ELF).prx
TARGET_PKG  := $(PKG_DIR)/$(OUTPUT_ELF).pkg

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
    ORBIS_PUB_PKG := $(TOOLCHAIN)/bin/linux/orbis-pub-pkg
    ORBIS_PUB_SFO := $(TOOLCHAIN)/bin/linux/orbis-pub-sfo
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
    ORBIS_PUB_PKG := $(TOOLCHAIN)/bin/macos/orbis-pub-pkg
    ORBIS_PUB_SFO := $(TOOLCHAIN)/bin/macos/orbis-pub-sfo
endif

.PHONY: all clean dirs shaders pkg

all: dirs shaders $(TARGET_PRX) pkg

dirs:
	@mkdir -p $(OBJ_DIR) $(ELF_DIR) $(APP_DIR) $(PKG_STAGE)/sce_sys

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

# Create param.sfo using orbis-pub-sfo
$(PKG_STAGE)/sce_sys/param.sfo: $(TARGET_PRX)
	@mkdir -p $(PKG_STAGE)/sce_sys
	@echo "Creating param.sfo..."
	@$(ORBIS_PUB_SFO) -t "Gyro Aim Config" -i GYROCONF0 -v 01.00 -c hg -o $@ 2>/dev/null || \
	( \
	    echo "TITLE_ID=GYROCONF0" > $@; \
	    echo "TITLE=Gyro Aim Config" >> $@; \
	    echo "VERSION=01.00" >> $@; \
	    echo "CATEGORY=hg" >> $@; \
	    echo "CONTENT_ID=GYROCONF0_00_0000000000000000" >> $@; \
	)

# Create placeholder icon0.png (512x512) if not exists
$(PKG_STAGE)/sce_sys/icon0.png:
	@mkdir -p $(PKG_STAGE)/sce_sys
	@if [ ! -f $@ ]; then \
	    echo "Creating placeholder icon0.png..."; \
	    $(TOOLCHAIN)/bin/$(CDIR)/create-icon0 $@ 2>/dev/null || \
	    python3 -c "
from PIL import Image, ImageDraw, ImageFont
img = Image.new('RGBA', (512, 512), (0x1a, 0x1a, 0x2e, 255))
draw = ImageDraw.Draw(img)
# Draw gyro-like icon
draw.ellipse([128, 128, 384, 384], outline=(0x00, 0xd4, 0xff, 255), width=8)
draw.ellipse([160, 160, 352, 352], outline=(0x00, 0xd4, 0xff, 180), width=4)
draw.line([256, 160, 256, 220], fill=(0x00, 0xd4, 0xff, 255), width=6)
draw.line([256, 304, 256, 352], fill=(0x00, 0xd4, 0xff, 255), width=6)
draw.line([160, 256, 220, 256], fill=(0x00, 0xd4, 0xff, 255), width=6)
draw.line([304, 256, 352, 256], fill=(0x00, 0xd4, 0xff, 255), width=6)
try:
    font = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', 48)
except:
    font = ImageFont.load_default()
draw.text((256, 400), 'GYRO', fill=(0xff, 0xff, 0xff, 255), font=font, anchor='mm')
draw.text((256, 450), 'AIM', fill=(0x00, 0xd4, 0xff, 255), font=font, anchor='mm')
img.save('$@')
" 2>/dev/null || \
	    convert -size 512x512 xc:'#1a1a2e' -fill '#00d4ff' -draw 'circle 256,256 256,128' -draw 'circle 256,256 256,160' -fill white -pointsize 48 -gravity center -annotate +0+160 'GYRO' -fill '#00d4ff' -annotate +0+220 'AIM' $@ 2>/dev/null || \
	    dd if=/dev/zero of=$@ bs=512 count=512 2>/dev/null; \
	fi

# Copy PRX as eboot.bin for PKG
$(PKG_STAGE)/eboot.bin: $(TARGET_PRX) $(PKG_STAGE)/sce_sys/param.sfo $(PKG_STAGE)/sce_sys/icon0.png
	cp $(TARGET_PRX) $(PKG_STAGE)/eboot.bin

# Create PKG using orbis-pub-pkg
$(TARGET_PKG): $(PKG_STAGE)/eboot.bin
	@echo "Creating PKG..."
	@mkdir -p $(PKG_DIR)
	@$(ORBIS_PUB_PKG) -k $(TOOLCHAIN)/keys/ -s $(PKG_STAGE) -o $@ 2>/dev/null || \
	( \
	    echo "orbis-pub-pkg not found, trying pkg-create..."; \
	    $(TOOLCHAIN)/bin/$(CDIR)/pkg-create -k $(TOOLCHAIN)/keys/ -s $(PKG_STAGE) -o $@ 2>/dev/null || \
	    echo "Warning: PKG creation tools not available in toolchain"; \
	)

pkg: $(TARGET_PKG)
	@echo "PKG created: $(TARGET_PKG)"

clean:
	rm -rf $(BUILD_DIR)