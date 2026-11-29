#include "parser.hpp"
#include "node.hpp"
#include "token.hpp"

#include <format>
#include <optional>
#include <print>
#include <utility>
#include <variant>

Parser::Parser(Lexer &lexer_, bool print_info_)
    : symbol_table(), lexer(lexer_), print_info(print_info_), has_error(false), error("") {
    symbol_table.emplace_back();
}

auto Parser::parse() -> Prog::Ptr {
    Prog::Ptr return_prog = std::make_unique<Prog>();

    TokenType look_ahead = lexer.next_token(true).type;
    while (look_ahead != TokenType::Eof) {
        Decl::Ptr check_decl = decl();
        if (!check_decl) {
            return nullptr;
        }

        return_prog->decls.emplace_back(std::move(check_decl));

        look_ahead = lexer.next_token(true).type;
    }

    if (print_info) {
        std::println("Parsed Prog");
    }

    return return_prog;
}

auto Parser::make_error(std::string err, Token &tok) -> void {
    has_error = true;
    error = std::format("{} at [line {}, column {}]\n", err, tok.line, tok.column);
}

auto Parser::block_item() -> BlockStmt::Item {
    Token look_ahead = lexer.next_token(true);

    if (look_ahead.type == TokenType::Typedef || get_type(look_ahead).has_value()) {
        return decl();
    }

    return stmt();
}

// decl
auto Parser::decl() -> Decl::Ptr {
    TokenType look_ahead = lexer.next_token(true).type;

    switch (look_ahead) {
    case TokenType::Typedef:
        return type_decl();
        break;
    default:
        return var_func_decl();
        break;
    }
}

auto Parser::type_decl() -> Decl::Ptr {
    std::uint64_t line = lexer.next_token().line; // consume "typedef"

    ValType type;
    Token type_token = lexer.next_token();

    std::optional<ValType> check_type = get_type(type_token);

    if (check_type.has_value()) {
        type = check_type.value();
    }
    else {
        make_error("Expect valid type", type_token);
        return nullptr;
    }

    Token name_token = lexer.next_token();
    if (name_token.type != TokenType::Identifier) {
        make_error("Expect identifier", name_token);
        return nullptr;
    }

    Token semicolon = lexer.next_token();
    if (semicolon.type != TokenType::Semicolon) {
        make_error("Expect semicolon", semicolon);
        return nullptr;
    }

    symbol_table.back()[name_token.lexeme] = type;

    if (print_info) {
        std::println("Parsed TypeDecl");
    }

    return make_unique<TypeDecl>(type, name_token.lexeme, line);
}

auto Parser::var_func_decl() -> Decl::Ptr {
    Token type_token = lexer.next_token();
    std::optional<ValType> check_type = get_type(type_token);
    std::uint64_t line = type_token.line;

    if (!check_type) {
        make_error("Expect valid type", type_token);
        return nullptr;
    }
    ValType type = check_type.value();

    LValue::Ptr lvalue = assignable();
    if (!lvalue) {
        return nullptr;
    }

    if (lvalue->dims.empty() && lexer.next_token(true).type == TokenType::LeftParenthesis) {
        return func_decl(type, lvalue->name, line);
    }

    return var_decl(type, std::move(lvalue), line);
}

auto Parser::var_decl_default() -> VarDecl::Ptr {
    Token type_token = lexer.next_token();
    ValType type = get_type(type_token).value();
    std::uint64_t line = type_token.line;

    LValue::Ptr lvalue = assignable();
    if (!lvalue) {
        return nullptr;
    }

    return var_decl(type, std::move(lvalue), line);
}

