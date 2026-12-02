#include "code_generator.hpp"

#include <cstdint>
#include <format>
#include <string>
#include <string_view>

InitDataInfo::InitDataInfo(ValType type_, Value value_) : type(type_), value(value_) { }

UninitDataInfo::UninitDataInfo(ValType type_, std::uint64_t size_) : type(type_), size(size_) { }

VarInfo::VarInfo(ValType type_, std::uint64_t offset_) : type(type_), offset(offset_), dims() { }

FuncInfo::FuncInfo(ValType type_) : type(type_), params() { }

CodeGenerator::CodeGenerator() : output(""), variable_table(), function_table() {
    variable_table.emplace_back();

    function_table.insert({"read", FuncInfo(ValType::Int)});
    function_table.insert({"fread", FuncInfo(ValType::Flt)});

    // write is processed separately
}

auto CodeGenerator::make_error(std::string error_str, std::uint64_t line) -> void {
    has_error = true;
    error = std::format("{} at [line {}]", error_str, line);
}

auto CodeGenerator::generate(Prog::Ptr &prog) -> std::string {
    for (Decl::Ptr &decl : prog->decls) {
        generate_decl(decl);
    }

    return output;
}

auto CodeGenerator::generate_decl(Decl::Ptr &decl) -> void {
    switch (decl->decl_type) {
    case DeclType::Func:
        func_decl(dynamic_cast<FuncDecl *>(decl.get()));
        return;

    case DeclType::Var:
        if (variable_table.size() == 1) {
            global_var_decl(dynamic_cast<VarDecl *>(decl.get()));
        }
        else {
            local_var_decl(dynamic_cast<VarDecl *>(decl.get()));
        }
        return;

    default:
    }
}

auto CodeGenerator::func_prologue(std::string_view name) -> void {
    emit("# Prologue: {}\n"
         "        .text\n"
         "_{}:\n"
         "        sd ra, 0(sp)\n"
         "        sd fp, -8(sp)\n"
         "        addi fp, sp, -8\n"
         "        addi sp, sp, -16\n"
         "        la t0, _frame_size_{}\n"
         "        lw t0, 0(t0)\n"
         "        sub sp, sp, t0\n\n"

         "        sd s1, 8(sp)\n"
         "        sd s2, 16(sp)\n"
         "        sd s3, 24(sp)\n"
         "        sd s4, 32(sp)\n"
         "        sd s5, 40(sp)\n"
         "        sd s6, 48(sp)\n"
         "        sd s7, 56(sp)\n"
         "        sd s8, 64(sp)\n"
         "        sd s9, 72(sp)\n"
         "        sd s10, 80(sp)\n"
         "        sd s11, 88(sp)\n"
         "        fsw fs0, 96(sp)\n"
         "        fsw fs1, 100(sp)\n"
         "        fsw fs2, 104(sp)\n"
         "        fsw fs3, 108(sp)\n"
         "        fsw fs4, 112(sp)\n"
         "        fsw fs5, 116(sp)\n"
         "        fsw fs6, 120(sp)\n"
         "        fsw fs7, 124(sp)\n"
         "        fsw fs8, 128(sp)\n"
         "        fsw fs9, 132(sp)\n"
         "        fsw fs10, 136(sp)\n"
         "        fsw fs11, 140(sp)\n\n"

         "# Body: {}\n"
         "_begin_{}:\n\n",
         name, name, name, name, name);
}

auto CodeGenerator::func_epilogue(std::string_view name, std::uint64_t frame_size) -> void {
    frame_size = (frame_size + 15) & ~std::uint64_t(15);

    emit("# Epilogue: {}\n"
         "_end_{}:\n"
         "        ld s1, 8(sp)\n"
         "        ld s2, 16(sp)\n"
         "        ld s3, 24(sp)\n"
         "        ld s4, 32(sp)\n"
         "        ld s5, 40(sp)\n"
         "        ld s6, 48(sp)\n"
         "        ld s7, 56(sp)\n"
         "        ld s8, 64(sp)\n"
         "        ld s9, 72(sp)\n"
         "        ld s10, 80(sp)\n"
         "        ld s11, 88(sp)\n"
         "        flw fs0, 96(sp)\n"
         "        flw fs1, 100(sp)\n"
         "        flw fs2, 104(sp)\n"
         "        flw fs3, 108(sp)\n"
         "        flw fs4, 112(sp)\n"
         "        flw fs5, 116(sp)\n"
         "        flw fs6, 120(sp)\n"
         "        flw fs7, 124(sp)\n"
         "        flw fs8, 128(sp)\n"
         "        flw fs9, 132(sp)\n"
         "        flw fs10, 136(sp)\n"
         "        flw fs11, 140(sp)\n\n"

         "        ld ra, 8(fp)\n"
         "        addi sp, fp, 8\n"
         "        ld fp, 0(fp)\n"
         "        jr ra\n\n"

         "        .data\n"
         "        .align 2"
         "_frame_size_{}: .word {}\n\n",
         name, name, name, frame_size);
}

