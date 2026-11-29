#include "node.hpp"

#include <print>
#include <string>
#include <string_view>
#include <utility>

auto op_type_convert(TokenType tok_type) -> OpType {
    switch (tok_type) {
    case TokenType::Plus:
        return OpType::Add;
        break;
    case TokenType::Minus:
        return OpType::Sub;
        break;
    case TokenType::Multiply:
        return OpType::Mul;
        break;
    case TokenType::Divide:
        return OpType::Div;
        break;
    case TokenType::Lesser:
        return OpType::Lt;
        break;
    case TokenType::Greater:
        return OpType::Gt;
        break;
    case TokenType::LesserEqual:
        return OpType::Leq;
        break;
    case TokenType::GreaterEqual:
        return OpType::Geq;
        break;
    case TokenType::Equal:
        return OpType::Eq;
        break;
    case TokenType::NotEqual:
        return OpType::Neq;
        break;
    case TokenType::LogicalOr:
        return OpType::Or;
        break;
    case TokenType::LogicalAnd:
        return OpType::And;
        break;
    case TokenType::LogicalNot:
        return OpType::Not;
        break;
    case TokenType::Assign:
        return OpType::Mov;
        break;
    case TokenType::LeftBracket:
        return OpType::Brk;
        break;
    case TokenType::LeftParenthesis:
        return OpType::Prn;
        break;
    case TokenType::Comma:
        return OpType::Cma;
        break;
    default:
    }

    // unreachable
    return OpType::Mov;
}

constexpr auto val_type_to_string(ValType val_type) -> std::string_view {
    switch (val_type) {
    case ValType::Void:
        return "Void";
        break;
    case ValType::Flt:
        return "Float";
        break;
    case ValType::Int:
        return "Int";
        break;
    case ValType::Str:
        return "String";
        break;
    }
}

auto op_type_to_string(OpType op_type) -> std::string_view {
    switch (op_type) {
    case OpType::Add:
        return "+";
        break;
    case OpType::Sub:
        return "-";
        break;
    case OpType::Mul:
        return "*";
        break;
    case OpType::Div:
        return "/";
        break;
    case OpType::Lt:
        return "<";
        break;
    case OpType::Gt:
        return ">";
        break;
    case OpType::Leq:
        return "<=";
        break;
    case OpType::Geq:
        return ">=";
        break;
    case OpType::Eq:
        return "==";
        break;
    case OpType::Neq:
        return "!=";
        break;
    case OpType::Or:
        return "||";
        break;
    case OpType::And:
        return "&&";
        break;
    case OpType::Not:
        return "!";
        break;
    case OpType::Mov:
        return "=";
        break;
    case OpType::Brk:
        return "[]";
        break;
    case OpType::Prn:
        return "()";
        break;
    case OpType::Cma:
        return ",";
        break;
    }
}

Prog::Prog() : decls{} { }

Decl::Decl(DeclType type_, std::uint64_t line_) : decl_type(type_), line(line_) { }

Stmt::Stmt(StmtType type_, std::uint64_t line_) : stmt_type(type_), line(line_) { }

Expr::Expr(ExprType type_, std::uint64_t line_) : expr_type(type_), line(line_) { }

TypeDecl::TypeDecl(ValType type_, std::string_view name_, std::uint64_t line_)
    : Decl(DeclType::Type, line_), type(type_), name(name_) { }

VarDecl::VarDecl(ValType type_, std::uint64_t line_)
    : Decl(DeclType::Var, line_), type(type_), vars{} { }

VarDecl::Var::Var(LValue::Ptr lvalue_, Expr::Ptr expr_)
    : lvalue(std::move(lvalue_)), expr(std::move(expr_)) { }

FuncDecl::FuncDecl(ValType type_, std::string_view name_, std::uint64_t line_)
    : Decl(DeclType::Func, line_), type(type_), name(name_), params{}, body(nullptr) { }

FuncDecl::Param::Param(ValType type_, LValue::Ptr lvalue_)
    : type(type_), lvalue(std::move(lvalue_)) { }

