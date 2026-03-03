#pragma once
#include <string>
#include <memory>
#include <vector>

namespace nyx {

class Program;
class Interpreter;

class REPL {
public:
    REPL();
    ~REPL();
    
    void run();
    
private:
    std::string readLine();
    void printPrompt();
    void printWelcome();
    void handleCommand(const std::string& line);
    std::string evaluate(const std::string& code);
    
    // History for up/down arrows
    std::vector<std::string> history_;
    size_t historyIndex_ = 0;
    
    // Multiline input
    bool multiline_ = false;
    std::string multilineBuffer_;
    int parenDepth_ = 0;
    int braceDepth_ = 0;
    int bracketDepth_ = 0;
    
    // Shared interpreter for persistence
    std::unique_ptr<Interpreter> interpreter_;
    
    // Helper to check if we need more input
    bool needsMoreInput(const std::string& line);
};

} // namespace nyx
