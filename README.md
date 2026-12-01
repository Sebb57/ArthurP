# ArthurP

## Build

```sh
cmake -S . -B build
cmake --build build -j
```

## Linter

```sh
cmake -S . -B build
run-clang-tidy -p build -quiet ./src/*
run-clang-tidy -p build -quiet -fix ./src/*
```