auto Parser::var_decl(ValType type, LValue::Ptr first_lvalue, std::uint64_t line) -> VarDecl::Ptr {
    std::unique_ptr<VarDecl> return_decl = std::make_unique<VarDecl>(type, line);
    bool var_added = false;

    symbol_table.back()[first_lvalue->name] = std::nullopt;

    Token delim = lexer.next_token();
    if (delim.type == TokenType::Assign) {
        Expr::Ptr init_expr = expr(true);
        if (!init_expr) {
            return nullptr;
        }

        return_decl->vars.emplace_back(VarDecl::Var(std::move(first_lvalue), std::move(init_expr)));
        var_added = true;

        delim = lexer.next_token();
    }

    if (!var_added) {
        return_decl->vars.emplace_back(VarDecl::Var(std::move(first_lvalue), nullptr));
    }

    if (delim.type == TokenType::Semicolon) {
        if (print_info) {
            std::println("Parsed VarDecl");
        }

        return return_decl;
    }
    else if (delim.type != TokenType::Comma) {
        make_error("Expect assignment or comma or semicolon", delim);
        return nullptr;
    }

    Token look_ahead = lexer.next_token(true);
    while (look_ahead.type != TokenType::Semicolon) {
        var_added = false;

        LValue::Ptr lvalue = assignable();
        if (!lvalue) {
            return nullptr;
        }

        symbol_table.back()[lvalue->name] = std::nullopt;

        look_ahead = lexer.next_token();
        if (look_ahead.type == TokenType::Assign) {
            Expr::Ptr init_expr = expr(true);
            if (!init_expr) {
                return nullptr;
            }

            return_decl->vars.emplace_back(VarDecl::Var(std::move(lvalue), std::move(init_expr)));
            var_added = true;

            look_ahead = lexer.next_token();
        }

        if (!var_added) {
            return_decl->vars.emplace_back(VarDecl::Var(std::move(lvalue), nullptr));
        }

        if (look_ahead.type != TokenType::Comma && look_ahead.type != TokenType::Semicolon) {
            make_error("Expect assignment or comma or semicolon", delim);
            return nullptr;
        }
    }

    if (print_info) {
        std::println("Parsed VarDecl");
    }

    return return_decl;
}

auto Parser::func_decl(ValType type, std::string_view name, std::uint64_t line) -> Decl::Ptr {
    Token lparen = lexer.next_token();

    if (symbol_table.size() > 1) {
        make_error("Function definition is only allowed for global scope", lparen);
        return nullptr;
    }

    std::unique_ptr<FuncDecl> return_decl = std::make_unique<FuncDecl>(type, name, line);

    Token look_ahead = lexer.next_token(true);

    while (look_ahead.type != TokenType::RightParenthesis) {
        Token param_type_token = lexer.next_token();

        if (param_type_token.type == TokenType::Void && !return_decl->params.empty()) {
            make_error("Function signature cannot mix regular types and void", param_type_token);
            return nullptr;
        }
        else if (param_type_token.type == TokenType::Void) {
            break;
        }

        std::optional<ValType> param_type = get_type(param_type_token);
        if (!param_type) {
            make_error("Expect valid type", param_type_token);
            return nullptr;
        }

        LValue::Ptr lvalue = assignable();
        if (!lvalue) {
            return nullptr;
        }

        look_ahead = lexer.next_token();
        if (look_ahead.type != TokenType::Comma && look_ahead.type != TokenType::RightParenthesis) {
            make_error("Expect comma or right parenthesis", look_ahead);
            return nullptr;
        }

        return_decl->params.emplace_back(FuncDecl::Param(param_type.value(), std::move(lvalue)));

        if (print_info) {
            std::println("Parsed Param");
        }
    }

    if (return_decl->params.empty()) {
        Token rparen = lexer.next_token();
        if (rparen.type != TokenType::RightParenthesis) {
            make_error("Expect right parenthesis", rparen);
            return nullptr;
        }
    }

    Token lbrace = lexer.next_token(true);
    if (lbrace.type != TokenType::LeftBrace) {
        make_error("Expect left brace", lbrace);
        return nullptr;
    }

    BlockStmt::Ptr body = block_stmt();
    if (!body) {
        return nullptr;
    }

    return_decl->body = std::move(body);

    if (print_info) {
        std::println("Parsed FuncDecl");
    }

    return return_decl;
}