auto CodeGenerator::func_decl(FuncDecl *func_node) -> void {
    func_prologue(func_node->name);

    // std::uint64_t frame_size = block_stmt(dynamic_cast<BlockStmt>(func_node->body.get()));

    // func_epilogue(func_node->name, frame_size);
}

auto CodeGenerator::global_eval(Expr::Ptr &expr) -> Value {
    Value result;

    if (expr->expr_type == ExprType::LValue || expr->expr_type == ExprType::Func) {
        make_error("Non compile-time constant", expr->line);
        return static_cast<std::int32_t>(-1);
    }
    else if (expr->expr_type == ExprType::Const) {
        ConstExpr *const_expr = dynamic_cast<ConstExpr *>(expr.get());

        if (const_expr->type == ValType::Int) {
            result = static_cast<std::int32_t>(
                std::stoi(std::string(dynamic_cast<ConstExpr *>(expr.get())->value)));
        }
        else if (const_expr->type == ValType::Flt) {
            result = std::stof(std::string(dynamic_cast<ConstExpr *>(expr.get())->value));
        }
    }
    else if (expr->expr_type == ExprType::Unary) {
        UnaryExpr *unary = dynamic_cast<UnaryExpr *>(expr.get());
        std::int32_t rhs = std::get<std::int32_t>(global_eval(unary->rhs));

        if (has_error) {
            return static_cast<std::int32_t>(-1);
        }

        switch (unary->op) {
        case OpType::Not:
            result = static_cast<std::int32_t>(!rhs);
            break;

        case OpType::Add:
            result = static_cast<std::int32_t>(+rhs);
            break;

        case OpType::Sub:
            result = static_cast<std::int32_t>(-rhs);
            break;

        default:
            // unreachable
        }
    }
    else if (expr->expr_type == ExprType::Bin) {
        BinExpr *bin = dynamic_cast<BinExpr *>(expr.get());
        std::int32_t lhs = std::get<std::int32_t>(global_eval(bin->lhs));
        std::int32_t rhs = std::get<std::int32_t>(global_eval(bin->rhs));

        if (has_error) {
            return static_cast<std::int32_t>(-1);
        }

        switch (bin->op) {
        case OpType::Add:
            result = static_cast<std::int32_t>(lhs + rhs);
            break;

        case OpType::Sub:
            result = static_cast<std::int32_t>(lhs - rhs);
            break;

        case OpType::Mul:
            result = static_cast<std::int32_t>(lhs * rhs);
            break;

        case OpType::Div:
            if (rhs == 0) {
                make_error("Divided by zero", expr->line);
                return static_cast<std::int32_t>(-1);
            }

            result = static_cast<std::int32_t>(lhs / rhs);
            break;

        case OpType::Lt:
            result = static_cast<std::int32_t>(lhs < rhs);
            break;

        case OpType::Gt:
            result = static_cast<std::int32_t>(lhs > rhs);
            break;

        case OpType::Leq:
            result = static_cast<std::int32_t>(lhs <= rhs);
            break;

        case OpType::Geq:
            result = static_cast<std::int32_t>(lhs >= rhs);
            break;

        case OpType::Eq:
            result = static_cast<std::int32_t>(lhs == rhs);
            break;

        case OpType::Neq:
            result = static_cast<std::int32_t>(lhs != rhs);
            break;

        case OpType::Or:
            result = static_cast<std::int32_t>(lhs || rhs);
            break;

        case OpType::And:
            result = static_cast<std::int32_t>(lhs && rhs);
            break;

        case OpType::Cma:
            result = static_cast<std::int32_t>(rhs);
            break;

        default:
            // unreachable
        }
    }

    return result;
}

auto CodeGenerator::global_var_decl(VarDecl *var_node) -> void {
    for (VarDecl::Var &var : var_node->vars) {
        if (var.expr == nullptr) {
            std::uint64_t size = 4;

            for (Expr::Ptr &dim : var.lvalue->dims) {
                std::int32_t dim_eval = std::get<std::int32_t>(global_eval(dim));

                if (has_error) {
                    return;
                }
                else if (dim_eval <= 0) {
                    make_error("Non-positive dimension", dim->line);
                    return;
                }

                size *= static_cast<std::uint64_t>(dim_eval);
            }

            uninit_global_var.insert({var.lvalue->name, UninitDataInfo(var_node->type, size)});
        }
        else {
            // todo
        }
    }
}

auto CodeGenerator::local_var_decl(VarDecl *var_node) -> void {
    // todo
    (void)var_node;
}