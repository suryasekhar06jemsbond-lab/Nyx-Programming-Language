#pragma once
#include "diagnostic.h"
#include <string>
#include <vector>
#include <iostream>
#include <sstream>
#include <algorithm>

namespace nyx {

/// Collects and formats diagnostic messages (errors, warnings, notes).
///
/// Usage:
///   DiagnosticEngine diag;
///   diag.report(DiagnosticLevel::Error, "unexpected token", loc);
///   if (diag.hasErrors()) { diag.printAll(sourceCode); }
class DiagnosticEngine {
public:
    DiagnosticEngine() = default;

    /// Report a diagnostic at the given level, message, and location.
    void report(DiagnosticLevel level, const std::string& message,
                SourceLocation location = {}) {
        diagnostics_.emplace_back(level, message, location);
        if (level == DiagnosticLevel::Error) ++errorCount_;
        if (level == DiagnosticLevel::Warning) ++warningCount_;
    }

    /// Emit a pre-built Diagnostic object.
    void emit(const Diagnostic& diag) {
        if (diag.level == DiagnosticLevel::Error) ++errorCount_;
        if (diag.level == DiagnosticLevel::Warning) ++warningCount_;
        diagnostics_.push_back(diag);
    }

    /// Emit a pre-built Diagnostic object (move).
    void emit(Diagnostic&& diag) {
        if (diag.level == DiagnosticLevel::Error) ++errorCount_;
        if (diag.level == DiagnosticLevel::Warning) ++warningCount_;
        diagnostics_.push_back(std::move(diag));
    }

    /// Returns true if any errors have been reported.
    bool hasErrors() const { return errorCount_ > 0; }

    /// Returns the number of errors reported.
    uint32_t errorCount() const { return errorCount_; }

    /// Returns the number of warnings reported.
    uint32_t warningCount() const { return warningCount_; }

    /// Returns all collected diagnostics.
    const std::vector<Diagnostic>& diagnostics() const { return diagnostics_; }

    /// Clear all diagnostics and reset counts.
    void clear() {
        diagnostics_.clear();
        errorCount_ = 0;
        warningCount_ = 0;
    }

    /// Print all diagnostics to stderr with source context and ANSI colors.
    ///
    /// @param source  The full source code text (used to extract context lines).
    void printAll(const std::string& source, std::ostream& out = std::cerr) const {
        for (const auto& diag : diagnostics_) {
            printDiagnostic(diag, source, out);
        }

        // Summary line
        if (errorCount_ > 0 || warningCount_ > 0) {
            out << "\n";
            if (errorCount_ > 0) {
                out << colorFor(DiagnosticLevel::Error)
                    << errorCount_ << " error" << (errorCount_ != 1 ? "s" : "")
                    << kReset;
            }
            if (errorCount_ > 0 && warningCount_ > 0) {
                out << " and ";
            }
            if (warningCount_ > 0) {
                out << colorFor(DiagnosticLevel::Warning)
                    << warningCount_ << " warning" << (warningCount_ != 1 ? "s" : "")
                    << kReset;
            }
            out << " generated.\n";
        }
    }

private:
    std::vector<Diagnostic> diagnostics_;
    uint32_t errorCount_ = 0;
    uint32_t warningCount_ = 0;

    // ── ANSI color codes ──────────────────────────────────────────────
    static constexpr const char* kReset   = "\033[0m";
    static constexpr const char* kBold    = "\033[1m";
    static constexpr const char* kRed     = "\033[1;31m";
    static constexpr const char* kYellow  = "\033[1;33m";
    static constexpr const char* kCyan    = "\033[1;36m";
    static constexpr const char* kGreen   = "\033[1;32m";
    static constexpr const char* kBlue    = "\033[1;34m";
    static constexpr const char* kGray    = "\033[90m";

    static const char* colorFor(DiagnosticLevel level) {
        switch (level) {
            case DiagnosticLevel::Error:   return kRed;
            case DiagnosticLevel::Warning: return kYellow;
            case DiagnosticLevel::Note:    return kCyan;
            case DiagnosticLevel::Help:    return kGreen;
        }
        return kReset;
    }

    static const char* labelFor(DiagnosticLevel level) {
        switch (level) {
            case DiagnosticLevel::Error:   return "error";
            case DiagnosticLevel::Warning: return "warning";
            case DiagnosticLevel::Note:    return "note";
            case DiagnosticLevel::Help:    return "help";
        }
        return "unknown";
    }

    /// Extract the line at the given 1-based line number from source.
    static std::string getSourceLine(const std::string& source, uint32_t lineNum) {
        if (lineNum == 0) return "";
        uint32_t currentLine = 1;
        size_t lineStart = 0;

        for (size_t i = 0; i < source.size(); ++i) {
            if (currentLine == lineNum) {
                lineStart = i;
                // Find end of this line
                size_t lineEnd = source.find('\n', i);
                if (lineEnd == std::string::npos) lineEnd = source.size();
                std::string line = source.substr(lineStart, lineEnd - lineStart);
                // Strip trailing \r
                if (!line.empty() && line.back() == '\r') line.pop_back();
                return line;
            }
            if (source[i] == '\n') {
                ++currentLine;
            }
        }
        return "";
    }

    /// Print a single diagnostic with source context.
    void printDiagnostic(const Diagnostic& diag, const std::string& source,
                         std::ostream& out) const {
        const char* color = colorFor(diag.level);
        const char* label = labelFor(diag.level);

        // Header: "error: unexpected token"
        out << color << kBold << label << ": " << kReset
            << kBold << diag.message << kReset << "\n";

        // Location: " --> file:line:col"
        if (diag.location.isValid()) {
            out << kBlue << "  --> " << kReset
                << diag.location.toString() << "\n";

            // Source context
            std::string line = getSourceLine(source, diag.location.line);
            if (!line.empty()) {
                std::string lineNumStr = std::to_string(diag.location.line);
                std::string padding(lineNumStr.size(), ' ');

                // Blank line before source
                out << kBlue << " " << padding << " |" << kReset << "\n";

                // The source line
                out << kBlue << " " << lineNumStr << " | " << kReset
                    << line << "\n";

                // The underline caret
                out << kBlue << " " << padding << " | " << kReset;

                // Spaces up to the column
                uint32_t col = diag.location.column;
                if (col > 0) col -= 1;  // Convert to 0-based for spacing
                for (uint32_t i = 0; i < col; ++i) {
                    // Preserve tabs for alignment
                    if (i < line.size() && line[i] == '\t') {
                        out << '\t';
                    } else {
                        out << ' ';
                    }
                }

                // The caret and tildes
                uint32_t underlineLen = std::max(diag.location.length, 1u);
                out << color << "^";
                for (uint32_t i = 1; i < underlineLen; ++i) {
                    out << "~";
                }
                out << kReset << "\n";
            }
        }

        // Notes
        for (const auto& note : diag.notes) {
            out << kCyan << "  = note: " << kReset << note << "\n";
        }

        // Suggestion
        if (!diag.suggestion.empty()) {
            out << kGreen << "  = help: " << kReset << diag.suggestion << "\n";
        }

        out << "\n";
    }
};

} // namespace nyx
