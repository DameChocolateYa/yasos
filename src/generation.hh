/*
 * yasos - a compiler for yasos language
 * Copyright (c) 2025-2026 DameChocolateYa
 * Licensed under the BSD 3-Clause License.
 * See LICENSE file in the project root for full license text.
 */

#pragma once

#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Type.h>
#include <unistd.h>

#include <any>
#include <cctype>
#include <cstdlib>
#include <map>
#include <set>
#include <sstream>
#include <stack>
#include <string>
#include <unordered_map>

#include "error.hh"
#include "global.hh"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Verifier.h"
#include "parser.hh"

static std::string escape_string(const std::string &raw);

void initialize_func_map();
void initialize_func_ret_map();
void initialize_str_property_map();
void initialize_str_ret_property_map();

enum ArgRequired { Yes, No };

void check_func_args(
    const std::vector<NodeExprPtr> &args,
    const std::unordered_multimap<ArgType, ArgRequired> &required_args);

extern std::unordered_map<std::string, Type> known_function_types;

extern int main_func_declared;

enum class PrintType : int { Int = 0, Float = 1, Str = 2, CR = 3 };

enum class Mode {
  Global,
  Function,
  Impl,
  Mod,
  Loop,
};

extern std::vector<std::string> m_mod;
extern std::unordered_map<std::string, std::string> m_fnc_mod;
extern std::unordered_map<std::string, Type> m_fnc_rets;

extern std::unordered_map<std::string, std::pair<Type, std::vector<Type>>>
    declared_funcs;


enum class PreprocessorType {
  Compiler,
  UserDefined
};
extern std::unordered_map<std::string, PreprocessorType> m_preprocessor_bool;
extern std::unordered_map<std::string, std::pair<std::vector<Token>, PreprocessorType>> m_preprocessor;

typedef enum { TYPE_INT, TYPE_CHAR, TYPE_DOUBLE } TypeTag;

typedef struct {
  TypeTag type;
  union {
    int i;
    char *s;
    double d;
  } value;
} AnyValue;

extern llvm::LLVMContext TheContext;
extern bool global_init_block_existence;

class Generator {
 private:
 public:
  Mode current_mode = Mode::Global;
  std::string current_func = "";
  Mode mod;
  std::string current_mod = "";
  std::stringstream function_buffer, main_buffer;
  std::unique_ptr<llvm::Module> TheModule;

  llvm::IRBuilder<> Builder;
  std::unique_ptr<llvm::Module> ModModule;

  struct Var {
    Var *parent = nullptr;
    llvm::Type *type;  // This can be a pointer to i32 for example
    llvm::Type
        *base_type;  // And this the base, for example i32 (primitive data)
    Type meta_type;  // just compiler's type
    std::string name;
    llvm::Value *var_ptr;
    bool is_mutable;
    bool is_globl;

    bool is_owner = false;
    bool is_borrowed = false;
    bool moved = false; // true by default beacause then we can give error if programmer tries to use an uninitialized variable

    std::string struct_template = "";
    bool is_arg = false;
    bool destroy_after_scoup = true;

    bool is_inline;
    std::optional<NodeExpr> inline_expr;

    bool operator<(const Var &other) const {
      if (name != other.name) return name < other.name;
      return parent < other.parent;
    }
  };
  struct GlobVar {
    NodeExpr expr;
    Type type;
    std::string name;
    int is_mutable;
    bool is_declared = true;
    std::string struct_template = "";
  };

  struct FuncParamInfo {
    Type source_type;
    llvm::Type *abi_type;
    bool indirect;
  };

  struct FuncRetInfo {
    Type source_type;
    llvm::Type *abi_type;
    bool indirect;
  };

  struct Func {
    std::string name;
    std::vector<std::pair<std::string, FuncParamInfo>> args;
    FuncRetInfo ret_info;
    bool in_line;
    llvm::Function *llvm_func;
    llvm::FunctionType *llvm_functype;
    std::vector<NodeStmt> code_branch;  // just in case it is an inline function
    std::string source_code; // If it uses generic types
    bool no_discard = false;
  };

  // More shit for structs
  struct StructFieldInfo {
    int index;
    Type meta_type;
    llvm::Type *llvm_type;
    bool is_struct;
    std::string struct_name;
  };

  struct StructInfo {
    std::string name;
    Type type;
    llvm::StructType *llvm_type;
  };

  std::string filename;

  NodeProg m_prog;
  std::stringstream m_output;
  size_t m_stack_size = 0;
  size_t m_stack_size_rel = 0;  // Used only for rsp (NOT RBP)
  std::map<std::string, Var> m_vars;
  std::map<std::string, NodeExpr> m_raw_var_exprs;
  std::map<std::string, std::pair<int, int>> m_lists;
  std::unordered_map<std::string, GlobVar> m_glob_vars;
  std::vector<std::string> m_vars_order;

