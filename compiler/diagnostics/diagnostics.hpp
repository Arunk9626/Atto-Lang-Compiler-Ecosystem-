#pragma once
#include <string>
#include <vector>
#include <sstream>
#include <algorithm>
#include "../common/json_util.hpp"

namespace atto {

enum class DiagnosticSeverity {
    Note,
    Warning,
    Error
};

inline std::string severity_to_string(DiagnosticSeverity sev) {
    switch (sev) {
        case DiagnosticSeverity::Note:    return "note";
        case DiagnosticSeverity::Warning: return "warning";
        case DiagnosticSeverity::Error:   return "error";
    }
    return "error";
}

struct Diagnostic {
    std::string code;
    DiagnosticSeverity severity = DiagnosticSeverity::Error;
    std::string stage; // lexer, parser, semantic, ir, codegen, runtime
    std::string file;
    int line = 1;
    int column = 1;
    std::string message;
    std::string source_line;
    std::string suggestion;

    std::string format_text() const {
        std::ostringstream out;
        out << "AttoLang Compiler " << (severity == DiagnosticSeverity::Error ? "Error" :
               severity == DiagnosticSeverity::Warning ? "Warning" : "Note")
            << " [" << code << "]\n\n";
        out << (severity == DiagnosticSeverity::Error ? "Error: " :
               severity == DiagnosticSeverity::Warning ? "Warning: " : "Note: ")
            << message << "\n\n";
        out << "File: " << file << "\n";
        out << "Line: " << line << "\n";
        out << "Column: " << column << "\n";
        if (!source_line.empty()) {
            out << "\n  " << line << " | " << source_line << "\n";
            out << "    | ";
            int pad = std::max(0, column - 1);
            for (int i = 0; i < pad; ++i) {
                out << (i < static_cast<int>(source_line.size()) && source_line[i] == '\t' ? '\t' : ' ');
            }
            out << "^\n";
        }
        if (!suggestion.empty()) {
            out << "\nSuggestion:\n" << suggestion << "\n";
        }
        return out.str();
    }

    std::string to_json() const {
        std::ostringstream out;
        out << "{"
            << "\"code\":" << json_str(code) << ","
            << "\"severity\":" << json_str(severity_to_string(severity)) << ","
            << "\"stage\":" << json_str(stage) << ","
            << "\"file\":" << json_str(file) << ","
            << "\"line\":" << line << ","
            << "\"column\":" << column << ","
            << "\"message\":" << json_str(message) << ","
            << "\"sourceLine\":" << json_str(source_line) << ","
            << "\"suggestion\":" << json_str(suggestion)
            << "}";
        return out.str();
    }
};

class SourceManager {
public:
    SourceManager() = default;
    SourceManager(std::string filename, std::string source)
        : filename_(std::move(filename)), source_(std::move(source)) {
        split_lines();
    }

    const std::string& filename() const { return filename_; }
    const std::string& source() const { return source_; }
    int line_count() const { return static_cast<int>(lines_.size()); }

    std::string get_line(int one_based_line) const {
        if (one_based_line < 1 || one_based_line > static_cast<int>(lines_.size())) {
            return "";
        }
        return lines_[static_cast<size_t>(one_based_line - 1)];
    }

private:
    void split_lines() {
        lines_.clear();
        std::string cur;
        for (char c : source_) {
            if (c == '\r') continue;
            if (c == '\n') {
                lines_.push_back(cur);
                cur.clear();
            } else {
                cur.push_back(c);
            }
        }
        lines_.push_back(cur);
    }

    std::string filename_;
    std::string source_;
    std::vector<std::string> lines_;
};

class DiagnosticEngine {
public:
    explicit DiagnosticEngine(const SourceManager* sm = nullptr) : sm_(sm) {}

    void set_source(const SourceManager* sm) { sm_ = sm; }

    void report(DiagnosticSeverity sev,
                const std::string& code,
                const std::string& stage,
                int line,
                int col,
                const std::string& message,
                const std::string& suggestion = "") {
        Diagnostic d;
        d.code = code;
        d.severity = sev;
        d.stage = stage;
        d.file = sm_ ? sm_->filename() : "<input>";
        d.line = line > 0 ? line : 1;
        d.column = col > 0 ? col : 1;
        d.message = message;
        d.source_line = sm_ ? sm_->get_line(d.line) : "";
        d.suggestion = suggestion;
        diagnostics_.push_back(std::move(d));
    }

    void error(const std::string& code, const std::string& stage, int line, int col,
               const std::string& msg, const std::string& suggestion = "") {
        report(DiagnosticSeverity::Error, code, stage, line, col, msg, suggestion);
    }

    void warning(const std::string& code, const std::string& stage, int line, int col,
                 const std::string& msg, const std::string& suggestion = "") {
        report(DiagnosticSeverity::Warning, code, stage, line, col, msg, suggestion);
    }

    bool has_errors() const {
        for (const auto& d : diagnostics_) {
            if (d.severity == DiagnosticSeverity::Error) return true;
        }
        return false;
    }

    int error_count() const {
        int c = 0;
        for (const auto& d : diagnostics_) if (d.severity == DiagnosticSeverity::Error) ++c;
        return c;
    }

    int warning_count() const {
        int c = 0;
        for (const auto& d : diagnostics_) if (d.severity == DiagnosticSeverity::Warning) ++c;
        return c;
    }

    const std::vector<Diagnostic>& all() const { return diagnostics_; }

    std::string to_json() const {
        std::ostringstream out;
        out << "[";
        for (size_t i = 0; i < diagnostics_.size(); ++i) {
            if (i > 0) out << ",";
            out << diagnostics_[i].to_json();
        }
        out << "]";
        return out.str();
    }

private:
    const SourceManager* sm_ = nullptr;
    std::vector<Diagnostic> diagnostics_;
};

} // namespace atto