auto Parser::get_type(Token token) -> std::optional<ValType> {
    if (token.type == TokenType::Void) {
        return ValType::Void;
    }

    if (token.type == TokenType::Int) {
        return ValType::Int;
    }

    if (token.type == TokenType::Float) {
        return ValType::Flt;
    }

    if (token.type != TokenType::Identifier) {
        return std::nullopt;
    }

    for (std::size_t i = symbol_table.size(); i > 0; i--) {
        auto iter = symbol_table[i - 1].find(token.lexeme);

        if (iter != symbol_table[i - 1].end()) {
            return iter->second;
        }
    }

    return std::nullopt;
}

// stmt
auto Parser::stmt() -> Stmt::Ptr {
    TokenType look_ahead = lexer.next_token(true).type;

    switch (look_ahead) {
    case TokenType::LeftBrace:
        return block_stmt();
        break;
    case TokenType::If:
        return if_stmt();
        break;
    case TokenType::For:
        return for_stmt();
        break;
    case TokenType::While:
        return while_stmt();
        break;
    case TokenType::Return:
        return return_stmt();
        break;
    default:
        return expr_stmt();
        break;
    }
}

auto Parser::block_stmt() -> BlockStmt::Ptr {
    std::uint64_t line = lexer.next_token().line; // consume "{"

    BlockStmt::Ptr block = std::make_unique<BlockStmt>(line);

    symbol_table.emplace_back();
    TokenType look_ahead = lexer.next_token(true).type;

    while (look_ahead != TokenType::RightBrace) {
        while (look_ahead == TokenType::Semicolon) {
            lexer.next_token();
            look_ahead = lexer.next_token(true).type;
        }

        if (look_ahead == TokenType::RightBrace) {
            break;
        }

        BlockStmt::Item item = block_item();
        if (std::visit([](const auto &ptr) { return !ptr; }, item)) {
            return nullptr;
        }

        block->items.emplace_back(std::move(item));

        look_ahead = lexer.next_token(true).type;
    }

    lexer.next_token(); // consume "}"

    symbol_table.pop_back();

    if (print_info) {
        std::println("Parsed BlockStmt");
    }

    return block;
}

auto Parser::expr_stmt() -> Stmt::Ptr {
    std::uint64_t line = lexer.next_token(true).line;

    Expr::Ptr return_expr = expr();
    if (!return_expr) {
        return nullptr;
    }

    Token semicolon = lexer.next_token();
    if (semicolon.type != TokenType::Semicolon) {
        make_error("Expect semicolon", semicolon);
        return nullptr;
    }

    if (print_info) {
        std::println("Parsed ExprStmt");
    }

    return std::make_unique<ExprStmt>(std::move(return_expr), line);
}

auto Parser::if_stmt() -> Stmt::Ptr {
    std::uint64_t line = lexer.next_token().line; // consume "if"

    Token lparen = lexer.next_token();
    if (lparen.type != TokenType::LeftParenthesis) {
        make_error("Expect left parenthesis", lparen);
        return nullptr;
    }

    Expr::Ptr cond = expr();
    if (!cond) {
        return nullptr;
    }

    Token rparen = lexer.next_token();
    if (rparen.type != TokenType::RightParenthesis) {
        make_error("Expect right parenthesis", rparen);
        return nullptr;
    }

    Stmt::Ptr if_body = stmt();
    if (!if_body) {
        return nullptr;
    }

    if (lexer.next_token(true).type != TokenType::Else) {
        if (print_info) {
            std::println("Parsed IfStmt");
        }

        return std::make_unique<IfStmt>(std::move(cond), std::move(if_body), nullptr, line);
    }

    lexer.next_token(); // consume "else"

    Stmt::Ptr else_body = stmt();
    if (!else_body) {
        return nullptr;
    }

    if (print_info) {
        std::println("Parsed IfStmt");
    }

    return std::make_unique<IfStmt>(std::move(cond), std::move(if_body), std::move(else_body),
                                    line);
}

