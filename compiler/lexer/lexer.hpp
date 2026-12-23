#pragma once
#include <vector>
#include <string>
#include "token.hpp"
#include "../diagnostics/diagnostics.hpp"

namespace atto {

class Lexer {
public:
    Lexer(const SourceManager& source, DiagnosticEngine& diag);
    std::vector<Token> tokenize();

private:
    bool is_at_end() const;
    char peek() const;
    char peek_next() const;
    char advance();
    void skip_whitespace_and_comments();
    Token scan_token();
    Token scan_identifier();
    Token scan_number();
    Token scan_string();

    const SourceManager& source_;
    DiagnosticEngine& diag_;
    const std::string& src_;
    size_t pos_ = 0;
    int line_ = 1;
    int col_ = 1;
    int start_line_ = 1;
    int start_col_ = 1;
};

} // namespace atto
