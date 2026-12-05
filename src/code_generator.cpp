#include "code_generator.hpp"

#include <cstdint>
#include <format>
#include <string>
#include <string_view>

InitDataInfo::InitDataInfo(ValType type_, Value value_) : type(type_), value(value_) { }

UninitDataInfo::UninitDataInfo(ValType type_, std::uint64_t size_) : type(type_), size(size_) { }

VarInfo::VarInfo(ValType type_, VarKind kind_, std::uint64_t offset_)
    : type(type_), kind(kind_), offset(offset_), dims() { }

FuncInfo::FuncInfo(ValType type_) : type(type_), params() { }

CodeGenerator::CodeGenerator()
    : init_global_var(), uninit_global_var(), variable_table(), function_table(), string_table(),
      current_offset(0), label_counter(0), current_function(""), has_error(false), error(""),
      output("") {
    variable_table.emplace_back();
}

auto CodeGenerator::make_error(std::string error_str, std::uint64_t line) -> void {
    has_error = true;
    error = std::format("{} at [line {}]\n", error_str, line);
}

auto CodeGenerator::get_variable(std::string_view name) -> VarInfo {
    for (auto it = variable_table.rbegin(); it != variable_table.rend(); it++) {
        if (it->contains(name)) {
            return it->at(name);
        }
    }

    // unreachable
    return VarInfo(ValType::Void, VarKind::Global, 0);
}

auto CodeGenerator::generate(Prog::Ptr &prog) -> void {
    for (Decl::Ptr &decl : prog->decls) {
        generate_global_decl(decl);

        if (has_error) {
            return;
        }
    }

    global_value_output();
}

// decl
auto CodeGenerator::generate_global_decl(Decl::Ptr &decl) -> void {
    switch (decl->decl_type) {
    case DeclType::Func:
        func_decl(dynamic_cast<FuncDecl *>(decl.get()));
        return;

    case DeclType::Var:
        global_var_decl(dynamic_cast<VarDecl *>(decl.get()));
        return;

    default:
    }
}

auto CodeGenerator::generate_local_decl(Decl::Ptr &decl) -> std::uint64_t {
    switch (decl->decl_type) {
    case DeclType::Var:
        return local_var_decl(dynamic_cast<VarDecl *>(decl.get()));

    default:
        return 0;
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

         "# Body: {}\n"
         "_begin_{}:\n",
         name, name == "main" ? "_start_main" : name, name, name, name);
}

auto CodeGenerator::func_epilogue(std::string_view name, std::uint64_t frame_size) -> void {
    frame_size = (frame_size + 15) & ~std::uint64_t(15);

    emit("\n"
         "# Epilogue: {}\n"
         "_end_{}:\n"
         "        ld ra, 8(fp)\n"
         "        addi sp, fp, 8\n"
         "        ld fp, 0(fp)\n"
         "        jr ra\n\n"

         "        .data\n"
         "        .align 2\n"
         "_frame_size_{}: .word {}\n\n",
         name, name, name, frame_size);
}

auto CodeGenerator::func_decl(FuncDecl *func_node) -> void {
    if (func_node->name == "main" && !func_node->params.empty()) {
        make_error("Main function has parameters", func_node->line);
        return;
    }

    func_prologue(func_node->name);

    FuncInfo func_info = FuncInfo(func_node->type);

    current_offset = 0;

    variable_table.emplace_back();

    std::uint64_t param_id = 0;

    for (FuncDecl::Param &param : func_node->params) {
        VarInfo info = VarInfo(param.type, VarKind::Argument, 0);

        func_info.params.emplace_back(param.type);

        for (Expr::Ptr &dim : param.lvalue->dims) {
            if (dim == nullptr) {
                info.dims.emplace_back(0);

                continue;
            }

            std::int32_t dim_eval = std::get<std::int32_t>(comp_time_eval(dim));

            if (has_error) {
                return;
            }
            else if (dim_eval <= 0) {
                make_error("Non-positive dimension", dim->line);
                return;
            }

            info.dims.emplace_back(static_cast<std::uint64_t>(dim_eval));
        }

        if (!param.lvalue->dims.empty()) {
            current_offset += 8;
            emit("        sd a{}, -{}(fp)\n", param_id, current_offset);
        }
        else if (param.type == ValType::Flt) {
            current_offset += 4;
            emit("        fsw fa{}, -{}(fp)\n", param_id, current_offset);
        }
        else if (param.type == ValType::Int) {
            current_offset += 4;
            emit("        sw a{}, -{}(fp)\n", param_id, current_offset);
        }

        info.offset = current_offset;

        param_id += 1;

        variable_table.back().insert({param.lvalue->name, info});
    }

    function_table.insert({func_node->name, func_info});

    current_function = func_node->name;

    std::uint64_t frame_size = block_stmt(dynamic_cast<BlockStmt *>(func_node->body.get()));

    if (has_error) {
        return;
    }

    variable_table.pop_back();

    func_epilogue(func_node->name, frame_size + 8);
}

