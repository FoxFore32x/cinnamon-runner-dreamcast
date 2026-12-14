
# SPOOKY!!

TARGET      := cinnamon.elf
BUILD       := build_dc

SOURCES     := src src/debug_font src/image src/video src/dc \
               vendor/box2d/src vendor/bzip2 vendor/miniz \
               vendor/md5 vendor/sha1 vendor/base64 src/physics \
               src/default_font src/audio/miniaudio src/lz11

INCLUDES    := src src/image src/debug_font src/video src/dc \
               vendor/stb/ds vendor/stb/image vendor/stb/vorbis \
               vendor/md5 vendor/sha1 vendor/base64 vendor/bzip2 \
               vendor/miniz vendor/box2d/include src/default_font \
               src/audio/miniaudio rc/lz11

DATA        :=
KOS_ROMDISK_DIR := romdisk

DEFINES     := -D__DREAMCAST__ \
               -DPLATOFRM_DC \
               -DBUTTERSCOTCH_COMMIT_DATE=\"unknown\" \
               -DBUTTERSCOTCH_COMMIT_HASH=\"unknown\" \
               -DENABLE_WAD14 -DENABLE_WAD16 -DENABLE_WAD17 \
               -DENABLE_DC_RENDERER \
               -DMINIZ_NO_ARCHIVE_APIS -DMINIZ_NO_STDIO \
               -DENABLE_PHYSICS \
               -DBOX2D_DISABLE_SIMD \
               -DB2_SINGLE_THREADED \
               -DUSE_STB_IMGDEC \
               -DSTBI_WRITE_NO_STDIO \
               -DUSE_MINIAUDIO

# Include paths
KOS_LOCAL_CFLAGS := $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
                    -I$(CURDIR)/$(BUILD) \
                    -I$(KOS_BASE)/include \
                    -I$(KOS_PORTS)/include

# Compiler flags
CFLAGS := -Wall -std=c11 -g \
          -D_DEFAULT_SOURCE \
          -Wno-missing-braces \
          $(KOS_LOCAL_CFLAGS) \
          $(DEFINES) \
          -UENABLE_LEGACY_GL \
          -DMA_THREAD_DEFAULT_STACK_SIZE=262144

CXXFLAGS := $(CFLAGS) -fno-rtti -fno-exceptions

# KOS libraries
LIBS := -lm -lpthread -lraylib -lpng -lGL -lstb_image

# Library search paths
LIBDIRS := $(KOS_BASE)/lib \
           $(KOS_PORTS)/lib

LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir))

export OUTPUT := $(CURDIR)/$(TARGET)
export VPATH := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
                $(foreach dir,$(DATA),$(CURDIR)/$(dir))
export DEPSDIR := $(CURDIR)/$(BUILD)

CFILES := $(filter-out timer.c,$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c))))
CPPFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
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

.PHONY: all clean run dist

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

run: $(TARGET)
	$(KOS_LOADER) $(TARGET)

dist: $(TARGET)
	$(KOS_STRIP) $(TARGET)
