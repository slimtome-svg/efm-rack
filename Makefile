RACK_DIR ?= ../Rack-SDK
include $(RACK_DIR)/arch.mk

RUST_mac-arm64 := aarch64-apple-darwin
RUST_mac-x64 := x86_64-apple-darwin
RUST_lin-x64 := x86_64-unknown-linux-gnu
RUST_win-x64 := x86_64-pc-windows-gnu
NATIVE := dep/native-$(ARCH_NAME)
ARCHIVE := $(NATIVE)/libfm1rack.a
SOURCES += src/module.cpp
EXTRA_CXXFLAGS += -std=c++17 -I$(NATIVE)/include
EXTRA_FLAGS += -O2 -fno-unsafe-math-optimizations
ifeq ($(ARCH_NAME),win-x64)
# Wasmtime and WASI are linked into the plug-in as a static library.
EXTRA_CXXFLAGS += -DWASI_API_EXTERN= -DWASM_API_EXTERN=
endif
OBJECTS += $(ARCHIVE)
EXTRA_LDFLAGS += $(shell cat $(NATIVE)/system-libs 2>/dev/null)
DISTRIBUTABLES += res Firmwares notices README.md MANUAL.md LICENSE Emulator-LICENSE Added-engine-sources.csv Imported-engine-sources.csv Expansion-engine-sources.csv Slider-Coverage.md Wobble-Host-Audition.md
include $(RACK_DIR)/plugin.mk

dep: $(ARCHIVE)
build/src/module.cpp.o: | $(ARCHIVE)
$(ARCHIVE): $(shell find bridge/src bridge/vendor -name '*.rs' -o -name Cargo.toml) bridge/native.rs bridge/Cargo.toml bridge/Cargo.lock tools/build-rust.py
	python3 tools/build-rust.py "$(RUST_$(ARCH_NAME))" "$(NATIVE)" "$(CC)" "$(CXX)"