auto CodeGenerator::global_value_output() -> void {
    emit("# Initialized variables:\n"
         "        .data\n\n");

    for (const auto &[name, info] : init_global_var) {
        emit("        .globl _{}\n"
             "_{}:\n",
             name, name);

        if (info.type == ValType::Int) {
            emit("        .word {}\n", std::get<std::int32_t>(info.value));
        }
        else if (info.type == ValType::Flt && std::holds_alternative<std::int32_t>(info.value)) {
            emit("        .float {}\n", std::get<std::int32_t>(info.value));
        }
        else if (info.type == ValType::Flt) {
            emit("        .float {}\n", std::get<float>(info.value));
        }
    }

    emit("# Uninitialized variables:\n"
         "        .bss\n\n");

    for (const auto &[name, info] : uninit_global_var) {
        emit("        .globl _{}\n"
             "_{}:\n"
             "        .space {}\n",
             name, name, info.size);
    }

    emit("# Static strings:\n"
         "        .section .rodata\n\n");

    for (const auto &[name, value] : string_table) {
        emit("        .globl {}\n"
             "{}:\n"
             "        .asciz {}\n",
             name, name, value);
    }
}

// dogshit
auto CodeGenerator::comp_time_eval(Expr::Ptr &expr) -> Value {
    Value result;

    if (expr->expr_type == ExprType::LValue || expr->expr_type == ExprType::Func) {
        make_error("Non compile-time constant", expr->line);
        return static_cast<std::int32_t>(-1);
    }
    else if (expr->expr_type == ExprType::Const) {
        ConstExpr *const_expr = dynamic_cast<ConstExpr *>(expr.get());

        if (const_expr->type == ValType::Int) {
            result = std::stoi(std::string(dynamic_cast<ConstExpr *>(expr.get())->value));
        }
        else if (const_expr->type == ValType::Flt) {
            result = std::stof(std::string(dynamic_cast<ConstExpr *>(expr.get())->value));
        }
    }
    else if (expr->expr_type == ExprType::Unary) {
        UnaryExpr *unary = dynamic_cast<UnaryExpr *>(expr.get());
        Value rhs = comp_time_eval(unary->rhs);

        if (has_error) {
            return -1;
        }

        switch (unary->op) {
        case OpType::Not:
            if (std::holds_alternative<std::int32_t>(rhs)) {
                result = !std::get<std::int32_t>(rhs);
            }
            else {
                result = !static_cast<std::int32_t>(std::get<float>(rhs));
            }

            break;

        case OpType::Add:
            result = rhs;
            break;

        case OpType::Sub:
            if (std::holds_alternative<std::int32_t>(rhs)) {
                result = -std::get<std::int32_t>(rhs);
            }
            else {
                result = -std::get<float>(rhs);
            }

            break;

        default:
            // unreachable
        }
    }
    else if (expr->expr_type == ExprType::Bin) {
        BinExpr *bin = dynamic_cast<BinExpr *>(expr.get());
        Value lhs = comp_time_eval(bin->lhs);
        if (has_error) {
            return -1;
        }

        Value rhs = comp_time_eval(bin->rhs);
        if (has_error) {
            return -1;
        }

#define do_op(op)                                                                                  \
    do {                                                                                           \
        if (std::holds_alternative<std::int32_t>(lhs) &&                                           \
            std::holds_alternative<std::int32_t>(rhs)) {                                           \
            result = std::get<std::int32_t>(lhs) op std::get<std::int32_t>(rhs);                   \
        }                                                                                          \
        else if (std::holds_alternative<std::int32_t>(lhs) &&                                      \
                 std::holds_alternative<float>(rhs)) {                                             \
            result = static_cast<float>(std::get<std::int32_t>(lhs)) op std::get<float>(rhs);      \
        }                                                                                          \
        else if (std::holds_alternative<float>(lhs) &&                                             \
                 std::holds_alternative<std::int32_t>(rhs)) {                                      \
            result = std::get<float>(lhs) op static_cast<float>(std::get<std::int32_t>(rhs));      \
        }                                                                                          \
        else {                                                                                     \
            result = std::get<float>(lhs) op std::get<float>(rhs);                                 \
        }                                                                                          \
    } while (0)

#define do_op_logical(op)                                                                          \
    do {                                                                                           \
        if (std::holds_alternative<std::int32_t>(lhs) &&                                           \
            std::holds_alternative<std::int32_t>(rhs)) {                                           \
            result = std::get<std::int32_t>(lhs) op std::get<std::int32_t>(rhs);                   \
        }                                                                                          \
        else if (std::holds_alternative<std::int32_t>(lhs) &&                                      \
                 std::holds_alternative<float>(rhs)) {                                             \
            result = std::get<std::int32_t>(lhs) op static_cast<bool>(std::get<float>(rhs));       \
        }                                                                                          \
        else if (std::holds_alternative<float>(lhs) &&                                             \
                 std::holds_alternative<std::int32_t>(rhs)) {                                      \
            result = static_cast<bool>(std::get<float>(lhs)) op std::get<std::int32_t>(rhs);       \
        }                                                                                          \
        else {                                                                                     \
            result = static_cast<bool>(std::get<float>(lhs))                                       \
                op static_cast<bool>(std::get<float>(rhs));                                        \
        }                                                                                          \
    } while (0)

        switch (bin->op) {
        case OpType::Add:
            do_op(+);
            break;

        case OpType::Sub:
            do_op(-);
            break;

        case OpType::Mul:
            do_op(*);
            break;

        case OpType::Div:
            if ((std::holds_alternative<std::int32_t>(rhs) && std::get<std::int32_t>(rhs) == 0) ||
                (std::holds_alternative<float>(rhs) && std::get<float>(rhs) == 0.0)) {
                make_error("Divides by zero", expr->line);
                return static_cast<std::int32_t>(-1);
            }

            do_op(/);
            break;

        case OpType::Lt:
            do_op(<);
            break;

        case OpType::Gt:
            do_op(>);
            break;

        case OpType::Leq:
            do_op(<=);
            break;

        case OpType::Geq:
            do_op(>=);
            break;

        case OpType::Eq:
            do_op(==);
            break;

        case OpType::Neq:
            do_op(!=);
            break;

        case OpType::Or:
            do_op_logical(||);
            break;

        case OpType::And:
            do_op_logical(&&);
            break;

        case OpType::Cma:
            result = rhs;
            break;

        default:
            // unreachable
        }

#undef do_op
#undef do_op_logical
    }

    return result;
}

