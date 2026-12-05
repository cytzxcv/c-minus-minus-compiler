#pragma once

#include "node.hpp"

#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>

class InitDataInfo {
public:
    using Value = std::variant<std::int32_t, float>;

    ValType type;
    Value value;

    InitDataInfo(ValType, Value);
};

class UninitDataInfo {
public:
    ValType type;
    std::uint64_t size;

    UninitDataInfo(ValType, std::uint64_t);
};

enum class VarKind {
    Global,
    Local,
    Argument,
};

class VarInfo {
public:
    ValType type;
    VarKind kind;
    std::uint64_t offset;
    std::vector<std::uint64_t> dims;

    VarInfo(ValType, VarKind, std::uint64_t);
};

class FuncInfo {
public:
    ValType type;
    std::vector<ValType> params;

    FuncInfo(ValType);
};

class CodeGenerator {
private:
    using Value = std::variant<std::int32_t, float>;

    std::unordered_map<std::string_view, InitDataInfo> init_global_var;
    std::unordered_map<std::string_view, UninitDataInfo> uninit_global_var;

    std::vector<std::unordered_map<std::string_view, VarInfo>> variable_table;
    std::unordered_map<std::string_view, FuncInfo> function_table;
    std::unordered_map<std::string, std::string_view> string_table;

    std::uint64_t current_offset, label_counter;
    std::string_view current_function;

    auto make_error(std::string, std::uint64_t) -> void;
    auto get_variable(std::string_view) -> VarInfo;

    template <typename... Args> auto emit(std::format_string<Args...> fmt, Args &&...args) -> void {
        std::format_to(std::back_inserter(output), fmt, std::forward<Args>(args)...);
    }

    // decl
    auto generate_global_decl(Decl::Ptr &) -> void;
    auto generate_local_decl(Decl::Ptr &) -> std::uint64_t;

    auto func_prologue(std::string_view) -> void;
    auto func_epilogue(std::string_view, std::uint64_t) -> void;
    auto func_decl(FuncDecl *) -> void;

    auto global_value_output() -> void;
    auto comp_time_eval(Expr::Ptr &) -> Value;
    auto global_var_decl(VarDecl *) -> void;
    auto local_var_decl(VarDecl *) -> std::uint64_t;

    // stmt
    auto generate_stmt(Stmt::Ptr &) -> std::uint64_t;

    auto block_stmt(BlockStmt *) -> std::uint64_t;
    auto expr_stmt(ExprStmt *) -> std::uint64_t;
    auto if_stmt(IfStmt *) -> std::uint64_t;
    auto for_stmt(ForStmt *) -> std::uint64_t;
    auto while_stmt(WhileStmt *) -> std::uint64_t;
    auto return_stmt(ReturnStmt *) -> std::uint64_t;

    // expr
    auto generate_expr(Expr::Ptr &) -> std::uint64_t;

    auto bin_arith_expr(BinExpr *) -> std::uint64_t;
    auto bin_assign_expr(BinExpr *) -> std::uint64_t;
    auto bin_comp_expr(BinExpr *) -> std::uint64_t;
    auto bin_logic_expr(BinExpr *) -> std::uint64_t;

    auto lvalue(LValue *, bool) -> std::uint64_t;
    auto const_expr(ConstExpr *) -> std::uint64_t;
    auto unary_expr(UnaryExpr *) -> std::uint64_t;
    auto func_expr(FuncExpr *) -> std::uint64_t;
    auto lib_func_expr(FuncExpr *) -> std::uint64_t;

public:
    bool has_error;
    std::string error;

    std::string output;

    CodeGenerator();

    auto generate(Prog::Ptr &) -> void;
};