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
    std::unordered_map<std::string, float> float_table;

    std::uint64_t current_offset, max_offset, label_counter;
    std::string_view current_function;

    auto make_error(std::string, std::uint64_t) -> void;
    auto modify_offset(std::uint64_t) -> void;
    auto get_variable(std::string_view) -> VarInfo;

    template <typename... Args> auto emit(std::format_string<Args...> fmt, Args &&...args) -> void {
        std::format_to(std::back_inserter(output), fmt, std::forward<Args>(args)...);
    }

    // decl
    auto generate_global_decl(Decl::Ptr &) -> void;
    auto generate_local_decl(Decl::Ptr &) -> void;

    auto func_prologue(std::string_view) -> void;
    auto func_epilogue(std::string_view, std::uint64_t) -> void;
    auto func_decl(FuncDecl *) -> void;

    auto global_value_output() -> void;
    auto comp_time_eval(Expr::Ptr &) -> Value;
    auto global_var_decl(VarDecl *) -> void;
    auto local_var_decl(VarDecl *) -> void;

    // stmt
    auto generate_stmt(Stmt::Ptr &) -> void;

    auto block_stmt(BlockStmt *) -> void;
    auto expr_stmt(ExprStmt *) -> void;
    auto if_stmt(IfStmt *) -> void;
    auto for_stmt(ForStmt *) -> void;
    auto while_stmt(WhileStmt *) -> void;
    auto return_stmt(ReturnStmt *) -> void;

    // expr
    auto generate_expr(Expr::Ptr &) -> void;

    auto bin_arith_expr(BinExpr *) -> void;
    auto bin_assign_expr(BinExpr *) -> void;
    auto bin_comp_expr(BinExpr *) -> void;
    auto bin_logic_expr(BinExpr *) -> void;

    auto lvalue(LValue *, bool) -> void;
    auto const_expr(ConstExpr *) -> void;
    auto unary_expr(UnaryExpr *) -> void;
    auto func_expr(FuncExpr *) -> void;
    auto lib_func_expr(FuncExpr *) -> void;

public:
    bool has_error;
    std::string error;

    std::string output;

    CodeGenerator();

    auto generate(Prog::Ptr &) -> void;
};