auto CodeGenerator::global_var_decl(VarDecl *var_node) -> void {
    for (VarDecl::Var &var : var_node->vars) {
        if (var.expr == nullptr) {
            std::uint64_t size = 4;
            VarInfo info = VarInfo(var_node->type, VarKind::Global, 0);

            for (Expr::Ptr &dim : var.lvalue->dims) {
                std::int32_t dim_eval = std::get<std::int32_t>(comp_time_eval(dim));

                if (has_error) {
                    return;
                }
                else if (dim_eval <= 0) {
                    make_error("Non-positive dimension", dim->line);
                    return;
                }

                size *= static_cast<std::uint64_t>(dim_eval);
                info.dims.emplace_back(static_cast<std::uint64_t>(dim_eval));
            }

            uninit_global_var.insert({var.lvalue->name, UninitDataInfo(var_node->type, size)});
            variable_table.back().insert({var.lvalue->name, info});
        }
        else {
            Value init = comp_time_eval(var.expr);

            if (has_error) {
                return;
            }

            init_global_var.insert({var.lvalue->name, InitDataInfo(var_node->type, init)});
            variable_table.back().insert(
                {var.lvalue->name, VarInfo(var_node->type, VarKind::Global, 0)});
        }
    }
}

auto CodeGenerator::local_var_decl(VarDecl *var_node) -> std::uint64_t {
    std::uint64_t offset = 0;

    for (VarDecl::Var &var : var_node->vars) {
        if (var.expr == nullptr) {
            std::uint64_t size = 4;
            VarInfo info = VarInfo(var_node->type, VarKind::Local, 0);

            for (Expr::Ptr &dim : var.lvalue->dims) {
                std::int32_t dim_eval = std::get<std::int32_t>(comp_time_eval(dim));

                if (has_error) {
                    return 0;
                }
                else if (dim_eval <= 0) {
                    make_error("Non-positive dimension", dim->line);
                    return 0;
                }

                size *= static_cast<std::uint64_t>(dim_eval);
                info.dims.emplace_back(static_cast<std::uint64_t>(dim_eval));
            }

            offset += size;
            current_offset += size;
            info.offset = current_offset;
            variable_table.back().insert({var.lvalue->name, info});
        }
        else {
            generate_expr(var.expr);

            if (var_node->type == ValType::Flt && var.expr->val_type == ValType::Int) {
                emit("        lw t0, -{}(fp)\n"
                     "        fcvt.s.w ft0, t0\n"
                     "        fsw ft0, -{}(fp)\n",
                     current_offset, current_offset);
            }

            offset += 4;

            variable_table.back().insert(
                {var.lvalue->name, VarInfo(var_node->type, VarKind::Local, current_offset)});
        }

        emit("# Local variable {} at -{}(fp)\n", var.lvalue->name, current_offset);
    }

    return offset;
}

// stmt
auto CodeGenerator::generate_stmt(Stmt::Ptr &stmt) -> std::uint64_t {
    std::uint64_t offset;

    switch (stmt->stmt_type) {
    case StmtType::Block:
        variable_table.emplace_back();
        offset = block_stmt(dynamic_cast<BlockStmt *>(stmt.get()));
        variable_table.pop_back();
        return offset;

    case StmtType::Expr:
        return expr_stmt(dynamic_cast<ExprStmt *>(stmt.get()));

    case StmtType::If:
        return if_stmt(dynamic_cast<IfStmt *>(stmt.get()));

    case StmtType::For:
        return for_stmt(dynamic_cast<ForStmt *>(stmt.get()));

    case StmtType::While:
        return while_stmt(dynamic_cast<WhileStmt *>(stmt.get()));

    case StmtType::Return:
        return return_stmt(dynamic_cast<ReturnStmt *>(stmt.get()));
    }
}

auto CodeGenerator::block_stmt(BlockStmt *block_node) -> std::uint64_t {
    std::uint64_t original_offset = current_offset;
    std::uint64_t allocated_memory = 0;
    std::uint64_t required_memory = 0;

    for (BlockStmt::Item &item : block_node->items) {
        if (std::holds_alternative<Decl::Ptr>(item)) {
            std::uint64_t decl_offset = generate_local_decl(std::get<Decl::Ptr>(item));
            allocated_memory += decl_offset;
            required_memory = std::max(allocated_memory, required_memory);
        }
        else {
            std::uint64_t stmt_offset = generate_stmt(std::get<Stmt::Ptr>(item));
            required_memory = std::max(stmt_offset, required_memory);
        }

        if (has_error) {
            return 0;
        }
    }

    current_offset = original_offset;

    return required_memory;
}