auto Parser::for_stmt() -> Stmt::Ptr {
    std::uint64_t line = lexer.next_token().line; // consume "for"

    Token lparen = lexer.next_token();
    if (lparen.type != TokenType::LeftParenthesis) {
        make_error("Expect left parenthesis", lparen);
        return nullptr;
    }

    ForStmt::Init init;

    Token init_start = lexer.next_token(true);
    if (init_start.type == TokenType::Semicolon) {
        lexer.next_token(); // consume ";"

        init = std::monostate();
    }
    else if (get_type(init_start).has_value()) {
        VarDecl::Ptr check_init = var_decl_default();
        if (!check_init) {
            return nullptr;
        }

        init = std::move(check_init);
    }
    else {
        Expr::Ptr check_init = expr();
        if (!check_init) {
            return nullptr;
        }

        Token semicolon = lexer.next_token();
        if (semicolon.type != TokenType::Semicolon) {
            make_error("Expect semicolon", semicolon);
            return nullptr;
        }

        init = std::move(check_init);
    }

    Expr::Ptr cond;

    Token cond_start = lexer.next_token(true);
    if (cond_start.type == TokenType::Semicolon) {
        lexer.next_token(); // consume ";"

        cond = nullptr;
    }
    else {
        cond = expr();
        if (!cond) {
            return nullptr;
        }

        Token semicolon = lexer.next_token();
        if (semicolon.type != TokenType::Semicolon) {
            make_error("Expect semicolon", semicolon);
            return nullptr;
        }
    }

    Expr::Ptr iter;

    Token iter_start = lexer.next_token(true);
    if (iter_start.type == TokenType::RightParenthesis) {
        lexer.next_token(); // consume ")"

        iter = nullptr;
    }
    else {
        iter = expr();
        if (!iter) {
            return nullptr;
        }

        Token rparen = lexer.next_token();
        if (rparen.type != TokenType::RightParenthesis) {
            make_error("Expect right parenthesis", rparen);
            return nullptr;
        }
    }

    Stmt::Ptr body = stmt();
    if (!body) {
        return nullptr;
    }

    if (print_info) {
        std::println("Parsed ForStmt");
    }

    return std::make_unique<ForStmt>(std::move(init), std::move(cond), std::move(iter),
                                     std::move(body), line);
}

auto Parser::while_stmt() -> Stmt::Ptr {
    std::uint64_t line = lexer.next_token().line; // consume "while"

    Token lparen = lexer.next_token();
    if (lparen.type != TokenType::LeftParenthesis) {
        make_error("Expect left parenthesis", lparen);
        return nullptr;
    }

    Expr::Ptr cond = expr();
    if (!cond) {
        return nullptr;
    }

    Token rparen = lexer.next_token();
    if (rparen.type != TokenType::RightParenthesis) {
        make_error("Expect right parenthesis", rparen);
        return nullptr;
    }

    Stmt::Ptr body = stmt();
    if (!body) {
        return nullptr;
    }

    if (print_info) {
        std::println("Parsed WhileStmt");
    }

    return std::make_unique<WhileStmt>(std::move(cond), std::move(body), line);
}

auto Parser::return_stmt() -> Stmt::Ptr {
    std::uint64_t line = lexer.next_token().line; // consume "return"

    if (lexer.next_token(true).type == TokenType::Semicolon) {
        lexer.next_token(); // consume ";"

        if (print_info) {
            std::println("Parsed ReturnStmt");
        }

        return std::make_unique<ReturnStmt>(nullptr, line);
    }

    Expr::Ptr return_expr = expr();
    if (!return_expr) {
        return nullptr;
    }

    Token semicolon = lexer.next_token();
    if (semicolon.type != TokenType::Semicolon) {
        make_error("Expect semicolon", semicolon);
        return nullptr;
    }

    if (print_info) {
        std::println("Parsed ReturnStmt");
    }

    return std::make_unique<ReturnStmt>(std::move(return_expr), line);
}

