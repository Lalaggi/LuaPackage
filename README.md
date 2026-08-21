# LuaPackage

A Lua bytecode compiler and packager that bundles Lua and other assets into a self-extracting C project.

**Source:** [gitlab.com/Lalaggi/LuaPackage](https://gitlab.com/Lalaggi/LuaPackage)

## Features

- **Lua compilation** — compiles `.lua` files to bytecode via `lua_dump` in memory
- **Asset bundling** — packages any file type (Lua bytecode + raw binaries) into a tar archive
- **Self-extracting header** — generates `build/binary.h` containing the archive as a C byte array for embedding

## Dependencies

- **C compiler** — `gcc`
- **Lua** — `liblua` + headers (`lua5.4-dev` / `lua-devel`)
- **Libraries** — `libtar`, `zlib`

**Arch Linux:**
```bash
sudo pacman -S gcc lua libtar zlib
```

**Debian/Ubuntu:**
```bash
sudo apt install gcc liblua5.4-dev libtar-dev zlib1g-dev
```

**Fedora:**
```bash
sudo dnf install gcc lua-devel libtar-devel zlib-devel
```

## Installation

### Recommended: [gitpkg](https://gitlab.com/Lalaggi/gitpkg)

```bash
gitpkg install Lalaggi/LuaPackage --supplier gitlab.com
```

### From Source

```bash
git clone https://gitlab.com/Lalaggi/LuaPackage.git
cd LuaPackage/src
make
```

## Usage

1. Put files to package in `include/` (`.lua` files are compiled to bytecode, others stored raw).
2. Generate the header:

```bash
cd src && make && cd ..
./build/pack_to_header
```

3. Include `build/binary.h` in any C project to create a self-extracting executable:

```bash
gcc ./src/includedC.c -I./build -o ./build/includedC
./build/includedC   # extracts to ./
```

### Make targets

| Target | Description |
|--------|-------------|
| `make` | Build `pack_to_header` |
| `make run` | Build and generate `binary.h` |
| `make extractor` | Build the tar extractor tool |
| `make check-deps` | Verify dependencies |
| `make clean` | Remove build artifacts |

## Reporting Issues

https://gitlab.com/Lalaggi/LuaPackage/-/issues

## License

GPL-3.0 — see [LICENSE](LICENSE).