auto CodeGenerator::expr_stmt(ExprStmt *expr_node) -> std::uint64_t {
    emit("# Expr statement\n");

    std::uint64_t expr_offset = generate_expr(expr_node->expr);

    FuncExpr *test_void = dynamic_cast<FuncExpr *>(expr_node->expr.get());
    if (test_void == nullptr || (test_void != nullptr && test_void->val_type != ValType::Void)) {
        current_offset -= 4;
    }

    return expr_offset;
}

auto CodeGenerator::if_stmt(IfStmt *if_node) -> std::uint64_t {
    emit("# If statement\n");

    std::uint64_t current_lc = label_counter++;

    std::uint64_t cond_offset = generate_expr(if_node->cond);

    if (if_node->cond->val_type == ValType::Flt) {
        emit("        flw ft0, -{}(fp)\n"
             "        fli ft1, 0\n"
             "        feq.s t0, ft0, ft1\n"
             "        beq t0, zero, _else_branch_{}\n",
             current_offset, current_lc);
    }
    else if (if_node->cond->val_type == ValType::Int) {
        emit("        lw t0, -{}(fp)\n"
             "        beq t0, zero, _else_branch_{}\n",
             current_offset, current_lc);
    }

    current_offset -= 4;

    std::uint64_t if_branch_offset = generate_stmt(if_node->if_branch);

    emit("        j _if_stmt_finish_{}\n"
         "_else_branch_{}:\n",
         current_lc, current_lc);

    std::uint64_t else_branch_offset = 0;

    if (if_node->else_branch != nullptr) {
        else_branch_offset = generate_stmt(if_node->else_branch);
    }

    emit("_if_stmt_finish_{}:\n", current_lc);

    return std::max(std::max(cond_offset, if_branch_offset), else_branch_offset);
}

auto CodeGenerator::for_stmt(ForStmt *for_node) -> std::uint64_t {
    emit("# For stmt\n");

    std::uint64_t required_offset = 0;
    std::uint64_t original_offset = current_offset;
    std::uint64_t current_lc = label_counter++;

    variable_table.emplace_back();

    emit("# For stmt init\n");

    if (std::holds_alternative<VarDecl::Ptr>(for_node->init)) {
        required_offset =
            std::max(required_offset, local_var_decl(std::get<VarDecl::Ptr>(for_node->init).get()));
    }
    else if (std::holds_alternative<Expr::Ptr>(for_node->init)) {
        required_offset =
            std::max(required_offset, generate_expr(std::get<Expr::Ptr>(for_node->init)));

        FuncExpr *test_void = dynamic_cast<FuncExpr *>(std::get<Expr::Ptr>(for_node->init).get());
        if (test_void == nullptr ||
            (test_void != nullptr && test_void->val_type != ValType::Void)) {
            current_offset -= 4;
        }
    }

    emit("# For stmt cond\n"
         "_for_stmt_start_{}:\n",
         current_lc);

    required_offset = std::max(required_offset, generate_expr(for_node->cond));

    if (for_node->cond->val_type == ValType::Flt) {
        emit("        flw ft0, -{}(fp)\n"
             "        fli ft1, 0\n"
             "        feq.s t0, ft0, ft1\n"
             "        beq t0, zero, _for_stmt_end_{}\n",
             current_offset, current_lc);
    }
    else if (for_node->cond->val_type == ValType::Int) {
        emit("        lw t0, -{}(fp)\n"
             "        beq t0, zero, _for_stmt_end_{}\n",
             current_offset, current_lc);
    }

    current_offset -= 4;

    emit("# For stmt body\n");

    required_offset = std::max(required_offset, generate_stmt(for_node->stmt));

    emit("# For stmt iter\n");

    required_offset = std::max(required_offset, generate_expr(for_node->iter));

    emit("        j _for_stmt_start_{}\n"
         "_for_stmt_end_{}:",
         current_lc, current_lc);

    current_offset = original_offset;

    return required_offset;
}

auto CodeGenerator::while_stmt(WhileStmt *while_node) -> std::uint64_t {
    emit("# While statement\n");

    std::uint64_t current_lc = label_counter++;

    emit("_while_stmt_start_{}:\n", current_lc);

    std::uint64_t cond_offset = generate_expr(while_node->cond);

    if (while_node->cond->val_type == ValType::Flt) {
        emit("        flw ft0, -{}(fp)\n"
             "        fli ft1, 0\n"
             "        feq.s t0, ft0, ft1\n"
             "        beq t0, zero, _while_stmt_end_{}\n",
             current_offset, current_lc);
    }
    else if (while_node->cond->val_type == ValType::Int) {
        emit("        lw t0, -{}(fp)\n"
             "        beq t0, zero, _while_stmt_end_{}\n",
             current_offset, current_lc);
    }

    current_offset -= 4;

    std::uint64_t body_offset = generate_stmt(while_node->stmt);

    emit("        j _while_stmt_start_{}\n"
         "_while_stmt_end_{}:\n",
         current_lc, current_lc);

    return std::max(cond_offset, body_offset);
}

