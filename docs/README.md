# Nyx-Prime Programming Language

Nyx-Prime is a modern, systems-oriented programming language with strong type safety, lifetimes, and built-in concurrency support.

## Features

- **Strong Type System**: Structural typing with generics, traits, and enums
- **Lifetime & Borrow Checking**: Memory safety without garbage collection
- **Pattern Matching**: Powerful destructuring and match expressions
- **Concurrency**: Async/await, parallel for loops (par_for), and task spawning
- **Multiple Backends**: Interpreted execution, C code generation, and MLIR compilation

## Installation

### Prerequisites

- C++20 compatible compiler (Clang 19+ recommended)
- LLVM 19 and MLIR 19
- CMake 3.20+

### Build Instructions

```bash
# Install dependencies (Linux)
./install_deps.sh

# Build the compiler
./build_genesis.sh
```

## Quick Start

Create a file `hello.nyx`:

```nyx
def main()
    let message = "Hello, Nyx-Prime!"
    print(message)
    return 0
```

Run it:

```bash
./build/nyxc hello.nyx
```

## Language Basics

### Variables

```nyx
let x = 42           # Immutable
let mut y = 10       # Mutable
y = 20
```

### Functions

```nyx
def add(a: int, b: int) -> int
    return a + b

# Lambda expressions
let multiply = fn(x: int, y: int) -> int { x * y }
```

### Control Flow

```nyx
# If expression
let result = if x > 0 { "positive" } else { "non-positive" }

# Match expression
let message = match option {
    Some(value) => value,
    None => "default"
}

# Loops
while condition {
    # ...
}

for (i, 0, 10, 1) {
    # ...
}
```

### Structs and Enums

```nyx
struct Point {
    x: float,
    y: float,
}

enum Result {
    Ok(value: int),
    Err(error: string),
}
```

### Traits

```nyx
trait Printable {
    fn print(self) -> string
}

impl Printable for Point {
    fn print(self) -> string
        return "(" + self.x + ", " + self.y + ")"
}
```

### Concurrency

```nyx
async def fetch_data(url: string) -> Data
    # Async operation
    return Data {}

# Parallel for loop
par_for (i, 0, 1000, 1) {
    process(i)
}

# Spawn a task
spawn do_something()
```

## Standard Library

The standard library is located in `lib/std/`:

- `io.nyx` - Input/output operations
- `string.nyx` - String manipulation
- And more...

## Compiler Options

```bash
nyxc [options] <input file>

Options:
  -i, --interpret    Run the interpreter (default)
  -c, --emit-c       Emit C code to stdout
  -m, --emit-mlir    Emit MLIR code to stdout
  -h, --help         Show help message
```

## Architecture

The Nyx-Prime compiler consists of:

1. **Lexer** (`src/nyx/lexer/`) - Tokenizes source code
2. **Parser** (`src/nyx/parser/`) - Builds AST from tokens
3. **Semantic Analyzer** (`src/nyx/sema/`) - Type checking and validation
4. **Interpreter** (`src/nyx/interpreter/`) - Direct execution
5. **Code Generators** (`src/nyx/codegen/`) - C and MLIR backends

## License

MIT License
