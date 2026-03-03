# Nyx-Prime Programming Language

A high-performance programming language with modern features including ownership, lifetimes, pattern matching, and async/await support.

## Features

- **Strong Type System**: Static typing with generics, enums, structs, and traits
- **Memory Safety**: Ownership system with borrow checking and lifetimes (inspired by Rust)
- **Pattern Matching**: Powerful match expressions with guards and destructuring
- **Async/Await**: Built-in concurrency support with futures and executors
- **Multiple Backends**: Interpreted execution, C code generation, and MLIR compilation
- **Modern Syntax**: Clean, expressive syntax similar to Rust and modern functional languages

## Building

### Prerequisites

- C++20 compatible compiler (GCC 12+ or Clang 15+)
- CMake 3.20+
- LLVM 19 with MLIR
- Linux (tested on x86_64 and AArch64)

### Build Instructions

```bash
# Install dependencies
./install_deps.sh

# Create build directory and configure
mkdir build && cd build
cmake ..

# Build the compiler
make -j$(nproc)

# Run tests
./nyxc ../tests/enum_test.nx
```

## Usage

```bash
# Interpret a program
./nyxc program.nyx

# Emit C code
./nyxc -c program.nyx

# Emit MLIR (not yet implemented)
./nyxc -m program.nyx

# Run the REPL
./nyx-repl
```

## Language Examples

### Hello World
```nyx
println("Hello, World!")
```

### Variables and Types
```nyx
let x: int = 42
let mut y = 10
y = y + 1
```

### Functions
```nyx
def factorial(n: int) -> int {
    if n <= 1 {
        return 1
    }
    return n * factorial(n - 1)
}
```

### Enums and Pattern Matching
```nyx
enum Result {
    Ok(value: int),
    Err(message: string)
}

let result = Result.Ok(42)
let value = match result {
    Ok(v) => v,
    Err(msg) => -1
}
```

### Async/Await
```nyx
async def fetchData() -> string {
    let data = await someAsyncOperation()
    return data
}
```

## Standard Library

Built-in functions (available without import):
- `print(val)`, `println(val)` - Output
- `readLine()` - Read from stdin
- `toString(val)` - Type conversion
- `len(col)` - Collection length
- `typeof(val)` - Get type name
- `push(arr, val)`, `pop(arr)` - Array operations
- `parseInt(str)`, `parseFloat(str)` - Parsing
- `abs(num)`, `min(a,b)`, `max(a,b)`, `sqrt(num)` - Math functions
- `range(start, end)` - Generate sequences

## Architecture

```
Nyx-Prime Compiler
├── Lexer          - Tokenization
├── Parser         - AST generation
├── Semantic Analyzer - Type checking, borrow checking
├── Interpreter    - Direct execution
├── C Codegen      - Transpilation to C
└── MLIR Codegen   - LLVM MLIR generation (WIP)
```

## Status

**Alpha** - The compiler is functional but not yet production-ready.

### Implemented
- Lexer and Parser
- Semantic analysis with type checking
- Borrow and lifetime checking
- Interpreter with most language features
- C code generation
- Basic async/await infrastructure

### TODO
- MLIR codegen completion
- Standard library expansion
- More comprehensive test coverage
- Error recovery in parser
- IDE integration

## License

MIT License

## Contributing

Contributions are welcome! Please feel free to submit pull requests or open issues for bugs and feature requests.
