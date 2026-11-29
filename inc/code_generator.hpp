#pragma once

#include "node.hpp"

#include <string>

class CodeGenrator {
private:
    std::string output;

public:
    CodeGenrator();

    auto generate(Prog &) -> std::string;
};