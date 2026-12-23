#include "lexer.hpp"
#include <cctype>
#include <unordered_map>

namespace atto {

static const std::unordered_map<std::string, TokenKind> kKeywords = {
    {"let",      TokenKind::KwLet},
    {"const",    TokenKind::KwConst},
    {"fn",       TokenKind::KwFn},
    {"return",   TokenKind::KwReturn},
    {"if",       TokenKind::KwIf},
    {"else",     TokenKind::KwElse},
    {"while",    TokenKind::KwWhile},
    {"for",      TokenKind::KwFor},
    {"break",    TokenKind::KwBreak},
    {"continue", TokenKind::KwContinue},
    {"struct",   TokenKind::KwStruct},
    {"import",   TokenKind::KwImport},
    {"true",     TokenKind::KwTrue},
    {"false",    TokenKind::KwFalse},
    {"int",      TokenKind::KwInt},
    {"float",    TokenKind::KwFloat},
    {"bool",     TokenKind::KwBool},
    {"string",   TokenKind::KwString},
    {"void",     TokenKind::KwVoid},
};

Lexer::Lexer(const SourceManager& source, DiagnosticEngine& diag)
    : source_(source), diag_(diag), src_(source.source()) {}

bool Lexer::is_at_end() const {
    return pos_ >= src_.size();
}

char Lexer::peek() const {
    return is_at_end() ? '\0' : src_[pos_];
}

char Lexer::peek_next() const {
    return (pos_ + 1 >= src_.size()) ? '\0' : src_[pos_ + 1];
}

char Lexer::advance() {
    char c = src_[pos_++];
    if (c == '\n') {
        ++line_;
        col_ = 1;
    } else if (c != '\r') {
        ++col_;
    }
    return c;
}

void Lexer::skip_whitespace_and_comments() {
    while (!is_at_end()) {
        char c = peek();
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            advance();
        } else if (c == '/' && peek_next() == '/') {
            while (!is_at_end() && peek() != '\n') advance();
        } else if (c == '/' && peek_next() == '*') {
            int open_line = line_;
            int open_col = col_;
            advance(); advance(); // /*
            bool closed = false;
            while (!is_at_end()) {
                if (peek() == '*' && peek_next() == '/') {
                    advance(); advance();
                    closed = true;
                    break;
                }
                advance();
            }
            if (!closed) {
                diag_.error("E1001", "lexer", open_line, open_col,
                            "Unterminated block comment.",
                            "Add a closing '*/' for this block comment.");
            }
        } else {
            break;
        }
    }
}

Token Lexer::scan_identifier() {
    size_t start = pos_ - 1;
    while (!is_at_end() && (std::isalnum(static_cast<unsigned char>(peek())) || peek() == '_')) {
        advance();
    }
    std::string text = src_.substr(start, pos_ - start);
    auto it = kKeywords.find(text);
    TokenKind kind = (it != kKeywords.end()) ? it->second : TokenKind::Identifier;
    return Token{kind, text, start_line_, start_col_};
}

Token Lexer::scan_number() {
    size_t start = pos_ - 1;
    bool is_float = false;
    while (!is_at_end() && std::isdigit(static_cast<unsigned char>(peek()))) {
        advance();
    }
    if (peek() == '.' && std::isdigit(static_cast<unsigned char>(peek_next()))) {
        is_float = true;
        advance(); // '.'
        while (!is_at_end() && std::isdigit(static_cast<unsigned char>(peek()))) {
            advance();
        }
    }
    std::string text = src_.substr(start, pos_ - start);
    return Token{is_float ? TokenKind::FloatLiteral : TokenKind::IntLiteral,
                 text, start_line_, start_col_};
}

Token Lexer::scan_string() {
    std::string value;
    bool closed = false;
    while (!is_at_end()) {
        char c = advance();
        if (c == '"') {
            closed = true;
            break;
        }
        if (c == '\\') {
            if (is_at_end()) break;
            char esc = advance();
            switch (esc) {
                case 'n':  value.push_back('\n'); break;
                case 't':  value.push_back('\t'); break;
                case 'r':  value.push_back('\r'); break;
                case '\\': value.push_back('\\'); break;
                case '"':  value.push_back('"');  break;
                default:
                    diag_.warning("W1001", "lexer", line_, col_,
                                  std::string("Unknown escape sequence '\\") + esc + "'.",
                                  "Use a standard escape sequence such as \\n, \\t, \\\\, or \\\".");
                    value.push_back(esc);
                    break;
            }
        } else if (c == '\n') {
            diag_.error("E1002", "lexer", start_line_, start_col_,
                        "Unterminated string literal before newline.",
                        "Close the string literal with '\"' or use \\n for a newline.");
            return Token{TokenKind::StringLiteral, value, start_line_, start_col_};
        } else {
            value.push_back(c);
        }
    }
    if (!closed) {
        diag_.error("E1003", "lexer", start_line_, start_col_,
                    "Unterminated string literal.",
                    "Add a closing '\"' quote.");
    }
    return Token{TokenKind::StringLiteral, value, start_line_, start_col_};
}

