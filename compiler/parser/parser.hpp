#pragma once
#include <vector>
#include <memory>
#include "../lexer/token.hpp"
#include "../ast/ast.hpp"
#include "../diagnostics/diagnostics.hpp"

namespace atto {

class Parser {
public:
    Parser(const std::vector<Token>& tokens, DiagnosticEngine& diag);
    std::unique_ptr<Program> parse_program();

private:
    const Token& peek() const;
    const Token& peek_next() const;
    const Token& previous() const;
    bool is_at_end() const;
    bool check(TokenKind k) const;
    bool match(TokenKind k);
    const Token& advance();
    const Token& expect(TokenKind k, const std::string& code, const std::string& msg, const std::string& suggestion);
    void synchronize();

    TypeSpec parse_type();
    ImportDecl parse_import();
    StructDecl parse_struct();
    FnDecl parse_function();
    StmtPtr parse_statement();
    StmtPtr parse_var_decl(bool is_const, bool expect_semi = true);
    StmtPtr parse_block();
    StmtPtr parse_if();
    StmtPtr parse_while();
    StmtPtr parse_for();
    StmtPtr parse_return();
    StmtPtr parse_expr_or_assign(bool expect_semi = true);

    ExprPtr parse_expression();
    ExprPtr parse_or();
    ExprPtr parse_and();
    ExprPtr parse_equality();
    ExprPtr parse_comparison();
    ExprPtr parse_term();
    ExprPtr parse_factor();
    ExprPtr parse_unary();
    ExprPtr parse_postfix();
    ExprPtr parse_primary();

    const std::vector<Token>& tokens_;
    DiagnosticEngine& diag_;
    size_t pos_ = 0;
};

} // namespace atto
