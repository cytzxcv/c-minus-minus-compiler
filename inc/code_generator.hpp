#pragma once

#include "node.hpp"

#include <cstdint>
#include <format>
#include <string>
#include <string_view>

class CodeGenerator {
private:
    std::string output;

    // decl
    auto generate_decl(Decl::Ptr &) -> void;
    auto func_prologue(std::string_view) -> void;
    auto func_epilogue(std::string_view, std::uint64_t) -> void;
    auto func_decl(FuncDecl *) -> void;

    template <typename... Args> auto emit(std::format_string<Args...> fmt, Args &&...args) -> void {
        std::format_to(std::back_inserter(output), fmt, std::forward<Args>(args)...);
    }

public:
    CodeGenerator();

    auto generate(Prog &) -> std::string;
};