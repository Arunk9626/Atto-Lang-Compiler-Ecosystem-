#include "parser.hpp"
#include <cstdlib>

namespace atto {

Parser::Parser(const std::vector<Token>& tokens, DiagnosticEngine& diag)
    : tokens_(tokens), diag_(diag) {}

const Token& Parser::peek() const {
    if (pos_ >= tokens_.size()) return tokens_.back();
    return tokens_[pos_];
}

const Token& Parser::peek_next() const {
    if (pos_ + 1 >= tokens_.size()) return tokens_.back();
    return tokens_[pos_ + 1];
}

const Token& Parser::previous() const {
    if (pos_ == 0) return tokens_[0];
    return tokens_[pos_ - 1];
}

bool Parser::is_at_end() const {
    return peek().kind == TokenKind::EndOfFile;
}

bool Parser::check(TokenKind k) const {
    return !is_at_end() && peek().kind == k;
}

bool Parser::match(TokenKind k) {
    if (check(k)) {
        advance();
        return true;
    }
    return false;
}

const Token& Parser::advance() {
    if (!is_at_end()) ++pos_;
    return previous();
}

const Token& Parser::expect(TokenKind k, const std::string& code,
                            const std::string& msg, const std::string& suggestion) {
    if (check(k)) return advance();
    const Token& t = peek();
    diag_.error(code, "parser", t.line, t.column, msg, suggestion);
    return t;
}

void Parser::synchronize() {
    advance();
    while (!is_at_end()) {
        if (previous().kind == TokenKind::Semicolon) return;
        switch (peek().kind) {
            case TokenKind::KwFn:
            case TokenKind::KwStruct:
            case TokenKind::KwLet:
            case TokenKind::KwConst:
            case TokenKind::KwIf:
            case TokenKind::KwWhile:
            case TokenKind::KwFor:
            case TokenKind::KwReturn:
            case TokenKind::KwImport:
            case TokenKind::RBrace:
                return;
            default:
                advance();
        }
    }
}

TypeSpec Parser::parse_type() {
    if (match(TokenKind::LBracket)) {
        TypeSpec elem = parse_type();
        expect(TokenKind::RBracket, "E2001", "Expected ']' after array element type.",
               "Close the array type annotation, e.g. [int].");
        return TypeSpec{"array", true, elem.name};
    }
    const Token& t = peek();
    if (match(TokenKind::KwInt) || match(TokenKind::KwFloat) ||
        match(TokenKind::KwBool) || match(TokenKind::KwString) ||
        match(TokenKind::KwVoid) || match(TokenKind::Identifier)) {
        return TypeSpec{t.lexeme, false, ""};
    }
    diag_.error("E2002", "parser", t.line, t.column,
                "Expected a type name (int, float, bool, string, void, struct name, or [T]).",
                "Provide a valid AttoLang type annotation.");
    return TypeSpec{"unknown", false, ""};
}

ImportDecl Parser::parse_import() {
    const Token& kw = advance(); // import
    const Token& path = expect(TokenKind::StringLiteral, "E2003",
                               "Expected module path string after 'import'.",
                               "Example: import \"math.atto\";");
    expect(TokenKind::Semicolon, "E2004", "Expected ';' after import statement.",
           "Terminate the import statement with a semicolon ';'.");
    return ImportDecl{path.lexeme, kw.line, kw.column};
}

StructDecl Parser::parse_struct() {
    const Token& kw = advance(); // struct
    const Token& name = expect(TokenKind::Identifier, "E2005",
                               "Expected struct name after 'struct'.",
                               "Provide an identifier, e.g. struct Point { x: int; y: int; }");
    expect(TokenKind::LBrace, "E2006", "Expected '{' to begin struct body.",
           "Open the struct definition with '{'.");
    StructDecl sd;
    sd.name = name.lexeme;
    sd.line = kw.line;
    sd.col = kw.column;

    while (!check(TokenKind::RBrace) && !is_at_end()) {
        const Token& fname = expect(TokenKind::Identifier, "E2007",
                                    "Expected field name in struct definition.",
                                    "Declare fields as name: type;");
        expect(TokenKind::Colon, "E2008", "Expected ':' after struct field name.",
               "Separate field name and type with ':'.");
        TypeSpec ftype = parse_type();
        sd.fields.push_back(StructField{fname.lexeme, ftype, fname.line, fname.column});
        if (!match(TokenKind::Semicolon)) {
            match(TokenKind::Comma); // tolerate comma too
        }
    }
    expect(TokenKind::RBrace, "E2009", "Expected '}' to close struct body.",
           "Close the struct definition with '}'.");
    return sd;
}

FnDecl Parser::parse_function() {
    const Token& kw = advance(); // fn
    const Token& name = expect(TokenKind::Identifier, "E2010",
                               "Expected function name after 'fn'.",
                               "Example: fn main() -> int { return 0; }");
    expect(TokenKind::LParen, "E2011", "Expected '(' after function name.",
           "Add parameter list parentheses '()'.");
    FnDecl fn;
    fn.name = name.lexeme;
    fn.line = kw.line;
    fn.col = kw.column;

    if (!check(TokenKind::RParen)) {
        do {
            const Token& pname = expect(TokenKind::Identifier, "E2012",
                                        "Expected parameter name.",
                                        "Specify parameters as name: type.");
            expect(TokenKind::Colon, "E2013", "Expected ':' after parameter name.",
                   "Separate parameter name and type with ':'.");
            TypeSpec ptype = parse_type();
            fn.params.push_back(Param{pname.lexeme, ptype, pname.line, pname.column});
        } while (match(TokenKind::Comma));
    }
    expect(TokenKind::RParen, "E2014", "Expected ')' after parameter list.",
           "Close the parameter list with ')'.");

    if (match(TokenKind::Arrow)) {
        fn.return_type = parse_type();
    } else {
        fn.return_type = TypeSpec{"void", false, ""};
    }

    fn.body = parse_block();
    return fn;
}

StmtPtr Parser::parse_block() {
    const Token& open = expect(TokenKind::LBrace, "E2015",
                               "Expected '{' to start block.",
                               "Wrap statements inside '{' and '}'.");
    auto blk = std::make_unique<Stmt>(Stmt::Kind::Block, open.line, open.column);
    while (!check(TokenKind::RBrace) && !is_at_end()) {
        size_t before = pos_;
        StmtPtr s = parse_statement();
        if (s) blk->body.push_back(std::move(s));
        if (pos_ == before) synchronize();
    }
    expect(TokenKind::RBrace, "E2016", "Expected '}' to close block.",
           "Add a matching closing brace '}'.");
    return blk;
}

StmtPtr Parser::parse_var_decl(bool is_const, bool expect_semi) {
    const Token& kw = advance(); // let or const
    const Token& name = expect(TokenKind::Identifier, "E2017",
                               std::string("Expected variable name after '") + kw.lexeme + "'.",
                               "Provide an identifier name for the declaration.");
    auto s = std::make_unique<Stmt>(Stmt::Kind::VarDecl, kw.line, kw.column);
    s->is_const = is_const;
    s->name = name.lexeme;

    if (match(TokenKind::Colon)) {
        s->has_type_annot = true;
        s->type_annot = parse_type();
    }

    if (match(TokenKind::Assign)) {
        s->expr = parse_expression();
    } else if (is_const) {
        diag_.error("E2018", "parser", name.line, name.column,
                    "Constant '" + name.lexeme + "' must be initialized when declared.",
                    "Assign an initial value, e.g. const " + name.lexeme + ": int = 0;");
    }

    if (expect_semi) {
        expect(TokenKind::Semicolon, "E2019",
               "Missing ';' after variable declaration '" + name.lexeme + "'.",
               "Add a semicolon ';' at the end of the statement.");
    }
    return s;
}

StmtPtr Parser::parse_if() {
    const Token& kw = advance(); // if
    expect(TokenKind::LParen, "E2020", "Expected '(' after 'if'.",
           "Enclose the condition in parentheses: if (cond) { ... }");
    ExprPtr cond = parse_expression();
    expect(TokenKind::RParen, "E2021", "Expected ')' after if condition.",
           "Close the condition expression with ')'.");
    auto s = std::make_unique<Stmt>(Stmt::Kind::If, kw.line, kw.column);
    s->expr = std::move(cond);
    s->then_branch = parse_block();
    if (match(TokenKind::KwElse)) {
        if (check(TokenKind::KwIf)) {
            s->else_branch = parse_if();
        } else {
            s->else_branch = parse_block();
        }
    }
    return s;
}

StmtPtr Parser::parse_while() {
    const Token& kw = advance(); // while
    expect(TokenKind::LParen, "E2022", "Expected '(' after 'while'.",
           "Enclose the loop condition in parentheses: while (cond) { ... }");
    ExprPtr cond = parse_expression();
    expect(TokenKind::RParen, "E2023", "Expected ')' after while condition.",
           "Close the condition expression with ')'.");
    auto s = std::make_unique<Stmt>(Stmt::Kind::While, kw.line, kw.column);
    s->expr = std::move(cond);
    s->then_branch = parse_block();
    return s;
}

StmtPtr Parser::parse_for() {
    const Token& kw = advance(); // for
    expect(TokenKind::LParen, "E2024", "Expected '(' after 'for'.",
           "Use syntax: for (let i: int = 0; i < n; i = i + 1) { ... }");
    auto s = std::make_unique<Stmt>(Stmt::Kind::For, kw.line, kw.column);

    if (!check(TokenKind::Semicolon)) {
        if (check(TokenKind::KwLet)) {
            s->init_stmt = parse_var_decl(false, false);
        } else {
            s->init_stmt = parse_expr_or_assign(false);
        }
    }
    expect(TokenKind::Semicolon, "E2025", "Expected ';' after for-loop initializer.",
           "Separate the initializer, condition, and step with ';'.");

    if (!check(TokenKind::Semicolon)) {
        s->expr = parse_expression();
    }
    expect(TokenKind::Semicolon, "E2026", "Expected ';' after for-loop condition.",
           "Separate the condition and step expression with ';'.");

    if (!check(TokenKind::RParen)) {
        s->step_stmt = parse_expr_or_assign(false);
    }
    expect(TokenKind::RParen, "E2027", "Expected ')' after for-loop header.",
           "Close the for-loop header with ')'.");

    s->then_branch = parse_block();
    return s;
}

StmtPtr Parser::parse_return() {
    const Token& kw = advance(); // return
    auto s = std::make_unique<Stmt>(Stmt::Kind::Return, kw.line, kw.column);
    if (!check(TokenKind::Semicolon)) {
        s->expr = parse_expression();
    }
    expect(TokenKind::Semicolon, "E2028", "Expected ';' after return statement.",
           "Add a semicolon ';' at the end of the return statement.");
    return s;
}

StmtPtr Parser::parse_expr_or_assign(bool expect_semi) {
    int line = peek().line;
    int col = peek().column;
    ExprPtr lhs = parse_expression();

    if (match(TokenKind::Assign)) {
        ExprPtr rhs = parse_expression();
        auto s = std::make_unique<Stmt>(Stmt::Kind::Assign, line, col);
        s->target = std::move(lhs);
        s->expr = std::move(rhs);
        if (expect_semi) {
            expect(TokenKind::Semicolon, "E2029", "Missing ';' after assignment statement.",
                   "Add a semicolon ';' at the end of the assignment.");
        }
        return s;
    }

    auto s = std::make_unique<Stmt>(Stmt::Kind::ExprStmt, line, col);
    s->expr = std::move(lhs);
    if (expect_semi) {
        expect(TokenKind::Semicolon, "E2030", "Missing ';' after expression statement.",
               "Add a semicolon ';' at the end of the statement.");
    }
    return s;
}

StmtPtr Parser::parse_statement() {
    switch (peek().kind) {
        case TokenKind::KwLet:      return parse_var_decl(false, true);
        case TokenKind::KwConst:    return parse_var_decl(true, true);
        case TokenKind::LBrace:     return parse_block();
        case TokenKind::KwIf:       return parse_if();
        case TokenKind::KwWhile:    return parse_while();
        case TokenKind::KwFor:      return parse_for();
        case TokenKind::KwReturn:   return parse_return();
        case TokenKind::KwBreak: {
            Token t = advance();
            expect(TokenKind::Semicolon, "E2031", "Expected ';' after 'break'.",
                   "Add a semicolon ';' after 'break'.");
            return std::make_unique<Stmt>(Stmt::Kind::Break, t.line, t.column);
        }
        case TokenKind::KwContinue: {
            Token t = advance();
            expect(TokenKind::Semicolon, "E2032", "Expected ';' after 'continue'.",
                   "Add a semicolon ';' after 'continue'.");
            return std::make_unique<Stmt>(Stmt::Kind::Continue, t.line, t.column);
        }
        default:
            return parse_expr_or_assign(true);
    }
}

ExprPtr Parser::parse_expression() { return parse_or(); }

ExprPtr Parser::parse_or() {
    ExprPtr expr = parse_and();
    while (match(TokenKind::Or)) {
        Token op = previous();
        auto node = std::make_unique<Expr>(Expr::Kind::Binary, op.line, op.column);
        node->str_val = op.lexeme;
        node->lhs = std::move(expr);
        node->rhs = parse_and();
        expr = std::move(node);
    }
    return expr;
}

ExprPtr Parser::parse_and() {
    ExprPtr expr = parse_equality();
    while (match(TokenKind::And)) {
        Token op = previous();
        auto node = std::make_unique<Expr>(Expr::Kind::Binary, op.line, op.column);
        node->str_val = op.lexeme;
        node->lhs = std::move(expr);
        node->rhs = parse_equality();
        expr = std::move(node);
    }
    return expr;
}

ExprPtr Parser::parse_equality() {
    ExprPtr expr = parse_comparison();
    while (check(TokenKind::Equal) || check(TokenKind::NotEqual)) {
        Token op = advance();
        auto node = std::make_unique<Expr>(Expr::Kind::Binary, op.line, op.column);
        node->str_val = op.lexeme;
        node->lhs = std::move(expr);
        node->rhs = parse_comparison();
        expr = std::move(node);
    }
    return expr;
}

ExprPtr Parser::parse_comparison() {
    ExprPtr expr = parse_term();
    while (check(TokenKind::Less) || check(TokenKind::LessEqual) ||
           check(TokenKind::Greater) || check(TokenKind::GreaterEqual)) {
        Token op = advance();
        auto node = std::make_unique<Expr>(Expr::Kind::Binary, op.line, op.column);
        node->str_val = op.lexeme;
        node->lhs = std::move(expr);
        node->rhs = parse_term();
        expr = std::move(node);
    }
    return expr;
}

ExprPtr Parser::parse_term() {
    ExprPtr expr = parse_factor();
    while (check(TokenKind::Plus) || check(TokenKind::Minus)) {
        Token op = advance();
        auto node = std::make_unique<Expr>(Expr::Kind::Binary, op.line, op.column);
        node->str_val = op.lexeme;
        node->lhs = std::move(expr);
        node->rhs = parse_factor();
        expr = std::move(node);
    }
    return expr;
}

ExprPtr Parser::parse_factor() {
    ExprPtr expr = parse_unary();
    while (check(TokenKind::Star) || check(TokenKind::Slash) || check(TokenKind::Percent)) {
        Token op = advance();
        auto node = std::make_unique<Expr>(Expr::Kind::Binary, op.line, op.column);
        node->str_val = op.lexeme;
        node->lhs = std::move(expr);
        node->rhs = parse_unary();
        expr = std::move(node);
    }
    return expr;
}

ExprPtr Parser::parse_unary() {
    if (check(TokenKind::Minus) || check(TokenKind::Bang)) {
        Token op = advance();
        auto node = std::make_unique<Expr>(Expr::Kind::Unary, op.line, op.column);
        node->str_val = op.lexeme;
        node->lhs = parse_unary();
        return node;
    }
    return parse_postfix();
}

ExprPtr Parser::parse_postfix() {
    ExprPtr expr = parse_primary();
    while (true) {
        if (match(TokenKind::LParen)) {
            Token lp = previous();
            auto call = std::make_unique<Expr>(Expr::Kind::Call, lp.line, lp.column);
            call->lhs = std::move(expr);
            if (!check(TokenKind::RParen)) {
                do {
                    call->args.push_back(parse_expression());
                } while (match(TokenKind::Comma));
            }
            expect(TokenKind::RParen, "E2033", "Expected ')' after function arguments.",
                   "Close the argument list with ')'.");
            expr = std::move(call);
        } else if (match(TokenKind::Dot)) {
            Token dot = previous();
            const Token& field = expect(TokenKind::Identifier, "E2034",
                                        "Expected field name after '.'.",
                                        "Access struct fields as object.field.");
            auto mem = std::make_unique<Expr>(Expr::Kind::Member, dot.line, dot.column);
            mem->lhs = std::move(expr);
            mem->str_val = field.lexeme;
            expr = std::move(mem);
        } else if (match(TokenKind::LBracket)) {
            Token lb = previous();
            auto idx = std::make_unique<Expr>(Expr::Kind::Index, lb.line, lb.column);
            idx->lhs = std::move(expr);
            idx->rhs = parse_expression();
            expect(TokenKind::RBracket, "E2035", "Expected ']' after index expression.",
                   "Close the array subscript with ']'.");
            expr = std::move(idx);
        } else {
            break;
        }
    }
    return expr;
}

ExprPtr Parser::parse_primary() {
    const Token& t = peek();
    if (match(TokenKind::IntLiteral)) {
        auto e = std::make_unique<Expr>(Expr::Kind::IntLit, t.line, t.column);
        e->int_val = std::strtoll(t.lexeme.c_str(), nullptr, 10);
        e->str_val = t.lexeme;
        return e;
    }
    if (match(TokenKind::FloatLiteral)) {
        auto e = std::make_unique<Expr>(Expr::Kind::FloatLit, t.line, t.column);
        e->float_val = std::strtod(t.lexeme.c_str(), nullptr);
        e->str_val = t.lexeme;
        return e;
    }
    if (match(TokenKind::KwTrue)) {
        auto e = std::make_unique<Expr>(Expr::Kind::BoolLit, t.line, t.column);
        e->bool_val = true;
        e->str_val = "true";
        return e;
    }
    if (match(TokenKind::KwFalse)) {
        auto e = std::make_unique<Expr>(Expr::Kind::BoolLit, t.line, t.column);
        e->bool_val = false;
        e->str_val = "false";
        return e;
    }
    if (match(TokenKind::StringLiteral)) {
        auto e = std::make_unique<Expr>(Expr::Kind::StringLit, t.line, t.column);
        e->str_val = t.lexeme;
        return e;
    }
    if (match(TokenKind::Identifier)) {
        // Check for struct literal: StructName { field: expr, ... }
        // Only treat '{' as struct literal if it starts with `ident :` or is empty `{}`
        if (check(TokenKind::LBrace)) {
            bool looks_like_struct_lit = false;
            if (pos_ + 1 < tokens_.size()) {
                if (tokens_[pos_ + 1].kind == TokenKind::RBrace) {
                    looks_like_struct_lit = true;
                } else if (pos_ + 2 < tokens_.size() &&
                           tokens_[pos_ + 1].kind == TokenKind::Identifier &&
                           tokens_[pos_ + 2].kind == TokenKind::Colon) {
                    looks_like_struct_lit = true;
                }
            }
            if (looks_like_struct_lit) {
                advance(); // '{'
                auto sl = std::make_unique<Expr>(Expr::Kind::StructLit, t.line, t.column);
                sl->str_val = t.lexeme;
                if (!check(TokenKind::RBrace)) {
                    do {
                        const Token& fname = expect(TokenKind::Identifier, "E2036",
                                                    "Expected field name in struct literal.",
                                                    "Use syntax: Name { field: value }.");
                        expect(TokenKind::Colon, "E2037", "Expected ':' after field name in struct literal.",
                               "Separate field name and value with ':'.");
                        sl->fields.emplace_back(fname.lexeme, parse_expression());
                    } while (match(TokenKind::Comma));
                }
                expect(TokenKind::RBrace, "E2038", "Expected '}' to close struct literal.",
                       "Close the struct literal with '}'.");
                return sl;
            }
        }
        auto e = std::make_unique<Expr>(Expr::Kind::Ident, t.line, t.column);
        e->str_val = t.lexeme;
        return e;
    }
    if (match(TokenKind::LBracket)) {
        auto arr = std::make_unique<Expr>(Expr::Kind::ArrayLit, t.line, t.column);
        if (!check(TokenKind::RBracket)) {
            do {
                arr->args.push_back(parse_expression());
            } while (match(TokenKind::Comma));
        }
        expect(TokenKind::RBracket, "E2039", "Expected ']' to close array literal.",
               "Close the array literal with ']'.");
        return arr;
    }
    if (match(TokenKind::LParen)) {
        ExprPtr inner = parse_expression();
        expect(TokenKind::RParen, "E2040", "Expected ')' to close parenthesized expression.",
               "Add a closing parenthesis ')'.");
        return inner;
    }

    diag_.error("E2041", "parser", t.line, t.column,
                "Unexpected token '" + (t.lexeme.empty() ? token_kind_name(t.kind) : t.lexeme) + "' in expression.",
                "Expected a literal, identifier, array, or parenthesized expression.");
    advance();
    return std::make_unique<Expr>(Expr::Kind::IntLit, t.line, t.column);
}

std::unique_ptr<Program> Parser::parse_program() {
    auto prog = std::make_unique<Program>();
    while (!is_at_end()) {
        size_t before = pos_;
        if (check(TokenKind::KwImport)) {
            prog->imports.push_back(parse_import());
        } else if (check(TokenKind::KwStruct)) {
            prog->structs.push_back(parse_struct());
        } else if (check(TokenKind::KwFn)) {
            prog->functions.push_back(parse_function());
        } else if (check(TokenKind::KwLet)) {
            prog->globals.push_back(parse_var_decl(false, true));
        } else if (check(TokenKind::KwConst)) {
            prog->globals.push_back(parse_var_decl(true, true));
        } else {
            diag_.error("E2042", "parser", peek().line, peek().column,
                        "Unexpected top-level token '" + peek().lexeme + "'.",
                        "Top-level declarations must be 'import', 'struct', 'fn', 'let', or 'const'.");
            synchronize();
        }
        if (pos_ == before) synchronize();
    }
    return prog;
}

} // namespace atto