auto CodeGenerator::return_stmt(ReturnStmt *return_node) -> std::uint64_t {
    emit("# Return stmt\n");

    if (return_node->expr == nullptr) {
        emit("        j _end_{}\n", current_function);

        return 0;
    }

    std::uint64_t expr_offset = generate_expr(return_node->expr);

    if (function_table.at(current_function).type == ValType::Flt &&
        return_node->expr->val_type == ValType::Int) {
        emit("        lw t0, -{}(fp)\n"
             "        fcvt.s.w ft0, t0\n"
             "        sw ft0, -{}(fp)\n",
             current_offset, current_offset);
    }

    if (function_table.at(current_function).type == ValType::Flt) {
        emit("        flw fa0, -{}(fp)\n", current_offset);
    }
    else if (function_table.at(current_function).type == ValType::Int) {
        emit("        lw a0, -{}(fp)\n", current_offset);
    }

    current_offset -= 4;

    emit("        j _end_{}\n", current_function);

    return expr_offset;
}

// expr
auto CodeGenerator::generate_expr(Expr::Ptr &expr) -> std::uint64_t {
    BinExpr *bin_node = dynamic_cast<BinExpr *>(expr.get());
    FuncExpr *func_node = dynamic_cast<FuncExpr *>(expr.get());

    switch (expr->expr_type) {
    case ExprType::LValue:
        return lvalue(dynamic_cast<LValue *>(expr.get()), false);

    case ExprType::Const:
        return const_expr(dynamic_cast<ConstExpr *>(expr.get()));

    case ExprType::Bin:
        switch (bin_node->op) {
        case OpType::Add:
        case OpType::Sub:
        case OpType::Mul:
        case OpType::Div:
        case OpType::Cma:
            return bin_arith_expr(bin_node);

        case OpType::Mov:
            return bin_assign_expr(bin_node);

        case OpType::Lt:
        case OpType::Gt:
        case OpType::Leq:
        case OpType::Geq:
        case OpType::Eq:
        case OpType::Neq:
            return bin_comp_expr(bin_node);

        case OpType::Or:
        case OpType::And:
            return bin_logic_expr(bin_node);

        default:
            // unreachable
            return 0;
        }

    case ExprType::Unary:
        return unary_expr(dynamic_cast<UnaryExpr *>(expr.get()));

    case ExprType::Func:
        if (func_node->name == "read" || func_node->name == "fread" || func_node->name == "write") {
            return lib_func_expr(func_node);
        }
        else {
            return func_expr(func_node);
        }
    }
}

auto CodeGenerator::lvalue(LValue *lvalue_node, bool is_assign) -> std::uint64_t {
    emit("# Get variable {} for {}\n", lvalue_node->name, is_assign ? "assignment" : "value");

    VarInfo info = get_variable(lvalue_node->name);
    current_offset += 8;

    switch (info.kind) {
    case VarKind::Global:
        emit("        la t0, _{}\n"
             "        sd t0, -{}(fp)\n",
             lvalue_node->name, current_offset);
        break;

    case VarKind::Local:
        emit("        addi t0, fp, -{}\n"
             "        sd t0, -{}(fp)\n",
             info.offset, current_offset);
        break;

    case VarKind::Argument:
        if (!info.dims.empty()) {
            emit("        addi t0, fp, -{}\n"
                 "        ld t0, 0(t0)\n"
                 "        sd t0, -{}(fp)\n",
                 info.offset, current_offset);
        }
        else {
            emit("        addi t0, fp, -{}\n"
                 "        sd t0, -{}(fp)\n",
                 info.offset, current_offset);
        }
        break;
    }

    std::uint64_t required_offset = 0;

    for (std::uint64_t i = 0; i < lvalue_node->dims.size(); i++) {
        emit("# Index {}\n", i);

        required_offset = std::max(required_offset, generate_expr(lvalue_node->dims[i]));

        std::uint64_t jump_len = 4;

        for (std::uint64_t j = i + 1; j < info.dims.size(); j++) {
            jump_len *= info.dims[j];
        }

        emit("        lw t0, -{}(fp)\n"
             "        li t1, {}\n"
             "        mulw t1, t0, t1\n"
             "        ld t0, -{}(fp)\n"
             "        add t0, t0, t1\n"
             "        sd t0, -{}(fp)\n",
             current_offset, jump_len, current_offset - 4, current_offset - 4);

        current_offset -= 4;
    }

    if (!is_assign && lvalue_node->dims.size() == info.dims.size()) {
        if (info.type == ValType::Flt) {
            emit("        ld t0, -{}(fp)\n"
                 "        flw ft0, 0(t0)\n"
                 "        fsw ft0, -{}(fp)\n",
                 current_offset, current_offset - 4);
        }
        else if (info.type == ValType::Int) {
            emit("        ld t0, -{}(fp)\n"
                 "        lw t0, 0(t0)\n"
                 "        sw t0, -{}(fp)\n",
                 current_offset, current_offset - 4);
        }

        current_offset -= 4;
    }

    return required_offset;
}

auto CodeGenerator::const_expr(ConstExpr *const_node) -> std::uint64_t {
    current_offset += 4;

    if (const_node->val_type == ValType::Int) {
        std::int32_t const_int = std::stoi(std::string(const_node->value));

        emit("# Make const int: {}\n"
             "        li t0, {}\n"
             "        sw t0, -{}(fp)\n",
             const_int, const_int, current_offset);
    }
    else if (const_node->val_type == ValType::Flt) {
        float const_float = std::stof(std::string(const_node->value));

        emit("# Make const float: {}\n"
             "        fli ft0, {}\n"
             "        fsw ft0, -{}(fp)\n",
             const_float, const_float, current_offset);
    }

    return current_offset;
}