// expr
auto Parser::expr(bool is_in_list) -> Expr::Ptr {
    return expr_bp(0, is_in_list);
}

auto Parser::assignable() -> LValue::Ptr {
    Expr::Ptr lvalue = expr_bp(110);

    if (!lvalue) {
        return nullptr;
    }

    return LValue::Ptr(static_cast<LValue *>(lvalue.release()));
}

auto Parser::expr_bp(std::uint64_t min_bp, bool is_in_list) -> Expr::Ptr {
    Expr::Ptr return_expr;
    Token tok = lexer.next_token();

    if (tok.type == TokenType::LeftParenthesis) {
        std::optional<Expr::Ptr> paren_expr = expr();

        if (!paren_expr.has_value()) {
            return nullptr;
        }

        Token rparen = lexer.next_token();
        if (rparen.type != TokenType::RightParenthesis) {
            make_error("Expect right parenthesis", rparen);
            return nullptr;
        }

        return_expr = std::move(paren_expr.value());
    }
    else if (tok.is_oper()) {
        std::uint64_t line = tok.line;

        std::optional<std::uint64_t> result = prefix_bp(op_type_convert(tok.type));
        if (!result.has_value()) {
            make_error("Expect prefix operator", tok);
            return nullptr;
        }

        std::optional<Expr::Ptr> rhs = expr_bp(result.value(), is_in_list);
        if (!rhs.has_value()) {
            return nullptr;
        }

        if (print_info) {
            std::println("Parsed UnaryExpr");
        }

        return_expr =
            std::make_unique<UnaryExpr>(op_type_convert(tok.type), std::move(rhs.value()), line);
    }
    else if (tok.is_value()) {
        std::uint64_t line = tok.line;

        switch (tok.type) {
        case TokenType::String:
            if (print_info) {
                std::println("Parsed ConstExpr");
            }

            return_expr = std::make_unique<ConstExpr>(ValType::Str, tok.lexeme, line);
            break;
        case TokenType::Integer:
            if (print_info) {
                std::println("Parsed ConstExpr");
            }

            return_expr = std::make_unique<ConstExpr>(ValType::Int, tok.lexeme, line);
            break;
        case TokenType::Floating:
            if (print_info) {
                std::println("Parsed ConstExpr");
            }

            return_expr = std::make_unique<ConstExpr>(ValType::Flt, tok.lexeme, line);
            break;
        case TokenType::Identifier:
            if (print_info) {
                std::println("Parsed LValue");
            }

            return_expr = std::make_unique<LValue>(tok.lexeme, line);
            break;
        default:
            // unreachable
        }
    }
    else {
        make_error("Expect identifier or constant", tok);
        return nullptr;
    }

    while (true) {
        Token op = lexer.next_token(true);
        std::uint64_t line = op.line;

        if (op.is_delim() || (is_in_list && op.type == TokenType::Comma)) {
            break;
        }
        else if (!op.is_oper()) {
            make_error("Expect infix operator", op);
            return nullptr;
        }

        auto bp_result = infix_bp(op_type_convert(op.type));
        if (!bp_result.has_value()) {
            make_error("Expect infix operator", op);
            return nullptr;
        }

        auto [l_bp, r_bp] = bp_result.value();
        if (l_bp < min_bp) {
            break;
        }

        lexer.next_token();

        if (try_index(op, return_expr)) {
            continue;
        }
        else if (has_error) {
            return nullptr;
        }

        if (try_func(op, return_expr, line)) {
            continue;
        }
        else if (has_error) {
            return nullptr;
        }

        std::optional<Expr::Ptr> rhs = expr_bp(r_bp, is_in_list);
        if (!rhs.has_value()) {
            return nullptr;
        }

        if (print_info) {
            std::println("Parsed BinExpr");
        }

        return_expr = std::make_unique<BinExpr>(op_type_convert(op.type), std::move(return_expr),
                                                std::move(rhs.value()), line);
    }

    return return_expr;
}

