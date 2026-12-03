#pragma once

#include "node.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

enum class EvalType {
    Int,
    Float,
    String,
    Void,
    Err,
    Any,
};

constexpr auto val_to_eval(ValType) -> EvalType;
constexpr auto eval_to_val(EvalType) -> ValType;
constexpr auto eval_to_str(EvalType) -> std::string_view;

enum class SymbolType {
    Var,
    Type,
    Func,
};

class SymbolProperty {
public:
    SymbolType type;
    EvalType eval_type;
    std::uint64_t count; // dim for var, arg count for func

    SymbolProperty(SymbolType, EvalType, std::uint64_t);
};

class StaticAnalyzer {
private:
    std::vector<std::unordered_map<std::string_view, SymbolProperty>> symbol_table;
    std::unordered_map<std::string_view, std::vector<EvalType>> function_table;
    std::string_view analyzing_function;

    auto get_symbol(std::string_view) -> std::optional<SymbolProperty>;
    auto type_compatible(EvalType, EvalType) -> bool;
    auto bin_eval_type(EvalType, OpType, EvalType) -> EvalType;
    auto unary_eval_type(OpType, EvalType) -> EvalType;
    auto make_error(std::string, std::uint64_t) -> void;

    // decl
    auto analyze_decl(Decl::Ptr &) -> void;

    auto type_decl(TypeDecl *) -> void;
    auto var_decl(VarDecl *) -> void;
    auto func_decl(FuncDecl *) -> void;

    // stmt
    auto analyze_stmt(Stmt::Ptr &) -> void;

    auto block_stmt(BlockStmt *) -> void;
    auto expr_stmt(ExprStmt *) -> void;
    auto if_stmt(IfStmt *) -> void;
    auto for_stmt(ForStmt *) -> void;
    auto while_stmt(WhileStmt *) -> void;
    auto return_stmt(ReturnStmt *) -> void;

    // expr
    auto analyze_expr(Expr::Ptr &) -> EvalType;

    auto lvalue(LValue *) -> EvalType;
    auto const_expr(ConstExpr *) -> EvalType;
    auto bin_expr(BinExpr *) -> EvalType;
    auto unary_expr(UnaryExpr *) -> EvalType;
    auto func_expr(FuncExpr *) -> EvalType;

public:
    bool has_error;
    std::string error;

    auto analyze(Prog::Ptr &) -> void;

    StaticAnalyzer();
};