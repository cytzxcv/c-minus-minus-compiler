#pragma once

#include "node.hpp"

#include <cstdint>
#include <format>
#include <string>
#include <string_view>

class CodeGenerator {
private:
    std::string output;

    auto prologue(std::string_view) -> void;
    auto epilogue(std::string_view, std::uint64_t) -> void;

    template <typename... Args> auto emit(std::format_string<Args...> fmt, Args &&...args) -> void {
        std::format_to(std::back_inserter(output), fmt, std::forward<Args>(args)...);
    }

public:
    CodeGenerator();

    auto generate(Prog &) -> std::string;
};