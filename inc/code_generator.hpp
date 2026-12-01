#pragma once

#include "node.hpp"

#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

enum class TypeInfo {
    Int,
    Float,
};

class VarInfo {
public:
    TypeInfo type;
    std::uint64_t offset;

    VarInfo(TypeInfo, std::uint64_t);
};

class FuncInfo {
    std::vector<TypeInfo> param;

    FuncInfo();
};

class CodeGenerator {
private:
    std::string output;
    std::vector<std::unordered_map<std::string_view, VarInfo>> symbol_table; // offset = 0 -> global
    std::unordered_map<std::string_view, FuncInfo> function_table;

    // decl
    auto generate_decl(Decl::Ptr &) -> void;

    auto func_prologue(std::string_view) -> void;
    auto func_epilogue(std::string_view, std::uint64_t) -> void;
    auto func_decl(FuncDecl *) -> void;

    auto type_decl(TypeDecl *) -> void;
    auto var_decl(VarDecl *) -> void;

    template <typename... Args> auto emit(std::format_string<Args...> fmt, Args &&...args) -> void {
        std::format_to(std::back_inserter(output), fmt, std::forward<Args>(args)...);
    }

public:
    CodeGenerator();

    auto generate(Prog &) -> std::string;
};