auto CodeGenerator::bin_arith_expr(BinExpr *bin_node) -> std::uint64_t {
    std::uint64_t lhs_offset = generate_expr(bin_node->lhs);

    if (bin_node->lhs->val_type == ValType::Int && bin_node->val_type == ValType::Flt) {
        emit("# Turn lhs into float\n"
             "        lw t0, -{}(fp)\n"
             "        fcvt.s.w ft0, t0\n"
             "        fsw ft0, -{}(fp)\n",
             current_offset, current_offset);
    }

    std::uint64_t rhs_offset = generate_expr(bin_node->rhs);

    if (bin_node->rhs->val_type == ValType::Int && bin_node->val_type == ValType::Flt) {
        emit("# Turn rhs into float\n"
             "        lw t0, -{}(fp)\n"
             "        fcvt.s.w ft0, t0\n"
             "        fsw ft0, -{}(fp)\n",
             current_offset, current_offset);
    }

#define gen_arith_op(op)                                                                           \
    do {                                                                                           \
        if (bin_node->val_type == ValType::Flt) {                                                  \
            emit("float\n"                                                                         \
                 "        flw ft0, -{}(fp)\n"                                                      \
                 "        flw ft1, -{}(fp)\n"                                                      \
                 "        f" #op ".s ft0, ft0, ft1\n"                                              \
                 "        fsw ft0, -{}(fp)\n",                                                     \
                 current_offset - 4, current_offset, current_offset - 4);                          \
        }                                                                                          \
        else if (bin_node->val_type == ValType::Int) {                                             \
            emit("int\n"                                                                           \
                 "        lw t0, -{}(fp)\n"                                                        \
                 "        lw t1, -{}(fp)\n"                                                        \
                 "        " #op "w t0, t0, t1\n"                                                   \
                 "        sw t0, -{}(fp)\n",                                                       \
                 current_offset - 4, current_offset, current_offset - 4);                          \
        }                                                                                          \
    } while (0)

    switch (bin_node->op) {
    case OpType::Add:
        emit("# Binary operator + between ");
        gen_arith_op(add);
        break;

    case OpType::Sub:
        emit("# Binary operator - between ");
        gen_arith_op(sub);
        break;

    case OpType::Mul:
        emit("# Binary operator * between ");
        gen_arith_op(mul);
        break;

    case OpType::Div:
        emit("# Binary operator / between ");
        gen_arith_op(div);
        break;

    // idk why this is here
    case OpType::Cma:
        if (bin_node->val_type == ValType::Flt) {
            emit("# Binary operator comma with float on rhs\n"
                 "        flw t0 -{}(fp)\n"
                 "        fsw t0 -{}(fp)\n",
                 current_offset, current_offset - 4);
        }
        else if (bin_node->val_type == ValType::Int) {
            emit("# Binary operator comma with int on rhs\n"
                 "        lw t0 -{}(fp)\n"
                 "        sw t0 -{}(fp)\n",
                 current_offset, current_offset - 4);
        }
        break;

    default:
    }

#undef gen_arith_op

    current_offset -= 4;

    return std::max(lhs_offset, rhs_offset);
}

auto CodeGenerator::bin_assign_expr(BinExpr *bin_node) -> std::uint64_t {
    emit("# Binary operator = between {}\n",
         bin_node->rhs->val_type == ValType::Flt ? "float" : "int");

    std::uint64_t lhs_offset = lvalue(dynamic_cast<LValue *>(bin_node->lhs.get()), true);
    std::uint64_t rhs_offset = generate_expr(bin_node->rhs);

    if (bin_node->rhs->val_type == ValType::Flt) {
        emit("        ld t0, -{}(fp)\n"
             "        flw ft1, -{}(fp)\n"
             "        fsw ft1, 0(t0)\n"
             "        fsw ft1, -{}(fp)\n",
             current_offset - 4, current_offset, current_offset - 8);
    }
    else if (bin_node->lhs->val_type == ValType::Flt && bin_node->rhs->val_type == ValType::Int) {
        emit("        ld t0, -{}(fp)\n"
             "        lw t1, -{}(fp)\n"
             "        fcvt.s.w ft1, t1\n"
             "        fsw ft1, 0(t0)\n"
             "        fsw ft1, -{}(fp)\n",
             current_offset - 4, current_offset, current_offset - 8);
    }
    else if (bin_node->rhs->val_type == ValType::Int) {
        emit("        ld t0, -{}(fp)\n"
             "        lw t1, -{}(fp)\n"
             "        sw t1, 0(t0)\n"
             "        sw t1, -{}(fp)\n",
             current_offset - 4, current_offset, current_offset - 8);
    }

    current_offset -= 8;

    return std::max(lhs_offset, rhs_offset);
}

