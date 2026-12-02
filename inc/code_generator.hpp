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

class VarInfo {
public:
    ValType type;
    std::uint64_t offset;
    std::vector<std::uint64_t> dims;

    VarInfo(ValType, std::uint64_t);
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
    // offset = 0 -> global variable
    std::vector<std::unordered_map<std::string_view, VarInfo>> variable_table;
    std::unordered_map<std::string_view, FuncInfo> function_table;

    auto make_error(std::string, std::uint64_t) -> void;

    // decl
    auto generate_decl(Decl::Ptr &) -> void;

    auto func_prologue(std::string_view) -> void;
    auto func_epilogue(std::string_view, std::uint64_t) -> void;
    auto func_decl(FuncDecl *) -> void;

    auto global_var_output() -> void;
    auto comp_time_eval(Expr::Ptr &) -> Value;
    auto global_var_decl(VarDecl *) -> void;
    auto local_var_decl(VarDecl *) -> void;

    template <typename... Args> auto emit(std::format_string<Args...> fmt, Args &&...args) -> void {
        std::format_to(std::back_inserter(output), fmt, std::forward<Args>(args)...);
    }

public:
    bool has_error;
    std::string error;

    std::string output;

    CodeGenerator();

    auto generate(Prog::Ptr &) -> void;
};