tis a lua bytecode compiler and packager that converts lua to bytecode and packages it within a .tar 

## Usage ##
all assets should be included within $COMPILER_ROOT/include
run `cd ./src/ && make && cd ../` to create the compiler executable
run `./build/pack_to_header` to generate binary.h.
this can be used included in any C project making self extracting executables easier to create


use `gcc ./src/includedC.c -I. -o ./build/incudedC` to create an example executable that extracts to ./

#- enjoy this very cool project and defo not something i created on a Tuesday evening at 9PM while listening to FEM&M
