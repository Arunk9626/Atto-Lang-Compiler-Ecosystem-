#pragma once
#include <string>
#include <sstream>
#include "../common/json_util.hpp"

namespace atto {

enum class TokenKind {
    // End / Invalid
    EndOfFile,
    Invalid,

    // Identifiers & literals
    Identifier,
    IntLiteral,
    FloatLiteral,
    StringLiteral,
    BoolLiteral,

    // Keywords
    KwLet,
    KwConst,
    KwFn,
    KwReturn,
    KwIf,
    KwElse,
    KwWhile,
    KwFor,
    KwBreak,
    KwContinue,
    KwStruct,
    KwImport,
    KwTrue,
    KwFalse,

    // Built-in types
    KwInt,
    KwFloat,
    KwBool,
    KwString,
    KwVoid,

    // Operators
    Plus,
    Minus,
    Star,
    Slash,
    Percent,
    Assign,
    Equal,
    NotEqual,
    Less,
    LessEqual,
    Greater,
    GreaterEqual,
    And,
    Or,
    Bang,
    Arrow, // ->

    // Delimiters
    LParen,
    RParen,
    LBrace,
    RBrace,
    LBracket,
    RBracket,
    Comma,
    Colon,
    Semicolon,
    Dot
};

inline const char* token_kind_name(TokenKind k) {
    switch (k) {
        case TokenKind::EndOfFile:     return "EOF";
        case TokenKind::Invalid:       return "INVALID";
        case TokenKind::Identifier:    return "IDENT";
        case TokenKind::IntLiteral:    return "INT";
        case TokenKind::FloatLiteral:  return "FLOAT";
        case TokenKind::StringLiteral: return "STRING";
        case TokenKind::BoolLiteral:   return "BOOL";
        case TokenKind::KwLet:         return "KW_LET";
        case TokenKind::KwConst:       return "KW_CONST";
        case TokenKind::KwFn:          return "KW_FN";
        case TokenKind::KwReturn:      return "KW_RETURN";
        case TokenKind::KwIf:          return "KW_IF";
        case TokenKind::KwElse:        return "KW_ELSE";
        case TokenKind::KwWhile:       return "KW_WHILE";
        case TokenKind::KwFor:         return "KW_FOR";
        case TokenKind::KwBreak:       return "KW_BREAK";
        case TokenKind::KwContinue:    return "KW_CONTINUE";
        case TokenKind::KwStruct:      return "KW_STRUCT";
        case TokenKind::KwImport:      return "KW_IMPORT";
        case TokenKind::KwTrue:        return "KW_TRUE";
        case TokenKind::KwFalse:       return "KW_FALSE";
        case TokenKind::KwInt:         return "TYPE_INT";
        case TokenKind::KwFloat:       return "TYPE_FLOAT";
        case TokenKind::KwBool:        return "TYPE_BOOL";
        case TokenKind::KwString:      return "TYPE_STRING";
        case TokenKind::KwVoid:        return "TYPE_VOID";
        case TokenKind::Plus:          return "PLUS";
        case TokenKind::Minus:         return "MINUS";
        case TokenKind::Star:          return "STAR";
        case TokenKind::Slash:         return "SLASH";
        case TokenKind::Percent:       return "PERCENT";
        case TokenKind::Assign:        return "ASSIGN";
        case TokenKind::Equal:         return "EQ";
        case TokenKind::NotEqual:      return "NEQ";
        case TokenKind::Less:          return "LT";
        case TokenKind::LessEqual:     return "LTE";
        case TokenKind::Greater:       return "GT";
        case TokenKind::GreaterEqual:  return "GTE";
        case TokenKind::And:           return "AND";
        case TokenKind::Or:            return "OR";
        case TokenKind::Bang:          return "BANG";
        case TokenKind::Arrow:         return "ARROW";
        case TokenKind::LParen:        return "LPAREN";
        case TokenKind::RParen:        return "RPAREN";
        case TokenKind::LBrace:        return "LBRACE";
        case TokenKind::RBrace:        return "RBRACE";
        case TokenKind::LBracket:      return "LBRACKET";
        case TokenKind::RBracket:      return "RBRACKET";
        case TokenKind::Comma:         return "COMMA";
        case TokenKind::Colon:         return "COLON";
        case TokenKind::Semicolon:     return "SEMICOLON";
        case TokenKind::Dot:           return "DOT";
    }
    return "UNKNOWN";
}

struct Token {
    TokenKind kind = TokenKind::EndOfFile;
    std::string lexeme;
    int line = 1;
    int column = 1;

    std::string to_json() const {
        std::ostringstream out;
        out << "{"
            << "\"kind\":" << json_str(token_kind_name(kind)) << ","
            << "\"lexeme\":" << json_str(lexeme) << ","
            << "\"line\":" << line << ","
            << "\"column\":" << column
            << "}";
        return out.str();
    }
};

} // namespace atto
