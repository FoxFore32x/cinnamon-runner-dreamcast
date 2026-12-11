# SPOOKY!! THIS MAKEFILE IS MADE BY AI WITH EDITS FROM ME
# WILL/MAY REMAKE LATER!!! (when i actually learn makefiles smh)

# I copied ralcactus's homework lol -Rosemary

#.SUFFIXES:

#ifeq ($(strip $(DEVKITARM)),)
#$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
#endif

#---------------------------------------------------------------------------------
TARGET      := cinnamon.elf
BUILD       := build_dc
SOURCES     := src src/debug_font src/image src/video src/dc vendor/box2d/src \
               vendor/bzip2 vendor/miniz vendor/md5 vendor/sha1 vendor/base64 \
               src/physics 

INCLUDES    := src src/image src/debug_font src/video src/dc \
               vendor/stb/ds vendor/stb/image vendor/stb/vorbis \
               vendor/md5 vendor/sha1 vendor/base64 vendor/bzip2 vendor/miniz \
			   vendor/box2d/include 

DATA        :=
KOS_ROMDISK_DIR = romdisk
#NITRODATA   := nitrofs

#GAME_TITLE     := Butterscotch DS
#GAME_SUBTITLE1 := GML runner for DS
#GAME_SUBTITLE2 := built with devkitARM

#---------------------------------------------------------------------------------
# code generation
#---------------------------------------------------------------------------------
#ARCH     := -march=armv5te -mtune=arm946e-s -mthumb

DEFINES  := -DARM9 -D__DREAMCAST__ \
            -DPLATFORM_DC \
            -DUSE_DC \
            -DBUTTERSCOTCH_COMMIT_DATE=\"unknown\" \
            -DBUTTERSCOTCH_COMMIT_HASH=\"unknown\" \
            -DENABLE_WAD14 -DENABLE_WAD16 -DENABLE_WAD17 \
            -DENABLE_DC_RENDERER \
            -DMINIZ_NO_ARCHIVE_APIS -DMINIZ_NO_STDIO \
            -DBUTTERSCOTCH_VIDEO_NULL \
            -DENABLE_PHYSICS \
            -DBOX2D_DISABLE_SIMD \
            -DB2_SINGLE_THREADED \
			-DUSE_STB_IMGDEC \

# Profiler/tracing/stub-log defines are left off (they're opt-out in the main Makefile)

# -I instead of -iquote: the repo uses <angle> includes for vendor headers
KOS_LOCAL_CFLAGS := $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
                  $(foreach dir,$(LIBDIRS),-I$(dir)/include) \
                  -I$(CURDIR)/$(BUILD) 
                  
KOS_BUILD_SUBARCHS = pristine

CFLAGS   := -Wall -std=c11 -g -D_DEFAULT_SOURCE -Wno-missing-braces -BZ_NO_STDIO
CFLAGS   += $(KOS_LOCAL_CFLAGS) $(DEFINES)
CXXFLAGS := $(CFLAGS) -fno-rtti -fno-exceptions
#ASFLAGS  := -g $(ARCH)
#LDFLAGS   = -specs=ds_arm9.specs -g $(ARCH) -Wl,--gc-sections -Wl,-Map,$(notdir $*.map)

LIBS     := -lm -lpng -lraylib -lGL
LIBDIRS  := -I$(KOS_BASE) -I${KOS_PORTS}/include/raylib -I$(KOS_BASE)/addons/zlib

export OUTPUT := $(CURDIR)/$(TARGET)
export VPATH  := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
                 $(foreach dir,$(DATA),$(CURDIR)/$(dir))
export DEPSDIR := $(CURDIR)/$(BUILD)

CFILES   := $(filter-out timer.c,$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c))))
CPPFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES   := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
BINFILES := $(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))

ifeq ($(strip $(CPPFILES)),)
	export LD := $(CC)
else
	export LD := $(CXX)
endif

export OFILES := $(addprefix $(BUILD)/, \
                 $(addsuffix .o,$(BINFILES)) \
                 $(CPPFILES:.cpp=.o) \
                 $(CFILES:.c=.o) \
                 $(SFILES:.s=.o))

export LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)

#ifneq ($(strip $(NITRODATA)),)
#	export NITRO_FILES := $(CURDIR)/$(NITRODATA)
#endif

#.PHONY: $(BUILD) clean

.PHONY: all clean run dist rm-elf FORCE

all: $(TARGET)

$(BUILD):
	mkdir -p $(BUILD)

$(TARGET): $(OFILES)
	kos-cc -o $@ $(OFILES) $(LIBPATHS) $(LIBS)

$(BUILD)/%.o: %.c | $(BUILD)
	kos-cc $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: %.cpp | $(BUILD)
	kos-c++ $(CXXFLAGS) -c $< -o $@

$(BUILD)/%.o: %.s | $(BUILD)
	kos-as $(ASFLAGS) -o $@ $<

clean:
	@echo Cleaning...
	rm -f $(TARGET) romdisk.*
	rm -rf $(BUILD)
	find $(SOURCES) -type f \( -name '*.o' -o -name '*.d' \) -delete

rm-elf:
	rm -f $(TARGET) romdisk.*

run: $(TARGET)
	$(KOS_LOADER) $(TARGET)

dist: $(TARGET)
	$(KOS_STRIP) $(TARGET)