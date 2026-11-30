#pragma once

#include "node.hpp"

#include <string>
#include <string_view>

class CodeGenrator {
private:
    std::string output;

    auto head(std::string_view) -> void;
    auto prologue() -> void;
    auto epilogue() -> void;

public:
    CodeGenrator();

    auto generate(Prog &) -> std::string;
};