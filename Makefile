UNAME_S := $(shell uname -s)
FMOD_DIR ?= fmodstudioapi
FMOD_INCLUDE_DIR := $(FMOD_DIR)/api/core/inc
FMOD_HEADER_OK := $(shell [ -f "$(FMOD_INCLUDE_DIR)/fmod_common.h" ] && printf yes)
SOURCES := lofi.c fmod_lofi.c
HEADERS := lofi.h fmod_lofi.h
CPPFLAGS := -I"$(FMOD_INCLUDE_DIR)"
CFLAGS := -std=c11 -O2 -Wall -Wextra

ifeq ($(UNAME_S),Linux)
TARGET := libfmod_lofi.so
CFLAGS += -fPIC -fvisibility=hidden
LDFLAGS := -shared
LDLIBS := -lm
else ifeq ($(UNAME_S),Darwin)
TARGET := libfmod_lofi.dylib
CFLAGS += -fvisibility=hidden
LDFLAGS := -dynamiclib
LDLIBS := -lm
else ifneq (,$(findstring MINGW,$(UNAME_S)))
TARGET := fmod_lofi.dll
LDFLAGS := -shared
LDLIBS := -lm
else ifneq (,$(findstring MSYS,$(UNAME_S)))
TARGET := fmod_lofi.dll
LDFLAGS := -shared
LDLIBS := -lm
else
$(error Unsupported platform '$(UNAME_S)'.)
endif

ifneq ($(MAKECMDGOALS),clean)
ifneq ($(MAKECMDGOALS),help)
ifeq ($(FMOD_HEADER_OK),)
$(error Missing FMOD headers at '$(FMOD_INCLUDE_DIR)'. Download FMOD Engine, extract it into this repository, rename the folder to 'fmodstudioapi', and run make again.)
endif
endif
endif

.PHONY: all clean help

all: $(TARGET)

$(TARGET): $(SOURCES) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $(SOURCES) $(LDLIBS)

clean: ## Remove build output.
	rm -f libfmod_lofi.so libfmod_lofi.dylib fmod_lofi.dll

help: ## Show available targets.
	@awk 'BEGIN {FS = ":.*## "} /^[a-zA-Z0-9_.-]+:.*## / {printf "%-12s %s\n", $$1, $$2}' $(MAKEFILE_LIST)
