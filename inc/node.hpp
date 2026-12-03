#pragma once

#include "token.hpp"

#include <cstdint>
#include <memory>
#include <string_view>
#include <variant>
#include <vector>

enum class ValType {
    Void, // void
    Int,  // int
    Flt,  // float
    Str,  // string
};

enum class OpType {
    Add, // +
    Sub, // -
    Mul, // *
    Div, // /
    Lt,  // <
    Gt,  // >
    Leq, // <=
    Geq, // >=
    Eq,  // ==
    Neq, // !=
    Or,  // ||
    And, // &&
    Not, // !
    Mov, // =
    Brk, // [
    Prn, // (
    Cma, // ,
};

enum class DeclType {
    Var,
    Type,
    Func,
};

enum class StmtType {
    Block,
    Expr,
    If,
    For,
    While,
    Return,
};

enum class ExprType {
    LValue,
    Const,
    Bin,
    Unary,
    Func,
};

auto op_type_convert(TokenType) -> OpType;

constexpr auto val_type_to_string(ValType) -> std::string_view;
auto op_type_to_string(OpType) -> std::string_view;

class Decl {
public:
    using Ptr = std::unique_ptr<Decl>;

    DeclType decl_type;
    std::uint64_t line;

    virtual ~Decl() = default;
    virtual auto print(std::uint64_t indent = 0) const -> void = 0;

    Decl(DeclType, std::uint64_t);
};

class Stmt {
public:
    using Ptr = std::unique_ptr<Stmt>;

    StmtType stmt_type;
    std::uint64_t line;

    virtual ~Stmt() = default;
    virtual auto print(std::uint64_t indent = 0) const -> void = 0;

    Stmt(StmtType, std::uint64_t);
};

class Expr {
public:
    using Ptr = std::unique_ptr<Expr>;

    ExprType expr_type;
    ValType val_type;
    std::uint64_t line;

    virtual ~Expr() = default;
    virtual auto print(std::uint64_t indent = 0) const -> void = 0;

    Expr(ExprType, std::uint64_t);
};

class Prog {
public:
    using Ptr = std::unique_ptr<Prog>;

    std::vector<Decl::Ptr> decls;

    Prog();

    auto print() const -> void;
};

class LValue : public Expr {
public:
    using Ptr = std::unique_ptr<LValue>;

    std::string_view name;
    std::vector<Expr::Ptr> dims;

    LValue(std::string_view, std::uint64_t);

    auto print(std::uint64_t) const -> void override;
};

class BlockStmt : public Stmt {
public:
    using Ptr = std::unique_ptr<BlockStmt>;
    using Item = std::variant<Decl::Ptr, Stmt::Ptr>;

    std::vector<Item> items;

    BlockStmt(std::uint64_t);

    auto print(std::uint64_t) const -> void override;
};

class VarDecl : public Decl {
public:
    using Ptr = std::unique_ptr<VarDecl>;

    class Var {
    public:
        LValue::Ptr lvalue;
        Expr::Ptr expr;

        Var(LValue::Ptr lvalue_, Expr::Ptr expr_);
    };

    ValType type;
    std::vector<Var> vars;

    VarDecl(ValType, std::uint64_t);

    auto print(std::uint64_t) const -> void override;
};

class TypeDecl : public Decl {
public:
    ValType type;
    std::string_view name;

    TypeDecl(ValType, std::string_view, std::uint64_t);

    auto print(std::uint64_t) const -> void override;
};

class FuncDecl : public Decl {
public:
    class Param {
    public:
        ValType type;
        LValue::Ptr lvalue;

        Param(ValType, LValue::Ptr);
    };

    ValType type;
    std::string_view name;
    std::vector<Param> params;
    BlockStmt::Ptr body;

    FuncDecl(ValType, std::string_view, std::uint64_t);

    auto print(std::uint64_t) const -> void override;
};

class ExprStmt : public Stmt {
public:
    Expr::Ptr expr;

    ExprStmt(Expr::Ptr, std::uint64_t);

    auto print(std::uint64_t) const -> void override;
};

class IfStmt : public Stmt {
public:
    Expr::Ptr cond;
    Stmt::Ptr if_branch, else_branch;

    IfStmt(Expr::Ptr, Stmt::Ptr, Stmt::Ptr, std::uint64_t);

    auto print(std::uint64_t) const -> void override;
};

class ForStmt : public Stmt {
public:
    using Init = std::variant<std::monostate, VarDecl::Ptr, Expr::Ptr>;

    Init init;
    Expr::Ptr cond, iter;
    Stmt::Ptr stmt;

    ForStmt(Init, Expr::Ptr, Expr::Ptr, Stmt::Ptr, std::uint64_t);

    auto print(std::uint64_t) const -> void override;
};

class WhileStmt : public Stmt {
public:
    Expr::Ptr cond;
    Stmt::Ptr stmt;

    WhileStmt(Expr::Ptr, Stmt::Ptr, std::uint64_t);

    auto print(std::uint64_t) const -> void override;
};

class ReturnStmt : public Stmt {
public:
    Expr::Ptr expr;

    ReturnStmt(Expr::Ptr, std::uint64_t);

    auto print(std::uint64_t) const -> void override;
};

class ConstExpr : public Expr {
public:
    ValType type;
    std::string_view value;

    ConstExpr(ValType, std::string_view, std::uint64_t);

    auto print(std::uint64_t) const -> void override;
};

class BinExpr : public Expr {
public:
    OpType op;
    Expr::Ptr lhs, rhs;

    BinExpr(OpType, Expr::Ptr, Expr::Ptr, std::uint64_t);

    auto print(std::uint64_t) const -> void override;
};

class UnaryExpr : public Expr {
public:
    OpType op;
    Expr::Ptr rhs;

    UnaryExpr(OpType, Expr::Ptr, std::uint64_t);

    auto print(std::uint64_t) const -> void override;
};

class FuncExpr : public Expr {
public:
    std::string_view name;
    std::vector<Expr::Ptr> args;

    FuncExpr(std::string_view, std::uint64_t);

    auto print(std::uint64_t) const -> void override;
};