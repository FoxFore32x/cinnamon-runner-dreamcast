
# Dreamcast / KallistiOS Makefile
# Butterscotch
#
# Build:
#   source /opt/toolchains/dc/kos/environ.sh
#   make -f Makefile.dc
#
# Output:
#   butterscotch.elf

KOS_BASE ?= /opt/toolchains/dc/kos

TARGET = butterscotch.elf

# KallistiOS build rules
include $(KOS_BASE)/Makefile.rules

# --------------------------------------------------
# Configuration
# --------------------------------------------------

PLATFORM := dreamcast
BACKEND := kos
AUDIO_BACKEND := kos
IMAGE_DECODER := wuffs
VIDEO_BACKEND := none

# Dreamcast is single-threaded.
DISABLE_PHYSICS ?= 1

# --------------------------------------------------
# Compiler options
# --------------------------------------------------

CFLAGS += -O2
CFLAGS += -ffunction-sections
CFLAGS += -fdata-sections

# Keep debugging symbols when desired.
ifdef DEBUG
CFLAGS += -g -O0
endif

DEFINES += -DBUTTERSCOTCH_DREAMCAST
DEFINES += -DBUTTERSCOTCH_VIDEO_NULL
DEFINES += -DMINIZ_NO_ARCHIVE_APIS
DEFINES += -DMINIZ_NO_STDIO


# --------------------------------------------------
# Include directories
# --------------------------------------------------

INCLUDES += -I.
INCLUDES += -Isrc
INCLUDES += -Isrc/image
INCLUDES += -Isrc/default_font
INCLUDES += -Isrc/dreamcast
INCLUDES += -Isrc/backends
INCLUDES += -Isrc/audio/kos
INCLUDES += -Isrc/video
INCLUDES += -Ivendor/stb/ds
INCLUDES += -Ivendor/stb/image
INCLUDES += -Ivendor/stb/vorbis
INCLUDES += -Ivendor/md5
INCLUDES += -Ivendor/sha1
INCLUDES += -Ivendor/base64
INCLUDES += -Ivendor/bzip2
INCLUDES += -Ivendor/miniz
INCLUDES += -Ivendor/wuffs

# --------------------------------------------------
# Defines
# --------------------------------------------------

ifndef DISABLE_VM_GML_PROFILER
DEFINES += -DENABLE_VM_GML_PROFILER
endif

ifndef DISABLE_VM_OPCODE_PROFILER
DEFINES += -DENABLE_VM_OPCODE_PROFILER
endif

ifndef DISABLE_VM_STUB_LOGS
DEFINES += -DENABLE_VM_STUB_LOGS
endif

ifndef DISABLE_VM_TRACING
DEFINES += -DENABLE_VM_TRACING
endif

ifndef DISABLE_WAD14
DEFINES += -DENABLE_WAD14
endif

ifndef DISABLE_WAD16
DEFINES += -DENABLE_WAD16
endif

ifndef DISABLE_WAD17
DEFINES += -DENABLE_WAD17
endif

DEFINES += -DBUTTERSCOTCH_COMMIT_DATE=\"unknown\"
DEFINES += -DBUTTERSCOTCH_COMMIT_HASH=\"unknown\"

# --------------------------------------------------
# Physics
# --------------------------------------------------

ifeq ($(DISABLE_PHYSICS),1)

DEFINES += -DDISABLE_PHYSICS
SRCS += src/physics/disabled/physics_disabled.c

else

DEFINES += -DENABLE_PHYSICS
DEFINES += -DBOX2D_DISABLE_SIMD
DEFINES += -DB2_SINGLE_THREADED

INCLUDES += -Ivendor/box2d/include

SRCS += $(filter-out vendor/box2d/src/timer.c,\
    $(wildcard vendor/box2d/src/*.c))

SRCS += $(filter-out src/physics/physics.c,\
    $(wildcard src/physics/*.c))

endif

# --------------------------------------------------
# Core sources
# --------------------------------------------------

SRCS += $(wildcard src/*.c)
SRCS += $(wildcard src/default_font/*.c)
SRCS += $(wildcard src/image/*.c)

SRCS += $(wildcard vendor/bzip2/*.c)
SRCS += $(wildcard vendor/miniz/*.c)

SRCS += vendor/md5/md5.c
SRCS += vendor/sha1/sha1.c
SRCS += vendor/base64/base64.c

SRCS += src/physics/physics.c

# Native scripts
SRCS += $(shell find src/nativeScripts -name '*.c')

# --------------------------------------------------
# Dreamcast platform
# --------------------------------------------------

SRCS += $(wildcard src/$(PLATFORM)/*.c)

# --------------------------------------------------
# Dreamcast backend
# --------------------------------------------------

SRCS += $(wildcard src/backends/$(BACKEND).c)

# --------------------------------------------------
# Audio
# --------------------------------------------------

ifeq ($(AUDIO_BACKEND),kos)

DEFINES += -DUSE_KOS_AUDIO
SRCS += $(wildcard src/audio/kos/*.c)

endif

# --------------------------------------------------
# Image decoder
# --------------------------------------------------

ifeq ($(IMAGE_DECODER),wuffs)

DEFINES += -DUSE_WUFFS_IMGDEC
SRCS += vendor/wuffs/wuffs-v0.4.c

else

ifeq ($(IMAGE_DECODER),stb)
DEFINES += -DUSE_STB_IMGDEC
endif

endif

# --------------------------------------------------
# Video
# --------------------------------------------------

ifeq ($(VIDEO_BACKEND),none)

DEFINES += -DBUTTERSCOTCH_VIDEO_NULL
SRCS += src/video/null_video.c

endif

# --------------------------------------------------
# Renderer
# --------------------------------------------------

# The KGL renderer must be implemented in the project.
# Do not compile desktop GLAD or GLFW sources.

# --------------------------------------------------
# Source compilation
# --------------------------------------------------

SRCS := $(sort $(SRCS))
OBJS := $(SRCS:.c=.o)

CFLAGS += $(DEFINES)
CFLAGS += -UPLATFORM_3DS
CFLAGS += $(INCLUDES)

# --------------------------------------------------
# Build
# --------------------------------------------------

all: rm-elf $(TARGET)

include $(KOS_BASE)/Makefile.rules

$(TARGET): $(OBJS)
	kos-cc -o $@ $(OBJS) $(KOS_LIBS) -lm

clean: rm-elf
	-rm -f $(OBJS)

rm-elf:
	-rm -f $(TARGET) romdisk.*

run: $(TARGET)
	$(KOS_LOADER) $(TARGET)

dist: $(TARGET)
	$(KOS_STRIP) $(TARGET)

.PHONY: all clean rm-elf run dist