# Makefile for pack_to_header
# Build directory structure

CC = gcc
CFLAGS = -Wall -Wextra -O2
SRC_DIR = .
BUILD_DIR = ../build
INCLUDE_DIR = ../include

TARGET = $(BUILD_DIR)/pack_to_header
EXTRACTOR = $(BUILD_DIR)/extract_tar
SOURCE = pack_to_header.c
EXTRACT_SRC = extract_tar.c
HEADER = $(BUILD_DIR)/binary.h

# Simple, robust Lua detection
LUA_INCLUDE := $(shell \
	if [ -d /usr/include/lua5.4 ]; then echo "-I/usr/include/lua5.4"; \
	elif [ -d /usr/include/lua5.3 ]; then echo "-I/usr/include/lua5.3"; \
	elif [ -d /usr/include/lua5.2 ]; then echo "-I/usr/include/lua5.2"; \
	elif [ -d /usr/include/lua5.1 ]; then echo "-I/usr/include/lua5.1"; \
	else echo ""; fi)

LUA_LIB := $(shell \
	if ldconfig -p 2>/dev/null | grep -q "liblua5.4.so"; then echo "-llua5.4"; \
	elif ldconfig -p 2>/dev/null | grep -q "liblua5.3.so"; then echo "-llua5.3"; \
	elif ldconfig -p 2>/dev/null | grep -q "liblua5.2.so"; then echo "-llua5.2"; \
	elif ldconfig -p 2>/dev/null | grep -q "liblua5.1.so"; then echo "-llua5.1"; \
	else echo "-llua"; fi)

CFLAGS += $(LUA_INCLUDE)
LIBS = -ltar $(LUA_LIB) -lm -ldl -lz

.PHONY: all clean test setup check-deps help info extractor run

all: $(TARGET)

# Create build directory if it doesn't exist
$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(TARGET): $(SOURCE) | $(BUILD_DIR)
	@echo "Building pack_to_header..."
	@echo "  CFLAGS: $(CFLAGS)"
	@echo "  LIBS:   $(LIBS)"
	$(CC) $(CFLAGS) -o $(TARGET) $(SOURCE) $(LIBS)
	@echo ""
	@echo "✓ Build complete!"
	@echo "  Binary: $(TARGET)"
	@echo "  Run: cd .. && ./build/pack_to_header"

extractor: $(EXTRACTOR)

$(EXTRACTOR): $(EXTRACT_SRC) $(HEADER) | $(BUILD_DIR)
	@echo "Building extractor..."
	$(CC) -I$(BUILD_DIR) -o $(EXTRACTOR) $(EXTRACT_SRC)
	@echo "✓ Extractor built: $(EXTRACTOR)"

run: $(TARGET)
	@echo "Running pack_to_header..."
	@cd .. && $(TARGET)

extract: $(EXTRACTOR)
	@echo "Extracting tar archive..."
	@cd $(BUILD_DIR) && ./extract_tar

info:
	@echo "Build Configuration:"
	@echo "  CC         = $(CC)"
	@echo "  CFLAGS     = $(CFLAGS)"
	@echo "  LIBS       = $(LIBS)"
	@echo "  SRC_DIR    = $(SRC_DIR)"
	@echo "  BUILD_DIR  = $(BUILD_DIR)"
	@echo "  INCLUDE    = $(INCLUDE_DIR)"
	@echo ""
	@echo "Detected Lua:"
	@ldconfig -p 2>/dev/null | grep liblua || echo "  No Lua library found!"
	@echo ""
	@echo "Targets:"
	@ls -lh $(BUILD_DIR) 2>/dev/null || echo "  Build directory empty"

check-deps:
	@echo "Checking dependencies..."
	@which gcc > /dev/null || (echo "  ✗ gcc not found" && exit 1)
	@echo "  ✓ gcc found"
	@ldconfig -p | grep -q libtar || (echo "  ✗ libtar not found" && exit 1)
	@echo "  ✓ libtar found"
	@ldconfig -p | grep -q liblua || (echo "  ✗ Lua library not found" && exit 1)
	@echo "  ✓ Lua library found"
	@ldconfig -p | grep -q libz || (echo " ✗ zlib not found" && exit 1)
	@echo "  ✓ zlib found"
	@if [ -z "$(LUA_INCLUDE)" ]; then \
		echo "  ✗ Lua headers not found"; exit 1; \
	else \
		echo "  ✓ Lua headers found: $(LUA_INCLUDE)"; \
	fi
	@echo ""
	@echo "All dependencies satisfied!"

test: $(TARGET) setup run
	@echo ""
	@echo "Verifying generated binary.h..."
	@if [ -f $(HEADER) ]; then \
		echo "✓ binary.h generated successfully"; \
		ls -lh $(HEADER); \
	else \
		echo "✗ binary.h not found!"; \
		exit 1; \
	fi

setup:
	@echo "Creating test include directory..."
	@mkdir -p $(INCLUDE_DIR)/subdir
	@echo 'print("Hello from Lua!")' > $(INCLUDE_DIR)/test.lua
	@echo 'local function greet(name)' > $(INCLUDE_DIR)/subdir/module.lua
	@echo '    return "Hello, " .. name' >> $(INCLUDE_DIR)/subdir/module.lua
	@echo 'end' >> $(INCLUDE_DIR)/subdir/module.lua
	@echo 'return greet' >> $(INCLUDE_DIR)/subdir/module.lua
	@echo "Binary data content" > $(INCLUDE_DIR)/data.bin
	@echo "Config file" > $(INCLUDE_DIR)/config.txt
	@echo "✓ Test files created in $(INCLUDE_DIR)/"

clean:
	@echo "Cleaning build artifacts..."
	rm -f $(TARGET) $(EXTRACTOR) $(HEADER)
	rm -f $(BUILD_DIR)/extracted.tar
	rm -f $(BUILD_DIR)/*.lua
	@echo "✓ Clean complete"

clean-all: clean
	@echo "Removing include directory..."
	rm -rf $(INCLUDE_DIR)
	@echo "Removing build directory..."
	rm -rf $(BUILD_DIR)
	@echo "✓ Full clean complete"

help:
	@echo "Available targets:"
	@echo "  make           - Build pack_to_header"
	@echo "  make extractor - Build tar extractor tool"
	@echo "  make run       - Build and run pack_to_header"
	@echo "  make extract   - Extract the generated tar file"
	@echo "  make test      - Full test: setup, build, and run"
	@echo "  make setup     - Create example include/ directory"
	@echo "  make info      - Show build configuration"
	@echo "  make check-deps - Check if all dependencies are installed"
	@echo "  make clean     - Remove build artifacts"
	@echo "  make clean-all - Remove everything (build/ and include/)"
	@echo "  make help      - Show this help"
	@echo ""
	@echo "Project structure:"
	@echo "  ./src/         - Source code and Makefile"
	@echo "  ./build/       - Compiled binaries and generated files"
	@echo "  ./include/     - Input files to be packaged"
	@echo ""
	@echo "Workflow:"
	@echo "  1. cd src"
	@echo "  2. make setup      # Create test files"
	@echo "  3. make            # Build"
	@echo "  4. make run        # Generate binary.h"
	@echo "  5. make extractor  # Build extraction tool"
	@echo "  6. make extract    # Test extraction"