auto CodeGenerator::bin_comp_expr(BinExpr *bin_node) -> std::uint64_t {
    std::uint64_t lhs_offset = generate_expr(bin_node->lhs);

    if (bin_node->lhs->val_type == ValType::Int && bin_node->rhs->val_type == ValType::Flt) {
        emit("# Turn lhs into float\n"
             "        lw t0, -{}(fp)\n"
             "        fcvt.s.w ft0, t0\n"
             "        fsw ft0, -{}(fp)\n",
             current_offset, current_offset);
    }

    std::uint64_t rhs_offset = generate_expr(bin_node->rhs);

    if (bin_node->rhs->val_type == ValType::Int && bin_node->lhs->val_type == ValType::Flt) {
        emit("# Turn rhs into float\n"
             "        lw t0, -{}(fp)\n"
             "        fcvt.s.w ft0, t0\n"
             "        fsw ft0, -{}(fp)\n",
             current_offset, current_offset);
    }

    bool is_float =
        bin_node->lhs->val_type == ValType::Flt || bin_node->rhs->val_type == ValType::Flt;

#define gen_comp_op(r0, r1)                                                                        \
    do {                                                                                           \
        if (is_float) {                                                                            \
            emit("float\n"                                                                         \
                 "        flw ft0, -{}(fp)\n"                                                      \
                 "        flw ft1, -{}(fp)\n"                                                      \
                 "        flt.s t0, ft" #r0 ", ft" #r1 "\n",                                       \
                 current_offset - 4, current_offset);                                              \
        }                                                                                          \
        else {                                                                                     \
            emit("int\n"                                                                           \
                 "        lw t0, -{}(fp)\n"                                                        \
                 "        lw t1, -{}(fp)\n"                                                        \
                 "        slt t0, t" #r0 ", t" #r1 "\n",                                           \
                 current_offset - 4, current_offset);                                              \
        }                                                                                          \
    } while (0)

    switch (bin_node->op) {
    case OpType::Lt:
        emit("# Binary operator < between ");
        gen_comp_op(0, 1);
        emit("        sw t0, -{}(fp)\n", current_offset - 4);
        break;

    case OpType::Gt:
        emit("# Binary operator > between ");
        gen_comp_op(1, 0);
        emit("        sw t0, -{}(fp)\n", current_offset - 4);
        break;

    case OpType::Leq:
        emit("# Binary operator <= between ");
        gen_comp_op(1, 0);
        emit("        xori t0, t0, 1\n"
             "        sw t0, -{}(fp)\n",
             current_offset - 4);
        break;

    case OpType::Geq:
        emit("# Binary operator >= between ");
        gen_comp_op(0, 1);
        emit("        xori t0, t0, 1\n"
             "        sw t0, -{}(fp)\n",
             current_offset - 4);
        break;

    case OpType::Eq:
        if (is_float) {
            emit("# Binary operator == between float\n"
                 "        flw ft0, -{}(fp)\n"
                 "        flw ft1, -{}(fp)\n"
                 "        feq.s t0, ft0, ft1\n"
                 "        sw t0, -{}(fp)\n",
                 current_offset - 4, current_offset, current_offset - 4);
        }
        else {
            emit("# Binary operator == between int\n"
                 "        lw t0, -{}(fp)\n"
                 "        lw t1, -{}(fp)\n"
                 "        xor t0, t0, t1\n"
                 "        sltiu t0, t0, 1\n"
                 "        sw t0, -{}(fp)\n",
                 current_offset - 4, current_offset, current_offset - 4);
        }
        break;

    case OpType::Neq:
        if (is_float) {
            emit("# Binary operator == between float\n"
                 "        flw ft0, -{}(fp)\n"
                 "        flw ft1, -{}(fp)\n"
                 "        feq.s t0, ft0, ft1\n"
                 "        xori t0, t0, 1\n"
                 "        sw t0, -{}(fp)\n",
                 current_offset - 4, current_offset, current_offset - 4);
        }
        else {
            emit("# Binary operator == between int\n"
                 "        lw t0, -{}(fp)\n"
                 "        lw t1, -{}(fp)\n"
                 "        xor t0, t0, t1\n"
                 "        sltiu t0, t0, 1\n"
                 "        xori t0, t0, 1\n"
                 "        sw t0, -{}(fp)\n",
                 current_offset - 4, current_offset, current_offset - 4);
        }
        break;

    default:
    }

#undef gen_comp_op

    current_offset -= 4;

    return std::max(lhs_offset, rhs_offset);
}

auto CodeGenerator::bin_logic_expr(BinExpr *bin_node) -> std::uint64_t {
    emit("# Binary operator {}\n", bin_node->op == OpType::Or ? "||" : "&&");

    std::uint64_t lhs_offset = generate_expr(bin_node->lhs);

    std::uint64_t current_lc = label_counter++;

    if (bin_node->lhs->val_type == ValType::Flt) {
        emit("        flw ft0, -{}(fp)\n"
             "        fli ft1, 0\n"
             "        feq.s t0, ft0, ft1\n",
             current_offset);
    }
    else if (bin_node->lhs->val_type == ValType::Int) {
        emit("        lw t0, -{}(fp)\n"
             "        sltiu t0, t0, 1\n",
             current_offset);
    }

    if (bin_node->op == OpType::Or) {
        emit("        beq t0, zero, _short_circuit_{}\n", current_lc);
    }
    else if (bin_node->op == OpType::And) {
        emit("        bne t0, zero, _short_circuit_{}\n", current_lc);
    }

    std::uint64_t rhs_offset = generate_expr(bin_node->rhs);

    if (bin_node->rhs->val_type == ValType::Flt) {
        emit("        flw ft0, -{}(fp)\n"
             "        fli ft1, 0\n"
             "        feq.s t0, ft0, ft1\n",
             current_offset);
    }
    else if (bin_node->rhs->val_type == ValType::Int) {
        emit("        lw t0, -{}(fp)\n"
             "        sltiu t0, t0, 1\n",
             current_offset);
    }

    emit("_short_circuit_{}:\n"
         "        xori t0, t0, 1\n"
         "        sw t0, -{}(fp)\n",
         current_lc, current_offset - 4);

    current_offset -= 4;

    return std::max(lhs_offset, rhs_offset);
}

