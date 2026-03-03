#pragma once
#include <string>

namespace nyx {

enum class DiagnosticLevel {
    Error,
    Warning,
    Note,
    Help
};

struct SourceLocation {
    std::string file;
    uint32_t line = 0;
    uint32_t column = 0;
    uint32_t length = 0;

    SourceLocation() = default;
    SourceLocation(uint32_t line, uint32_t column) : line(line), column(column) {}

    bool isValid() const { return line > 0; }

    std::string toString() const {
        if (file.empty()) return "";
        return file + ":" + std::to_string(line) + ":" + std::to_string(column);
    }
};

struct Diagnostic {
    DiagnosticLevel level;
    std::string message;
    SourceLocation location;
    std::vector<std::string> notes;
    std::string suggestion;

    Diagnostic(DiagnosticLevel level, const std::string& message, SourceLocation loc = {})
        : level(level), message(message), location(loc) {}
};

} // namespace nyx
