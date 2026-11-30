#include "code_generator.hpp"

#include <format>
#include <string_view>

CodeGenrator::CodeGenrator() : output("") { }

auto CodeGenrator::head(std::string_view name) -> void {
    output += std::format("    .text"
                          "{}:",
                          name);
}

auto CodeGenrator::prologue() -> void {
    // todo
}

auto CodeGenrator::epilogue() -> void {
    // todo
}