ExprStmt::ExprStmt(Expr::Ptr expr_, std::uint64_t line_)
    : Stmt(StmtType::Expr, line_), expr(std::move(expr_)) { }

BlockStmt::BlockStmt(std::uint64_t line_) : Stmt(StmtType::Block, line_), items{} { }

IfStmt::IfStmt(Expr::Ptr cond_, Stmt::Ptr if_branch_, Stmt::Ptr else_branch_, std::uint64_t line_)
    : Stmt(StmtType::If, line_), cond(std::move(cond_)), if_branch(std::move(if_branch_)),
      else_branch(std::move(else_branch_)) { }

ForStmt::ForStmt(ForStmt::Init init_, Expr::Ptr cond_, Expr::Ptr iter_, Stmt::Ptr stmt_,
                 std::uint64_t line_)
    : Stmt(StmtType::For, line_), init(std::move(init_)), cond(std::move(cond_)),
      iter(std::move(iter_)), stmt(std::move(stmt_)) { }

WhileStmt::WhileStmt(Expr::Ptr cond_, Stmt::Ptr stmt_, std::uint64_t line_)
    : Stmt(StmtType::While, line_), cond(std::move(cond_)), stmt(std::move(stmt_)) { }

ReturnStmt::ReturnStmt(Expr::Ptr expr_, std::uint64_t line_)
    : Stmt(StmtType::Return, line_), expr(std::move(expr_)) { }

LValue::LValue(std::string_view name_, std::uint64_t line_)
    : Expr(ExprType::LValue, line_), name(name_), dims{} { }

ConstExpr::ConstExpr(ValType type_, std::string_view value_, std::uint64_t line_)
    : Expr(ExprType::Const, line_), type(type_), value(value_) { }

BinExpr::BinExpr(OpType op_, Expr::Ptr lhs_, Expr::Ptr rhs_, std::uint64_t line_)
    : Expr(ExprType::Bin, line_), op(op_), lhs(std::move(lhs_)), rhs(std::move(rhs_)) { }

UnaryExpr::UnaryExpr(OpType op_, Expr::Ptr rhs_, std::uint64_t line_)
    : Expr(ExprType::Unary, line_), op(op_), rhs(std::move(rhs_)) { }

FuncExpr::FuncExpr(std::string_view name_, std::uint64_t line_)
    : Expr(ExprType::Func, line_), name(name_), args{} { }

auto Prog::print() const -> void {
    std::println("Prog (");

    for (const Decl::Ptr &decl : decls) {
        decl->print(4);
    }

    std::println(")");
}

auto TypeDecl::print(std::uint64_t indent = 0) const -> void {
    std::println("{}TypeDecl {} {}", std::string(indent, ' '), val_type_to_string(type), name);
}

auto VarDecl::print(std::uint64_t indent = 0) const -> void {
    std::println("{}VarDecl {} (", std::string(indent, ' '), val_type_to_string(type));

    for (const Var &var : vars) {
        var.lvalue->print(indent + 4);

        if (!var.expr) {
            std::println("{}*no init*", std::string(indent + 4, ' '));
        }
        else {
            var.expr->print(indent + 4);
        }
    }

    std::println("{})", std::string(indent, ' '));
}

auto FuncDecl::print(std::uint64_t indent = 0) const -> void {
    std::println("{}FuncDecl {} {} (", std::string(indent, ' '), val_type_to_string(type), name);

    if (params.empty()) {
        std::println("{}*no params*", std::string(indent + 4, ' '));
    }
    else {
        for (const Param &param : params) {
            std::println("{}{}", std::string(indent + 4, ' '), val_type_to_string(param.type));
            param.lvalue->print(indent + 4);
        }
    }

    body->print(indent + 4);

    std::println("{})", std::string(indent, ' '));
}

auto ExprStmt::print(std::uint64_t indent = 0) const -> void {
    std::println("{}ExprStmt (", std::string(indent, ' '));

    expr->print(indent + 4);

    std::println("{})", std::string(indent, ' '));
}

