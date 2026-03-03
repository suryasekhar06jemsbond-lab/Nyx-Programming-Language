#include "repl.h"
#include "../interpreter/interpreter.h"
#include "../lexer/lexer.h"
#include "../parser/parser.h"
#include "../sema/semantic_analyzer.h"
#include "../common/diagnostic_engine.h"
#include "../ast/statements.h"

#include <iostream>
#include <sstream>
#include <csignal>

using namespace nyx;

namespace {
    bool running = true;
    
    void signalHandler(int sig) {
        (void)sig;
        std::cout << "\n(Interrupted)\n";
        running = false;
    }
}

REPL::REPL() {
    interpreter_ = std::make_unique<Interpreter>();
}

REPL::~REPL() {}

void REPL::printWelcome() {
    std::cout << "Nyx Programming Language REPL v0.1.0\n";
    std::cout << "Type :help for commands, :quit to exit\n";
    std::cout << "\n";
}

void REPL::printPrompt() {
    if (multiline_) {
        std::cout << ".... ";
    } else {
        std::cout << "nyx> ";
    }
}

std::string REPL::readLine() {
    printPrompt();
    std::string line;
    std::getline(std::cin, line);
    if (!line.empty()) {
        history_.push_back(line);
        historyIndex_ = history_.size();
    }
    return line;
}

bool REPL::needsMoreInput(const std::string& line) {
    parenDepth_ = 0;
    braceDepth_ = 0;
    bracketDepth_ = 0;
    
    for (char c : line) {
        if (c == '(') parenDepth_++;
        else if (c == ')') parenDepth_--;
        else if (c == '{') braceDepth_++;
        else if (c == '}') braceDepth_--;
        else if (c == '[') bracketDepth_++;
        else if (c == ']') bracketDepth_--;
    }
    
    return parenDepth_ > 0 || braceDepth_ > 0 || bracketDepth_ > 0;
}

void REPL::handleCommand(const std::string& line) {
    if (line == ":help" || line == ":h") {
        std::cout << "Commands:\n";
        std::cout << "  :help, :h   Show this help\n";
        std::cout << "  :quit, :q   Exit the REPL\n";
        std::cout << "  :clear      Clear screen\n";
        std::cout << "\n";
        std::cout << "Expressions are evaluated immediately.\n";
        std::cout << "Use let to declare variables: let x = 5;\n";
        std::cout << "Use fn to define functions.\n";
    } else if (line == ":quit" || line == ":q" || line == ":exit") {
        std::cout << "Goodbye!\n";
        running = false;
    } else if (line == ":clear") {
        // Simple clear - print newlines
        std::cout << "\033[2J\033[1;1H";
    } else {
        std::cout << "Unknown command. Type :help for available commands.\n";
    }
}

std::string REPL::evaluate(const std::string& code) {
    if (code.empty()) return "";
    
    try {
        // Lex
        DiagnosticEngine diag;
        Lexer lexer(code, "<repl>", diag);
        auto tokens = lexer.tokenize();
        
        for (auto& t : tokens) {
            if (t.type == TokenType::Error) {
                diag.report(DiagnosticLevel::Error, t.lexeme, t.location);
            }
        }
        if (diag.hasErrors()) {
            diag.printAll(code);
            return "";
        }
        
        // Parse
        Parser parser(tokens, diag);
        auto program = parser.parse();
        if (!program || diag.hasErrors()) {
            diag.printAll(code);
            return "";
        }
        
        // Analyze
        SemanticAnalyzer analyzer(diag);
        analyzer.analyze(*program);
        if (diag.hasErrors()) {
            diag.printAll(code);
            return "";
        }
        
        // For REPL, we need to handle expressions specially
        // If it's a single expression (not a statement), evaluate and print the result
        if (program->statements.size() == 1) {
            auto& stmt = program->statements[0];
            // If it's an expression statement, evaluate and print the result
            if (dynamic_cast<ExpressionStmt*>(stmt.get())) {
                // Execute and capture output
                std::streambuf* oldBuf = std::cout.rdbuf();
                std::ostringstream captured;
                std::cout.rdbuf(captured.rdbuf());
                
                interpreter_->execute(*program);
                
                std::cout.rdbuf(oldBuf);
                return captured.str();
            }
        }
        
        interpreter_->execute(*program);
        return "";
        
    } catch (const std::exception& e) {
        return std::string("Error: ") + e.what();
    }
}

void REPL::run() {
    printWelcome();
    
    // Set up signal handlers
    std::signal(SIGINT, signalHandler);
    
    while (running) {
        std::string line = readLine();
        
        if (!running) break;
        if (line.empty()) continue;
        
        // Handle REPL commands
        if (line[0] == ':') {
            handleCommand(line);
            continue;
        }
        
        // Handle multiline
        if (multiline_) {
            multilineBuffer_ += "\n" + line;
            if (needsMoreInput(line)) {
                continue;
            } else {
                line = multilineBuffer_;
                multilineBuffer_.clear();
                multiline_ = false;
            }
        } else {
            if (needsMoreInput(line)) {
                multiline_ = true;
                multilineBuffer_ = line;
                continue;
            }
        }
        
        // Evaluate
        std::string result = evaluate(line);
        if (!result.empty()) {
            std::cout << result;
        }
    }
}
