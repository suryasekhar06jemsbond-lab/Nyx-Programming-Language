#pragma once
#include "source_location.h"
#include <string>
#include <vector>

namespace nyx {

/// Severity level of a diagnostic message.
enum class DiagnosticLevel {
    Error,
    Warning,
    Note,
    Help
};

/// A single diagnostic message with optional notes and suggestions.
struct Diagnostic {
    DiagnosticLevel level;
    std::string message;
    SourceLocation location;
    std::vector<std::string> notes;     // Additional context lines
    std::string suggestion;              // "Did you mean...?"

    Diagnostic(DiagnosticLevel level, const std::string& msg,
               SourceLocation loc = {})
        : level(level), message(msg), location(loc) {}

    /// Add a contextual note to this diagnostic.
    Diagnostic& addNote(const std::string& note) {
        notes.push_back(note);
        return *this;
    }

    /// Add a suggestion (e.g. "Did you mean 'foo'?").
    Diagnostic& addSuggestion(const std::string& sug) {
        suggestion = sug;
        return *this;
    }
};

} // namespace nyx
