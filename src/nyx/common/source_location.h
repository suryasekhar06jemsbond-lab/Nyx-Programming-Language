#pragma once
#include <string>
#include <cstdint>

namespace nyx {

/// Represents a location in source code (file, line, column, byte offset).
struct SourceLocation {
    std::string file;
    uint32_t line;      // 1-based
    uint32_t column;    // 1-based
    uint32_t offset;    // 0-based byte offset into source
    uint32_t length;    // length of the span in bytes

    SourceLocation()
        : line(0), column(0), offset(0), length(0) {}

    SourceLocation(const std::string& file, uint32_t line, uint32_t col,
                   uint32_t offset, uint32_t length = 1)
        : file(file), line(line), column(col), offset(offset), length(length) {}

    /// Returns true if this location points to a valid source position.
    bool isValid() const { return line > 0; }

    /// Merge two locations into a span covering both.
    SourceLocation merge(const SourceLocation& other) const {
        if (!isValid()) return other;
        if (!other.isValid()) return *this;

        SourceLocation result;
        result.file = file;
        result.line = line;
        result.column = column;
        result.offset = offset;

        uint32_t endThis = offset + length;
        uint32_t endOther = other.offset + other.length;
        uint32_t end = (endThis > endOther) ? endThis : endOther;
        uint32_t start = (offset < other.offset) ? offset : other.offset;

        if (start == other.offset) {
            result.line = other.line;
            result.column = other.column;
            result.offset = other.offset;
        }

        result.offset = start;
        result.length = end - start;
        return result;
    }

    /// Format as "file:line:col"
    std::string toString() const {
        if (!isValid()) return "<unknown>";
        std::string result;
        if (!file.empty()) {
            result += file + ":";
        }
        result += std::to_string(line) + ":" + std::to_string(column);
        return result;
    }
};

/// A range in source code defined by start and end locations.
struct SourceRange {
    SourceLocation start;
    SourceLocation end;
};

} // namespace nyx
