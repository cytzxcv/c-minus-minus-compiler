#include "code_generator.hpp"

#include <cstdint>
#include <format>
#include <string>
#include <string_view>

VarInfo::VarInfo(TypeInfo type_, std::uint64_t offset_) : type(type_), offset(offset_) { }

FuncInfo::FuncInfo() : param() { }

CodeGenerator::CodeGenerator() : output("") { }

auto CodeGenerator::generate(Prog &prog) -> std::string {
    // todo
    (void)prog;
    return "";
}

auto CodeGenerator::generate_decl(Decl::Ptr &decl) -> void {
    // todo
    (void)decl;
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
         "_frame_size_{}: .word {}\n\n",
         name, name, name, frame_size);
}

auto CodeGenerator::func_decl(FuncDecl *func_node) -> void {
    func_prologue(func_node->name);

    // std::uint64_t frame_size = block_stmt(dynamic_cast<BlockStmt>(func_node->body.get()));

    // func_epilogue(func_node->name, frame_size);
}

auto CodeGenerator::type_decl(TypeDecl *type_node) -> void {
    // todo
    (void)type_node;
}

auto CodeGenerator::var_decl(VarDecl *var_node) -> void {
    // todo
    (void)var_node;
}