auto BlockStmt::print(std::uint64_t indent = 0) const -> void {
    std::println("{}BlockStmt (", std::string(indent, ' '));

    if (items.empty()) {
        std::println("{}*no decls/stmts*\n{})", std::string(indent + 4, ' '),
                     std::string(indent, ' '));
        return;
    }

    for (const BlockStmt::Item &item : items) {
        std::visit([indent](const auto &ptr) { ptr->print(indent + 4); }, item);
    }

    std::println("{})", std::string(indent, ' '));
}

auto IfStmt::print(std::uint64_t indent = 0) const -> void {
    std::println("{}IfStmt (", std::string(indent, ' '));

    cond->print(indent + 4);
    if_branch->print(indent + 4);

    if (!else_branch) {
        std::println("{})", std::string(indent, ' '));
        return;
    }

    else_branch->print(indent + 4);

    std::println("{})", std::string(indent, ' '));
}

auto ForStmt::print(std::uint64_t indent = 0) const -> void {
    std::println("{}ForStmt (", std::string(indent, ' '));

    if (init.index() == 0) {
        std::println("{}*no init*", std::string(indent + 4, ' '));
    }
    else if (init.index() == 1) {
        std::get<VarDecl::Ptr>(init)->print(indent + 4);
    }
    else {
        std::get<Expr::Ptr>(init)->print(indent + 4);
    }

    if (!cond) {
        std::println("{}*no cond*", std::string(indent + 4, ' '));
    }
    else {
        cond->print(indent + 4);
    }

    if (!iter) {
        std::println("{}*no iter*", std::string(indent + 4, ' '));
    }
    else {
        iter->print(indent + 4);
    }

    stmt->print(indent + 4);

    std::println("{})", std::string(indent, ' '));
}

auto WhileStmt::print(std::uint64_t indent = 0) const -> void {
    std::println("{}WhileStmt (", std::string(indent, ' '));

    cond->print(indent + 4);
    stmt->print(indent + 4);

    std::println("{})", std::string(indent, ' '));
}

auto ReturnStmt::print(std::uint64_t indent = 0) const -> void {
    std::println("{}ReturnStmt (", std::string(indent, ' '));

    if (!expr) {
        std::println("{}*no expr*", std::string(indent + 4, ' '));
    }
    else {
        expr->print(indent + 4);
    }

    std::println("{})", std::string(indent, ' '));
}

auto LValue::print(std::uint64_t indent = 0) const -> void {
    std::print("{}LValue {}", std::string(indent, ' '), name);

    if (dims.empty()) {
        std::println();
        return;
    }

    std::println(" (");

    for (const auto &dim : dims) {
        if (dim == nullptr) {
            std::println("{}*empty dim*", std::string(indent + 4, ' '));
            continue;
        }
        dim->print(indent + 4);
    }

    std::println("{})", std::string(indent, ' '));
}

auto ConstExpr::print(std::uint64_t indent = 0) const -> void {
    std::println("{}ConstExpr {} {}", std::string(indent, ' '), val_type_to_string(type), value);
}

auto BinExpr::print(std::uint64_t indent = 0) const -> void {
    std::println("{}BinExpr {} (", std::string(indent, ' '), op_type_to_string(op));

    lhs->print(indent + 4);
    rhs->print(indent + 4);

    std::println("{})", std::string(indent, ' '));
}

auto UnaryExpr::print(std::uint64_t indent = 0) const -> void {
    std::println("{}UnaryExpr {} (", std::string(indent, ' '), op_type_to_string(op));

    rhs->print(indent + 4);

    std::println("{})", std::string(indent, ' '));
}

auto FuncExpr::print(std::uint64_t indent = 0) const -> void {
    std::println("{}FuncExpr {} (", std::string(indent, ' '), name);

    if (args.empty()) {
        std::println("{}*no args*", std::string(indent + 4, ' '));
    }
    else {
        for (const auto &arg : args) {
            arg->print(indent + 4);
        }
    }

    std::println("{})", std::string(indent, ' '));
}