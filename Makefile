CC ?= cc
PKG_CONFIG ?= pkg-config
BUILD_DIR ?= build
TARGET := $(BUILD_DIR)/svtvk-probe
SRC := src/vulkan_probe.c

CFLAGS ?= -O2 -Wall -Wextra -std=c11
VULKAN_CFLAGS ?= $(shell $(PKG_CONFIG) --cflags vulkan 2>/dev/null)
VULKAN_LIBS ?= $(shell $(PKG_CONFIG) --libs vulkan 2>/dev/null)
ifeq ($(strip $(VULKAN_LIBS)),)
  ifeq ($(OS),Windows_NT)
    VULKAN_LIBS := -lvulkan-1
  else
    VULKAN_LIBS := -lvulkan
  endif
endif

.PHONY: all clean
all: $(TARGET)

$(TARGET): $(SRC)
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(VULKAN_CFLAGS) $< -o $@ $(LDFLAGS) $(VULKAN_LIBS)

clean:
	rm -rf $(BUILD_DIR)