auto CodeGenerator::unary_expr(UnaryExpr *unary_node) -> std::uint64_t {
    std::uint64_t rhs_offset = generate_expr(unary_node->rhs);

    switch (unary_node->op) {
    case OpType::Add:
        if (unary_node->rhs->val_type == ValType::Flt) {
            emit("# Unary operator + on float (empty)\n");
        }
        else if (unary_node->rhs->val_type == ValType::Int) {
            emit("# Unary operator + on int (empty)\n");
        }
        break;

    case OpType::Sub:
        if (unary_node->rhs->val_type == ValType::Flt) {
            emit("# Unary operator - on float\n"
                 "        flw ft0, -{}(fp)\n"
                 "        fneg.s ft0, ft0\n"
                 "        fsw ft0, -{}(fp)\n",
                 current_offset, current_offset);
        }
        else if (unary_node->rhs->val_type == ValType::Int) {
            emit("# Unary operator - on int\n"
                 "        lw t0, -{}(fp)\n"
                 "        sub t0, zero, t0\n"
                 "        sw t0, -{}(fp)\n",
                 current_offset, current_offset);
        }
        break;

    case OpType::Not:
        if (unary_node->rhs->val_type == ValType::Flt) {
            emit("# Unary operator ! on float\n"
                 "        flw ft0, -{}(fp)\n"
                 "        fli ft1, 0\n"
                 "        feq.s t0, ft0, ft1\n"
                 "        sw t0, -{}(fp)\n",
                 current_offset, current_offset);
        }
        else if (unary_node->rhs->val_type == ValType::Int) {
            emit("# Unary operator ! on int\n"
                 "        lw t0, -{}(fp)\n"
                 "        sltiu t0, 1\n"
                 "        sw t0, -{}(fp)\n",
                 current_offset, current_offset);
        }
        break;

    default:
    }

    return rhs_offset;
}

auto CodeGenerator::func_expr(FuncExpr *func_node) -> std::uint64_t {
    emit("# Func call \"{}\"\n", func_node->name);

    FuncInfo info = function_table.at(func_node->name);
    std::uint64_t arg_id = 0;

    std::uint64_t required_offset = 0;

    for (Expr::Ptr &arg : func_node->args) {
        std::uint64_t original_offset = current_offset;

        required_offset = std::max(required_offset, generate_expr(arg));

        if (current_offset - original_offset == 8) {
            emit("        ld a{}, -{}(fp)\n", arg_id, current_offset);

            current_offset -= 8;
        }
        else if (current_offset - original_offset == 4 && arg->val_type == ValType::Flt) {
            emit("        flw fa{}, -{}(fp)\n", arg_id, current_offset);

            current_offset -= 4;
        }
        else if (current_offset - original_offset == 4 && arg->val_type == ValType::Int &&
                 info.params[arg_id] == ValType::Flt) {
            emit("        lw t0, -{}(fp)\n"
                 "        fcvt.s.w ft0, t0\n"
                 "        mv fa{}, ft0\n",
                 current_offset, arg_id);

            current_offset -= 4;
        }
        else if (current_offset - original_offset == 4 && arg->val_type == ValType::Int) {
            emit("        lw a{}, -{}(fp)\n", arg_id, current_offset);

            current_offset -= 4;
        }

        arg_id += 1;
    }

    emit("        call _{}\n", func_node->name);

    if (func_node->val_type == ValType::Flt) {
        current_offset += 4;

        emit("        sw fa0, -{}(fp)\n", current_offset);
    }
    else if (func_node->val_type == ValType::Int) {
        current_offset += 4;

        emit("        sw a0, -{}(fp)\n", current_offset);
    }

    return required_offset;
}

auto CodeGenerator::lib_func_expr(FuncExpr *func_node) -> std::uint64_t {
    emit("# Func call \"{}\"\n", func_node->name);

    std::uint64_t return_val = 0;

    if (func_node->name == "read") {
        current_offset += 4;

        emit("        call read_int\n"
             "        sw a0, -{}(fp)\n",
             current_offset);

        return_val = current_offset;
    }
    else if (func_node->name == "fread") {
        current_offset += 4;

        emit("        call read_fp\n"
             "        fsw fa0, -{}(fp)\n",
             current_offset);

        return_val = current_offset;
    }
    else if (func_node->name == "write" && func_node->args[0]->val_type == ValType::Int) {
        std::uint64_t arg_offset = generate_expr(func_node->args[0]);

        emit("        lw a0, -{}(fp)\n"
             "        call write_int\n",
             current_offset);

        current_offset -= 4;

        return_val = arg_offset;
    }
    else if (func_node->name == "write" && func_node->args[0]->val_type == ValType::Flt) {
        std::uint64_t arg_offset = generate_expr(func_node->args[0]);

        emit("        flw fa0, -{}(fp)\n"
             "        call write_fp\n",
             current_offset);

        current_offset -= 4;

        return_val = arg_offset;
    }
    else if (func_node->name == "write" && func_node->args[0]->val_type == ValType::Str) {
        std::uint64_t current_lc = label_counter++;

        emit("        la a0, _str_{}\n"
             "        call write_str\n",
             current_lc);

        string_table.insert({std::format("_str_{}", current_lc),
                             dynamic_cast<ConstExpr *>(func_node->args[0].get())->value});

        return_val = current_offset;
    }

    return return_val;
}