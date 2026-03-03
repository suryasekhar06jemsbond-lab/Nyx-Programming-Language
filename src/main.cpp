// Nyx-Prime Compiler Main Entry Point
// This is the command-line compiler for the Nyx programming language

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <memory>
#include <cstdlib>
#include <llvm/Support/raw_ostream.h>

#include "nyx/lexer/lexer.h"
#include "nyx/parser/parser.h"
#include "nyx/sema/semantic_analyzer.h"
#include "nyx/interpreter/interpreter.h"
#include "nyx/codegen/c_codegen.h"
#include "nyx/codegen/mlir_codegen.h"
#include "nyx/common/diagnostic_engine.h"

namespace nyx {

enum class CompilerMode {
    Interpret,
    EmitC,
    EmitMLIR,
    Help
};

void printHelp(const char* programName) {
    std::cout << "Nyx-Prime Compiler v1.0.0\n";
    std::cout << "Usage: " << programName << " [options] <input file>\n\n";
    std::cout << "Options:\n";
    std::cout << "  -i, --interpret    Run the interpreter (default)\n";
    std::cout << "  -c, --emit-c       Emit C code to stdout\n";
    std::cout << "  -m, --emit-mlir    Emit MLIR code to stdout\n";
    std::cout << "  -h, --help         Show this help message\n";
    std::cout << "\nExamples:\n";
    std::cout << "  " << programName << " program.nyx          # Interpret program.nyx\n";
    std::cout << "  " << programName << " -c program.nyx       # Emit C code\n";
    std::cout << "  " << programName << " -i program.nyx       # Explicitly run interpreter\n";
}

std::string readFile(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "Error: Could not open file '" << filename << "'\n";
        exit(1);
    }
    
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

int compileFile(const std::string& filename, CompilerMode mode) {
    // Read source file
    std::string source = readFile(filename);
    
    // Set up diagnostic engine
    DiagnosticEngine diagnostics;
    
    // Lexical analysis
    Lexer lexer(source, filename, diagnostics);
    std::vector<Token> tokens = lexer.tokenize();
    
    if (diagnostics.hasErrors()) {
        std::cerr << "Lexical analysis failed.\n";
        return 1;
    }
    
    // Parsing
    Parser parser(tokens, diagnostics);
    std::unique_ptr<Program> program = parser.parse();
    
    if (diagnostics.hasErrors()) {
        std::cerr << "Parsing failed.\n";
        return 1;
    }
    
    // Semantic analysis
    SemanticAnalyzer analyzer(diagnostics);
    analyzer.analyze(*program);
    
    if (diagnostics.hasErrors()) {
        std::cerr << "Semantic analysis failed.\n";
        return 1;
    }
    
    // Execute based on mode
    switch (mode) {
        case CompilerMode::Interpret: {
            Interpreter interpreter;
            interpreter.execute(*program);
            break;
        }
        case CompilerMode::EmitC: {
            CCodeGenerator codegen;
            std::string cCode = codegen.generate(*program);
            std::cout << cCode;
            break;
        }
        case CompilerMode::EmitMLIR: {
            // MLIR codegen - basic implementation
            mlir::MLIRContext context;
            MLIRGen mlirGen(context);
            mlir::ModuleOp module = mlirGen.generate(*program);
            
            // Print MLIR to stdout
            module.print(llvm::outs());
            break;
        }
        default:
            std::cerr << "Error: Unknown compiler mode\n";
            return 1;
    }
    
    return 0;
}

} // namespace nyx

int main(int argc, char** argv) {
    using namespace nyx;
    
    CompilerMode mode = CompilerMode::Interpret;
    std::string inputFile;
    
    // Parse command line arguments
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            mode = CompilerMode::Help;
            break;
        } else if (arg == "-i" || arg == "--interpret") {
            mode = CompilerMode::Interpret;
        } else if (arg == "-c" || arg == "--emit-c") {
            mode = CompilerMode::EmitC;
        } else if (arg == "-m" || arg == "--emit-mlir") {
            mode = CompilerMode::EmitMLIR;
        } else if (arg[0] != '-') {
            inputFile = arg;
        } else {
            std::cerr << "Error: Unknown option '" << arg << "'\n";
            printHelp(argv[0]);
            return 1;
        }
    }
    
    if (mode == CompilerMode::Help) {
        printHelp(argv[0]);
        return 0;
    }
    
    if (inputFile.empty()) {
        std::cerr << "Error: No input file specified\n";
        printHelp(argv[0]);
        return 1;
    }
    
    return compileFile(inputFile, mode);
}