  std::unordered_map<std::string,
                     std::pair<llvm::Type *, std::vector<llvm::Type *>>>
      declared_funcs;
      
  std::unordered_map<std::string, std::vector<Var>> m_fnc_args;
  std::unordered_map<std::string, Type> m_fnc_custom_ret;
  std::vector<std::string> m_string_literals;
  std::vector<float> m_float_literals;
  std::stack<std::pair<llvm::BasicBlock *,
                       std::pair<llvm::BasicBlock *, llvm::BasicBlock *>>>
      stmt_orde;  // 1 - start | 2- end | 3- update (for)
  std::unordered_map<std::string, llvm::BasicBlock *> m_declared_blocks;

  std::map<std::string, StructInfo> m_struct_templates;

  std::map<std::string, std::map<std::string, std::pair<int, llvm::Type *>>>
      m_struct_arg_templates;
  std::map<std::string, std::map<std::string, StructFieldInfo>> m_struct_field_info; // struct name, field name, field info

  std::map<std::string, std::vector<NodeExpr>> m_vars_in_structs;
  std::vector<NodeExpr> m_struct_temp_args;  // shitty way
  std::unordered_map<std::string, std::pair<NodeStmtStruct, std::vector<Type>>> generic_structs;

  std::vector<Func> m_funcs;
  std::unordered_map<std::string, std::pair<NodeStmtDefFunc, std::vector<Type>>> generic_functions; // Generic functions + compiler definitions -> Type is the generated types

  std::unordered_map<std::string, std::map<std::string, int>> m_enums;

  llvm::AllocaInst *return_slot;
  bool returned = false;
  llvm::BasicBlock *current_clean_block;
  llvm::BasicBlock *current_generic_section_block;
  llvm::BasicBlock *global_init_block;

  bool stack_aligned_in_call = false;

  bool is_header = false;

  std::string last_struct_template_name = "";

  bool write_stmt = true;
  std::stringstream buf;

  static size_t size_of(Type::Kind type, Generator *gen) {
    switch (type) {
      case Type::Kind::Int:
        return 4;
      case Type::Kind::Str:
        return 8;
      case Type::Kind::Float:
        return 8;
      case Type::Kind::Any:
        return 8;
      case Type::Kind::None:
        return 1;
      case Type::Kind::UserDefined:
        break;
      default:
        return 8;
    }

    return 8;
  }

  static std::string reg_transform(const std::string &reg, size_t bytes) {}

  inline void write(const std::string &output, int newline = true) {
    if (!write_stmt) {
      buf << output << (newline ? "\n" : "");
      return;
    }

    if (current_mode == Mode::Function)
      function_buffer << output << (newline ? "\n" : "");
    else
      main_buffer << output << (newline ? "\n" : "");
  }

  inline Var insert_var(const std::string &name, Var *parent, llvm::Type *type,
                        llvm::Type *base_type, Type meta_type,
                        llvm::Value *var_ptr, bool is_mutable = true,
                        bool is_globl = false, std::string struct_template = "",
                        bool is_arg = false) {
    m_vars.insert({name, Var{.parent = parent,
                             .type = type,
                             .base_type = base_type,
                             .meta_type = meta_type,
                             .name = name,
                             .var_ptr = var_ptr,
                             .is_mutable = is_mutable,
                             .is_globl = is_globl,
                             .is_owner = false,
                             .is_borrowed = false,
                             .struct_template = struct_template,
                             .is_arg = is_arg}});
    m_vars_order.push_back(name);
    return m_vars.at(name);
  }

  inline explicit Generator(NodeProg root, std::string filename,
                            std::unique_ptr<llvm::Module> module)
      : m_prog(std::move(root)),
        filename(filename),
        Builder(TheContext),
        ModModule(std::move(module)) {}

  std::vector<std::string> libraries;
  std::vector<std::string> libpaths;
  std::vector<std::string> include_directories;

  llvm::Value *gen_expr(const NodeExpr &expr, bool as_lvalue = false,
                        bool get_pointer = false, bool no_val = false);
  void gen_stmt(NodeStmt &stmt, bool avoid_code_generation = false);
  void gen_prog(bool avoid_code_generation = false);
};

std::string escape_string(const std::string &s) {
  std::string result;
  result.reserve(s.size());
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '\\' && i + 1 < s.size()) {
      char next = s[i + 1];
      if (next == 'n') {
        result += '\n';
        ++i;
      } else if (next == 't') {
        result += '\t';
        ++i;
      } else if (next >= '0' && next <= '7') {
        int value = 0;
        size_t j = i + 1;
        int count = 0;

        while (j < s.size() && count < 3 && s[j] >= '0' && s[j] <= '7') {
          value = (value << 3) + (s[j] - '0');
          ++j;
          ++count;
        }

        result += static_cast<char>(value);
        i = j - 1;
      } else if (next == '\\') {
        result += '\\';
        ++i;
      } else {
        result += '\\';
      }
    } else {
      result += s[i];
    }
  }
  return result;
}