auto Parser::try_index(Token &op, Expr::Ptr &lhs) -> bool {
    if (op_type_convert(op.type) != OpType::Brk) {
        return false;
    }

    LValue *lvalue = dynamic_cast<LValue *>(lhs.get());

    if (lvalue == nullptr) {
        make_error("Expect indexable", op);
        return false;
    }

    if (lexer.next_token(true).type == TokenType::RightBracket) {
        lexer.next_token();
        lvalue->dims.emplace_back(nullptr);

        if (print_info) {
            std::println("Parsed Dim/Index");
        }

        return true;
    }

    std::optional<Expr::Ptr> index = expr();
    if (!index.has_value()) {
        return false;
    }

    Token rbracket = lexer.next_token();
    if (rbracket.type != TokenType::RightBracket) {
        make_error("Expect right bracket", rbracket);
        return false;
    }

    lvalue->dims.emplace_back(std::move(index.value()));

    if (print_info) {
        std::println("Parsed Dim/Index");
    }

    return true;
}

auto Parser::try_func(Token &op, Expr::Ptr &lhs, std::uint64_t line) -> bool {
    if (op_type_convert(op.type) != OpType::Prn) {
        return false;
    }

    LValue *lvalue = dynamic_cast<LValue *>(lhs.get());

    if (lvalue == nullptr || !lvalue->dims.empty()) {
        make_error("Expect callable", op);
        return false;
    }

    lhs = std::make_unique<FuncExpr>(lvalue->name, line);

    if (lexer.next_token(true).type == TokenType::RightParenthesis) {
        lexer.next_token();

        if (print_info) {
            std::println("Parsed FuncExpr");
        }

        return true;
    }

    while (true) {
        std::optional<Expr::Ptr> arg = expr(true);
        if (!arg.has_value()) {
            return false;
        }

        Token delim = lexer.next_token();
        if (delim.type == TokenType::Comma) {
            static_cast<FuncExpr *>(lhs.get())->args.emplace_back(std::move(arg.value()));

            if (print_info) {
                std::println("Parsed Arg");
            }

            continue;
        }
        else if (delim.type == TokenType::RightParenthesis) {
            static_cast<FuncExpr *>(lhs.get())->args.emplace_back(std::move(arg.value()));

            if (print_info) {
                std::println("Parsed Arg");
            }

            break;
        }

        make_error("Expect comma or right parenthesis", delim);
        return false;
    }

    if (print_info) {
        std::println("Parsed FuncExpr");
    }

    return true;
}

constexpr auto Parser::infix_bp(OpType op)
    -> std::optional<std::pair<std::uint64_t, std::uint64_t>> {
    switch (op) {
    case OpType::Cma:
        return std::make_pair(10, 11);
        break;
    case OpType::Mov:
        return std::make_pair(21, 20);
        break;
    case OpType::Or:
        return std::make_pair(30, 31);
        break;
    case OpType::And:
        return std::make_pair(40, 41);
        break;
    case OpType::Eq:
    case OpType::Neq:
        return std::make_pair(50, 51);
        break;
    case OpType::Lt:
    case OpType::Gt:
    case OpType::Leq:
    case OpType::Geq:
        return std::make_pair(60, 61);
        break;
    case OpType::Add:
    case OpType::Sub:
        return std::make_pair(70, 71);
        break;
    case OpType::Mul:
    case OpType::Div:
        return std::make_pair(80, 81);
        break;
    case OpType::Prn:
        return std::make_pair(100, 101);
        break;
    case OpType::Brk:
        return std::make_pair(110, 111);
        break;
    default:
    }

    return std::nullopt;
}

constexpr auto Parser::prefix_bp(OpType op) -> std::optional<std::uint64_t> {
    switch (op) {
    case OpType::Add:
    case OpType::Sub:
    case OpType::Not:
        return 90;
    default:
    }

    return std::nullopt;
}