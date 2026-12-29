# PFML

**Platform Multi-Language (PFML)** is a programming language developed as part of the PLATFORM ecosystem.

## Features

- Variables (`let`, `const`)
- Arithmetic expressions
- String and numeric values
- Boolean values
- Comparison operators
- `if`, `else`, and `elseif`
- Logical operators (`&&`, `||`, `and`, `or`, `!`)
- Short-circuit evaluation
- Nested conditional blocks

## Example

```pfml
let age = 15;

if (age >= 13 and age <= 17) {
    print("Teenager");
} else {
    print("Adult");
}
```

## Project Structure

```text
PFML/
├── src/
│   ├── lexer/
│   ├── parser/
│   ├── ast/
│   ├── runtime/
│   └── tooling/
├── examples/
├── editor-support/
│   └── vscode-pfml/
├── CMakeLists.txt
└── README.md
```

## Build

PFML uses CMake and C++20.

```bash
cmake -S . -B build
cmake --build build --config Release
```

## Status

PFML is actively under development.

## License

License information will be added.

```

```
