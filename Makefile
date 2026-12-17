CC ?= cc
PKG_CONFIG ?= pkg-config
BUILD_DIR ?= build
PROBE := $(BUILD_DIR)/svtvk-probe
COMPUTE_TEST := $(BUILD_DIR)/svtvk-compute-test
VULKAN_CFLAGS ?= $(shell $(PKG_CONFIG) --cflags vulkan 2>/dev/null)
VULKAN_LIBS ?= $(shell $(PKG_CONFIG) --libs vulkan 2>/dev/null)
SHADER_COMPILER ?= glslangValidator
CFLAGS ?= -O2 -Wall -Wextra -std=c11

ifeq ($(strip $(VULKAN_LIBS)),)
  ifeq ($(OS),Windows_NT)
    VULKAN_LIBS := -lvulkan-1
  else
    VULKAN_LIBS := -lvulkan
  endif
endif

.PHONY: all probe compute-test clean
all: probe compute-test

probe: $(PROBE)
$(PROBE): src/vulkan_probe.c
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(VULKAN_CFLAGS) $< -o $@ $(LDFLAGS) $(VULKAN_LIBS)

$(BUILD_DIR)/vector.comp.spv: shaders/vector.comp
	@mkdir -p $(BUILD_DIR)
	$(SHADER_COMPILER) -V $< -o $@

compute-test: $(COMPUTE_TEST)
$(COMPUTE_TEST): src/compute_test.c $(BUILD_DIR)/vector.comp.spv
	$(CC) $(CPPFLAGS) $(CFLAGS) $(VULKAN_CFLAGS) $< -o $@ $(LDFLAGS) $(VULKAN_LIBS)

	@echo "Run with: $@ $(BUILD_DIR)/vector.comp.spv"

clean:
	rm -rf $(BUILD_DIR)