Token Lexer::scan_token() {
    skip_whitespace_and_comments();
    if (is_at_end()) {
        return Token{TokenKind::EndOfFile, "", line_, col_};
    }

    start_line_ = line_;
    start_col_ = col_;
    char c = advance();

    if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
        return scan_identifier();
    }
    if (std::isdigit(static_cast<unsigned char>(c))) {
        return scan_number();
    }
    if (c == '"') {
        return scan_string();
    }

    switch (c) {
        case '+': return Token{TokenKind::Plus, "+", start_line_, start_col_};
        case '-':
            if (peek() == '>') { advance(); return Token{TokenKind::Arrow, "->", start_line_, start_col_}; }
            return Token{TokenKind::Minus, "-", start_line_, start_col_};
        case '*': return Token{TokenKind::Star, "*", start_line_, start_col_};
        case '/': return Token{TokenKind::Slash, "/", start_line_, start_col_};
        case '%': return Token{TokenKind::Percent, "%", start_line_, start_col_};
        case '=':
            if (peek() == '=') { advance(); return Token{TokenKind::Equal, "==", start_line_, start_col_}; }
            return Token{TokenKind::Assign, "=", start_line_, start_col_};
        case '!':
            if (peek() == '=') { advance(); return Token{TokenKind::NotEqual, "!=", start_line_, start_col_}; }
            return Token{TokenKind::Bang, "!", start_line_, start_col_};
        case '<':
            if (peek() == '=') { advance(); return Token{TokenKind::LessEqual, "<=", start_line_, start_col_}; }
            return Token{TokenKind::Less, "<", start_line_, start_col_};
        case '>':
            if (peek() == '=') { advance(); return Token{TokenKind::GreaterEqual, ">=", start_line_, start_col_}; }
            return Token{TokenKind::Greater, ">", start_line_, start_col_};
        case '&':
            if (peek() == '&') { advance(); return Token{TokenKind::And, "&&", start_line_, start_col_}; }
            diag_.error("E1004", "lexer", start_line_, start_col_,
                        "Unexpected character '&'.",
                        "Use '&&' for logical AND.");
            return Token{TokenKind::Invalid, "&", start_line_, start_col_};
        case '|':
            if (peek() == '|') { advance(); return Token{TokenKind::Or, "||", start_line_, start_col_}; }
            diag_.error("E1005", "lexer", start_line_, start_col_,
                        "Unexpected character '|'.",
                        "Use '||' for logical OR.");
            return Token{TokenKind::Invalid, "|", start_line_, start_col_};
        case '(': return Token{TokenKind::LParen, "(", start_line_, start_col_};
        case ')': return Token{TokenKind::RParen, ")", start_line_, start_col_};
        case '{': return Token{TokenKind::LBrace, "{", start_line_, start_col_};
        case '}': return Token{TokenKind::RBrace, "}", start_line_, start_col_};
        case '[': return Token{TokenKind::LBracket, "[", start_line_, start_col_};
        case ']': return Token{TokenKind::RBracket, "]", start_line_, start_col_};
        case ',': return Token{TokenKind::Comma, ",", start_line_, start_col_};
        case ':': return Token{TokenKind::Colon, ":", start_line_, start_col_};
        case ';': return Token{TokenKind::Semicolon, ";", start_line_, start_col_};
        case '.': return Token{TokenKind::Dot, ".", start_line_, start_col_};
        default:
            diag_.error("E1006", "lexer", start_line_, start_col_,
                        std::string("Unexpected character '") + c + "'.",
                        "Remove or replace this invalid character.");
            return Token{TokenKind::Invalid, std::string(1, c), start_line_, start_col_};
    }
}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> tokens;
    while (true) {
        Token t = scan_token();
        bool done = (t.kind == TokenKind::EndOfFile);
        tokens.push_back(std::move(t));
        if (done) break;
    }
    return tokens;
}

} // namespace atto
