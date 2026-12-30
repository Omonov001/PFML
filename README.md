# PFML

**[Apache License 2.0](LICENSE)** · **C++20** · **CMake**

**Platform Multi-Language (PFML)** is a programming language developed as part of the PLATFORM ecosystem.

## Features (10.0)

- `let`, `const`, `=`, `+=`, `-=`, `*=`, `/=`, `%=`
- numbers, strings, booleans, `null`, lists, maps
- `if` / `elseif` / `else`, `while`, `for (;;)`, `for (x in items)`, `break`, `continue`
- functions, closures, lambdas: `fn(x) => x * 2`
- `try` / `catch` / `throw`, `import "file.pfml"`
- optional semicolons, REPL (run `pfml` with no file)
- built-ins: print input str num type len assert push pop range sort reverse map filter reduce
  keys split join upper lower abs floor ceil round sqrt pow random clock read_file write_file

Tests: `ctest --test-dir build -C Release --output-on-failure`

Changes from 0.x: functions use lexical scope; `print` and `input` are functions.

## Multi-language blocks

`<py>`, `<js>`, `<ts>`, `<cpp>`, `<c>`, `<cs>`, `<java>`, `<html>` blocks run other languages.
`${{name}}` inserts a PFML variable. `let out = <py>print(1)</py>` captures the output.

Needs on PATH: Python, Node.js, `tsx`, g++ / gcc, JDK 11+, .NET 10+ (only for the languages you use).

Libraries: blocks use whatever is installed. Local modules, headers and `node_modules`
next to the script are found. Compiler or runner options go in `flags`:
`<cpp flags="-lsfml-graphics -lsfml-window -lsfml-system">`, `<java flags="-cp lib/gson.jar">`.

Blocks run real programs with your permissions: only run `.pfml` files you trust.

## VS Code

```bash
cd editor-support/vscode-pfml
npx @vscode/vsce package
code --install-extension pfml-language-10.0.2.vsix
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
├── LICENSE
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

Copyright 2026 Omonov Ismoilxon. Licensed under the [Apache License, Version 2.0](LICENSE).
