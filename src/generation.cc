/*
 * yasos - a compiler for yasos language
 * Copyright (c) 2025-2026 DameChocolateYa
 * Licensed under the BSD 3-Clause License.
 * See LICENSE file in the project root for full license text.
 */

#include "generation.hh"

#include <llvm/Analysis/InstructionSimplify.h>
#include <llvm/Analysis/TargetLibraryInfo.h>
#include <llvm/IR/Attributes.h>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Constant.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/GlobalValue.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Instruction.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Intrinsics.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Type.h>
#include <llvm/IR/Value.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Linker/Linker.h>
#include <llvm/Support/Alignment.h>
#include <llvm/Support/Casting.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/Transforms/Utils/Cloning.h>
#include <llvm/Transforms/Utils/ModuleUtils.h>
#include <llvm/TargetParser/Triple.h>
#include <llvm/Target/TargetMachine.h>
#include <llvm/MC/TargetRegistry.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/TargetParser/Host.h>
#include <sys/types.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <variant>

#include "error.hh"
#include "filesys.hh"
#include "global.hh"
#include "lexer.hh"
#include "parser.hh"

namespace fs = std::filesystem;

int main_func_declared = false;

std::vector<std::string> modules;

std::vector<std::string> m_mod;
std::unordered_map<std::string, std::string> m_fnc_mod;
std::unordered_map<std::string, Type> m_fnc_rets;

std::unordered_map<std::string, PreprocessorType> m_preprocessor_bool;
std::unordered_map<std::string, std::pair<std::vector<Token>, PreprocessorType>> m_preprocessor;

std::map<std::string, NodeExpr> m_raw_var_exprs;

llvm::LLVMContext TheContext;

struct Func {
  std::string name;
  std::vector<ArgType> args;
};

std::unordered_map<std::string,
                   std::function<void(const NodeStmtCall &, Generator *)>>
    function_handlers;
std::unordered_map<std::string,
                   std::function<void(const NodeExprCall &, Generator *)>>
    function_ret_handlers;
// std::vector<Func> decfuncs;

std::unordered_map<std::string, std::function<void(const NodeExprProperty &,
                                                   Generator *, int)>>
    str_ret_property;
std::unordered_map<std::string, std::function<void(const NodeStmtProperty &,
                                                   Generator *, int)>>
    str_property;

bool global_init_block_existence = false;

std::optional<Type> context_type = std::nullopt;
std::optional<Type> last_box_type = std::nullopt;

static bool is_int(const NodeExpr &expr) {
  return std::holds_alternative<NodeExprIntLit>(expr.var);
}
static bool is_str(const NodeExpr &expr) {
  return std::holds_alternative<NodeExprStrLit>(expr.var);
}
static bool is_float(const NodeExpr &expr) {
  return std::holds_alternative<NodeExprFloatLit>(expr.var);
}
static bool is_ident(const NodeExpr &expr) {
  return std::holds_alternative<NodeExprIdent>(expr.var);
}
static bool is_call(const NodeExpr &expr) {
  return std::holds_alternative<NodeExprCall>(expr.var);
}

static std::optional<bool> is_constant_value(Generator *gen,
                                             const llvm::Value *val) {
  if (auto *CI = llvm::dyn_cast<llvm::ConstantInt>(val)) {
    if (CI->getBitWidth() == 1) return CI->isOne();
  }

  const llvm::Instruction *ins = llvm::dyn_cast<llvm::Instruction>(val);

  if (!ins) return std::nullopt;

  llvm::SimplifyQuery query(gen->ModModule->getDataLayout());

  llvm::Value *simplified =
      llvm::simplifyInstruction(const_cast<llvm::Instruction *>(ins), query);

  auto *CI = llvm::dyn_cast_or_null<llvm::ConstantInt>(simplified);

  if (!CI || CI->getBitWidth() != 1) return std::nullopt;

  return CI->isOne();
}

static bool is_string_in_vec(const std::string &string,
                             const std::vector<std::string> &vector) {
  for (const auto &elem : vector) {
    if (string == elem) return true;
  }
  return false;
}

static bool is_big_struct(llvm::Type *ty, Generator *gen) {
  if (ty == nullptr || !ty->isStructTy()) return false;
  const llvm::DataLayout &DL = gen->ModModule->getDataLayout();
  uint64_t size_in_bytes = DL.getTypeAllocSize(ty);

  return size_in_bytes > 16;
}

llvm::Value *str_to_val(Generator *gen, const std::string &value) {
  llvm::Constant *str_constant =
      llvm::ConstantDataArray::getString(TheContext, value, true);

  llvm::GlobalVariable *g_var_str = new llvm::GlobalVariable(
      *gen->ModModule, str_constant->getType(), false,
      llvm::GlobalValue::PrivateLinkage, str_constant, ".str");
  g_var_str->setUnnamedAddr(llvm::GlobalValue::UnnamedAddr::Global);
  g_var_str->setAlignment(llvm::Align(1));

  llvm::Constant *zero =
      llvm::ConstantInt::get(llvm::Type::getInt32Ty(TheContext), 0);
  llvm::Constant *indices[] = {zero, zero};

  llvm::Constant *str_ptr = llvm::ConstantExpr::getGetElementPtr(
      str_constant->getType(), g_var_str, indices);

  return str_ptr;
}

static std::string get_type_as_str(Type ty) {
  std::string ty_str;
  if (ty.is_borrowed) ty_str += "borrow ";

  if (ty.is_ref) {
    ty_str += "&" + get_type_as_str(*ty.pointee);
    return ty_str;
  }

  switch (ty.kind) {
    case Type::Kind::Int:
      ty_str += "i32";
      break;
    case Type::Kind::I64:
      ty_str += "i64";
      break;
    case Type::Kind::Float:
      ty_str += "double";
      break;
    case Type::Kind::Boolean:
      ty_str += "bool";
      break;
    case Type::Kind::Str:
      ty_str += "str";
      break;
    case Type::Kind::Char:
      ty_str += "char";
      break;
    case Type::Kind::Any:
      ty_str += "&any";
      break;
    default:
      ty_str += ty.user_type;
  }

  return ty_str;
}

static std::string get_mangled_generic_name(std::string base_name,
                                            std::vector<Type> types,
                                            bool add_mod = true) {
  std::string type_prefix;
  for (const auto &ty : types) {
    type_prefix += get_type_as_str(ty);
  }
  std::string new_name = type_prefix + base_name;

  if (add_mod) {
    for (const auto &mod : m_mod) {
      new_name.append("$MOD" + mod);
    }
  }

  return new_name;
}

struct TypeMapping {
  llvm::Type *type;
  llvm::Type *base_type;

  Type meta_type;
  Type base_meta_type;
};

TypeMapping map_type_to_llvm(Type t, Generator *gen, bool is_ref = false,
                             bool none_as_void = false) {
  using Kind = Type::Kind;
  TypeMapping type;
  type.meta_type = t;
  type.base_meta_type = Type{};

  if (t.pointee != nullptr) type.base_meta_type = *t.pointee;

  switch (t.kind) {
    case Kind::Int:
      type.base_type = llvm::Type::getInt32Ty(TheContext);
      if (t.pointee != nullptr) {
        auto pointee_mapping = map_type_to_llvm(*t.pointee, gen);
        type.type = llvm::PointerType::getUnqual(pointee_mapping.type);

        type.base_type = pointee_mapping.type;
      } else {
        type.type = type.base_type;
      }
      break;
    case Kind::I64:
      type.base_type = llvm::Type::getInt64Ty(TheContext);
      if (t.pointee != nullptr) {
        auto pointee_mapping = map_type_to_llvm(*t.pointee, gen);
        type.type = llvm::PointerType::getUnqual(pointee_mapping.type);
        type.base_type = pointee_mapping.type;
      } else
        type.type = type.base_type;
      break;
    case Kind::Float:
      type.base_type = llvm::Type::getDoubleTy(TheContext);
      if (t.pointee != nullptr) {
        auto pointee_mapping = map_type_to_llvm(*t.pointee, gen);
        type.type = llvm::PointerType::getUnqual(pointee_mapping.type);
        type.base_type = pointee_mapping.type;
      } else
        type.type = type.base_type;

      break;
    case Kind::Boolean:
      type.base_type = llvm::Type::getInt1Ty(TheContext);
      if (t.pointee != nullptr) {
        auto pointee_mapping = map_type_to_llvm(*t.pointee, gen);
        type.type = llvm::PointerType::getUnqual(pointee_mapping.type);
        type.base_type = pointee_mapping.type;
      } else
        type.type = type.base_type;
      break;
    case Kind::Str:
      // Strings son char*, pero usamos la misma recursión si hay punteros a
      // strings
      type.base_type = llvm::Type::getInt8Ty(TheContext);
      if (t.pointee != nullptr) {
        TypeMapping pointee_mapping;
        auto llvm_pointee =
            map_type_to_llvm(*t.pointee, gen, pointee_mapping.type);

        type.type = llvm::PointerType::getUnqual(llvm_pointee.type);
        type.base_type = llvm_pointee.type;
      } else {
        type.type = llvm::PointerType::getUnqual(type.base_type);  // i8*
      }
      break;
    case Kind::Char:
      type.base_type = llvm::Type::getInt8Ty(TheContext);
      if (t.pointee != nullptr) {
        auto pointee_mapping = map_type_to_llvm(*t.pointee, gen);
        type.type = llvm::PointerType::getUnqual(pointee_mapping.type);
        type.base_type = pointee_mapping.type;
      } else
        type.type = type.base_type;
      break;
    case Kind::None:
      if (none_as_void) {
        type.type = llvm::Type::getVoidTy(TheContext);
        type.base_type = nullptr;
      } else {
        type.type = llvm::Type::getInt8Ty(TheContext);  // i32eturn nullptr;
        type.base_type = llvm::Type::getInt8Ty(TheContext);
      }
      break;
    case Kind::List:  // OBSOLETE AND UNSAFE
      type.type =
          llvm::PointerType::getUnqual(llvm::Type::getInt32Ty(TheContext));
      break;
    case Kind::Struct:  // OBSOLETE AND UNSAFE
      /*type.type = llvm::StructType::create(TheContext, t.user_type);
      break;*/
    case Kind::UserDefined:
      t.user_type =
          get_mangled_generic_name(t.user_type, t.template_types, false);

      if (gen->m_struct_templates.contains(t.user_type)) {
        type.base_type = gen->m_struct_templates.at(t.user_type).llvm_type;
        if (t.pointee != nullptr) {
          auto pointee_mapping = map_type_to_llvm(*t.pointee, gen);
          //type.type = llvm::PointerType::getUnqual(pointee_mapping.type);
          type.type = llvm::PointerType::get(TheContext, 0);
          type.base_type = pointee_mapping.type;
        } else
          type.type = type.base_type;
      } else if (gen->generic_structs.contains(t.user_type)) {
      }
      break;

    case Kind::Ptr: {  // NOT RECOMMENDED TO USE. DELETE LATER PLS
      if (!t.pointee) {
        type.base_type = llvm::Type::getInt8Ty(TheContext);
        type.type = llvm::PointerType::getUnqual(type.base_type);
        break;
      }

      auto pointee_mapping = map_type_to_llvm(*t.pointee, gen);

      type.base_type = pointee_mapping.type;
      type.type = llvm::PointerType::getUnqual(type.base_type);
      break;
    }
    case Kind::Any:
      type.base_type = llvm::Type::getInt8Ty(TheContext);
      if (t.pointee != nullptr) {
        auto pointee_mapping = map_type_to_llvm(*t.pointee, gen);
        //type.type = llvm::PointerType::getUnqual(pointee_mapping.type);
        type.type = llvm::PointerType::get(TheContext, 0);
        type.base_type = llvm::Type::getInt8Ty(TheContext);
      } else
        type.type = llvm::PointerType::get(TheContext, 0);
      break;

    default:
      llvm::errs() << "Error: cannot map type kind " << get_type_as_str(t)
                   << " to LLVM\n";
      type.type = nullptr;
      type.base_type = nullptr;
      break;
  }

  if (type.type == nullptr)
    add_error("could not parse type '" + get_type_as_str(t) + "'");
  return type;
}

static llvm::Type *get_base_type_from_opaque(llvm::Type *t) {
  // if (!t->isPointerTy()) return t;

  /*if (t->isIntegerTy())
    return llvm::Type::getInt32Ty(TheContext);*/

  return t;
}

/*static Type get_meta_type(const NodeExpr &e, Generator *gen, bool
get_base_type = true) { if (std::holds_alternative<NodeExprIdent>(e.var)) {
    NodeExprIdent ident = std::get<NodeExprIdent>(e.var);
    const std::string &name = ident.ident.value.value();
    if (gen->m_vars.contains(name)) {
      if (get_base_type)
        return *gen->m_vars.at(name).meta_type.pointee;
      else
        return gen->m_vars.at(name).meta_type;
    }
    return Type{Type::Kind::None};
  } else if (std::holds_alternative<NodeExprDeref>(e.var)) {
    NodeExprDeref deref = std::get<NodeExprDeref>(e.var);
    if (!deref.expr) return Type{Type::Kind::None};
    return *get_meta_type(deref.expr, gen, get_base_type).pointee;
  } else if (std::holds_alternative<NodeExprProperty>(e.var)) {
    NodeExprProperty expr_property = std::get<NodeExprProperty>(e.var);
    llvm::Value *base = gen->gen_expr(*expr_property.base, false, false);
    llvm::Value *base2 = gen->gen_expr(*expr_property.base, false, true);

    if (!base->getType()->isStructTy()) {
      add_error("Expected struct as base", expr_property.line);
      return Type{Type::Kind::None};
    }

    auto struct_info = gen->m_struct_field_info.at(expr_property.path.at(0));
    for (const auto &s : struct_info) {

    }
  }

  return nullptr;

}*/

static llvm::Type *get_type(const NodeExpr &e, Generator *gen,
                            bool get_base_type = true) {
  if (std::holds_alternative<NodeExprIdent>(e.var)) {
    NodeExprIdent ident = std::get<NodeExprIdent>(e.var);
    const std::string &name = ident.ident.value.value();
    if (gen->m_vars.contains(name)) {
      if (get_base_type)
        return gen->m_vars.at(name).base_type;
      else
        return gen->m_vars.at(name).type;
    }
    return nullptr;
  } else if (std::holds_alternative<NodeExprDeref>(e.var)) {
    NodeExprDeref deref = std::get<NodeExprDeref>(e.var);
    if (!deref.expr) return nullptr;
    llvm::Value *val = gen->gen_expr(*deref.expr);
    return val->getType();
  } else if (std::holds_alternative<NodeExprProperty>(e.var)) {
    NodeExprProperty expr_property = std::get<NodeExprProperty>(e.var);
    llvm::Value *base = gen->gen_expr(*expr_property.base, false, false);
    llvm::Value *base2 = gen->gen_expr(*expr_property.base, false, true);

    if (!base->getType()->isStructTy()) {
      add_error("Expected struct as base", expr_property.line);
      return nullptr;
    }

    std::map<std::string, std::pair<int, llvm::Type *>> struct_type =
        gen->m_struct_arg_templates.at(base->getType()->getStructName().str());
    if (struct_type.contains(expr_property.property.value.value())) {
      llvm::Type *opaque_type =
          struct_type.at(expr_property.property.value.value()).second;
      if (get_base_type) return get_base_type_from_opaque(opaque_type);
      return opaque_type;
    }
  }

  return nullptr;
}

bool is_string_literal(llvm::Value *val) {
  if (auto *gv = llvm::dyn_cast<llvm::GlobalVariable>(val)) {
    if (gv->hasInitializer()) {
      auto *init = gv->getInitializer();
      if (auto *cdata = llvm::dyn_cast<llvm::ConstantDataArray>(init)) {
        return cdata->isString();
      }
    }
  }
  return false;
}

static Type replace_user_defined_type_with_generic(Type type, Generator *gen) {
  if (type.kind != Type::Kind::UserDefined) return type;

  const std::string &name = type.user_type;

  return type;
}

static llvm::Type *get_var_type(const std::string &name, Generator *gen) {
  if (gen->m_vars.contains(name)) {
    return gen->m_vars.at(name).type;
  } else if (gen->current_mode == Mode::Function) {
    if (!gen->m_fnc_args.contains(gen->current_func)) {
    }
    for (const auto &arg : gen->m_fnc_args.at(gen->current_func)) {
      if (arg.name == name) {
        return arg.type;
      }
    }
  }
}

static void set_value(Generator *gen, llvm::Value *target, llvm::Value *value) {
}

static bool is_valid_arg(Generator *gen, NodeExprPtr expr, int line) {
  if (!expr) return false;

  const auto &e = *expr;

  if (!std::holds_alternative<NodeExprIdent>(e.var)) {
    return false;
  }

  const auto &identNode = std::get<NodeExprIdent>(e.var);

  if (!identNode.ident.value.has_value()) {
    return false;
  }

  const auto &ident = identNode.ident.value.value();

  auto it = gen->m_vars.find(ident);
  if (it == gen->m_vars.end()) {
    return false;
  }

  const auto &var = it->second;

  if (!var.base_type) {
    return false;
  }

  return true;
}

static bool is_valid_ret_type(Generator *gen, llvm::Type *type, int line) {
  if (type->isStructTy()) {
    const llvm::DataLayout &DL = gen->ModModule->getDataLayout();
    uint64_t size_in_bytes = DL.getTypeAllocSize(type);

    if (size_in_bytes > 16 && !type->isPointerTy()) {
      add_error(
          "Structures greater than 16 bytes need to be passed as pointers",
          line);
      return false;
    }
  }
  return true;
}

static llvm::AllocaInst *CreateEntryBlockAlloca(llvm::Function *TheFunction,
                                                llvm::Type *llvm_type,
                                                const std::string &VarName) {
  llvm::IRBuilder<> TmpB(&TheFunction->getEntryBlock(),
                         TheFunction->getEntryBlock().begin());

  return TmpB.CreateAlloca(llvm_type, nullptr, VarName);
}

static llvm::Value *get_default_value(const Type type, Generator *gen) {
  switch (type.kind) {
    case Type::Kind::Int: {
      llvm::Type *i32_type = llvm::IntegerType::getInt32Ty(TheContext);
      return llvm::ConstantInt::get(i32_type, 0, true);
    }
    default:
      return nullptr;
  }
}

static void generate_struct_definition_from_generic(Generator *gen,
                                                    const std::string &name,
                                                    std::vector<Type> types) {
  if (!gen->generic_structs.contains(name)) return;
  std::string source_code = gen->generic_structs.at(name).first.source_code;

  {
    std::string type_prefix;
    for (const auto &ty : types) {
      type_prefix += get_type_as_str(ty);
    }

    std::string new_name = type_prefix + name;
    size_t pos = source_code.find(name);
    while (pos != std::string::npos) {
      source_code.replace(pos, name.size(), new_name);
      pos = source_code.find(name, pos + new_name.size());
    }
  }

  int i = 0;
  for (const auto &generic :
       gen->generic_structs.at(name).first.generic_names) {
    Type ty = types.at(i++);
    std::string ty_as_str = get_type_as_str(ty);

    size_t pos = source_code.find(generic);
    while (pos != std::string::npos) {
      source_code.replace(pos, generic.size(), ty_as_str);
      pos = source_code.find(generic, pos + ty_as_str.size());
    }
  }

  {
    size_t open_pos = source_code.find("<");
    size_t close_pos = source_code.find("{");
    source_code.erase(source_code.begin() + open_pos,
                      source_code.begin() + close_pos);
  }
  Lexer lexer(std::move(source_code));
  std::vector<Token> tokens = lexer.tokenize();

  Parser parser(std::move(tokens));
  std::optional<NodeProg> prog = parser.parse_prog();

  NodeStmt stmt = prog->stmts.at(0);
  NodeStmtStruct stmt_as_struct = std::get<NodeStmtStruct>(stmt.var);
  NodeStmtStruct generic_stmt = gen->generic_structs.at(name).first;
  stmt = NodeStmt(stmt_as_struct);

  auto *saved_bb = gen->Builder.GetInsertBlock();
  gen->Builder.SetInsertPoint(gen->current_generic_section_block);

  gen->gen_stmt(stmt);

  gen->Builder.ClearInsertionPoint();
  gen->Builder.SetInsertPoint(saved_bb);
}

static void generate_function_definition_from_generic(Generator *gen,
                                                      const std::string &name,
                                                      std::vector<Type> types) {
  std::string source_code = gen->generic_functions.at(name).first.source_code;

  std::string type_prefix;
  for (const auto &ty : types) {
    type_prefix += get_type_as_str(ty);
  }

  std::string n = name;
  size_t pos = n.find("$MOD");

  if (pos != std::string::npos) {
    n.erase(pos);
  }

  std::string new_name = type_prefix + n;
  pos = source_code.find(name);
  while (pos != std::string::npos) {
    source_code.replace(pos, n.size(), new_name);
    pos = source_code.find(n, pos + new_name.size());
  }

  int i = 0;
  for (const auto &generic :
       gen->generic_functions.at(name).first.generic_names) {
    Type ty = types.at(i++);
    std::string ty_as_str = get_type_as_str(ty);

    size_t pos = source_code.find(generic);
    while (pos != std::string::npos) {
      source_code.replace(pos, generic.size(), ty_as_str);
      pos = source_code.find(generic, pos + ty_as_str.size());
    }
  }

  Lexer lexer(std::move(source_code));
  std::vector<Token> tokens = lexer.tokenize();

  Parser parser(std::move(tokens));
  std::optional<NodeProg> prog = parser.parse_prog();

  NodeStmt stmt = prog->stmts.at(0);
  NodeStmtDefFunc generic_stmt = gen->generic_functions.at(name).first;
  NodeStmtDefFunc stmt_as_def_fn = std::get<NodeStmtDefFunc>(stmt.var);
  stmt_as_def_fn.name = Token{TokenType::ident, new_name, generic_stmt.line};
  stmt_as_def_fn.source_code = source_code;
  stmt_as_def_fn.generic = false;
  stmt_as_def_fn.generic_names = {};
  stmt = NodeStmt{stmt_as_def_fn};

  int mod_s = m_mod.size();
  for (const auto &mod : generic_stmt.impls) m_mod.push_back(mod);

  llvm::IRBuilder<>::InsertPoint savedIP(gen->Builder.saveIP());
  llvm::BasicBlock *end_fn_prev = gen->current_clean_block;

  gen->Builder.SetInsertPoint(gen->current_generic_section_block);
  gen->gen_stmt(stmt);

  gen->Builder.restoreIP(savedIP);
  gen->current_clean_block = end_fn_prev;

  while (m_mod.size() > mod_s) m_mod.pop_back();
}

static void clean_after_scope(Generator *gen, int vars_before_scope, int line);
static std::optional<llvm::Value *> call_func(
    const std::string &fn, std::vector<NodeExprPtr> arg_values, Generator *gen,
    int line, bool direct_call = false, bool inexistent_error = true,
    bool calling_from_expr = true) {
  std::vector<llvm::Value *> values;

  llvm::Function *func = nullptr;
  for (const auto &f : gen->m_funcs) {
    if (f.name == fn) {
      func = gen->ModModule->getFunction(fn);
    }
  }

  Generator::Func f;
  for (const auto &ff : gen->m_funcs) {
    if (ff.name == fn) {
      func = ff.llvm_func;
      f = ff;
      break;
    }
  }

  if (f.no_discard && !calling_from_expr) {
    add_error("NO-DISCARD label in function '" + f.name +
                  "', save the value in a discard variable",
              line);
    return std::nullopt;
  }

  llvm::Value *ret_alloca = nullptr;
  if (f.ret_info.indirect) {
    ret_alloca = gen->Builder.CreateAlloca(f.ret_info.abi_type, nullptr,
                                           "ret_" + f.name + "_alloca");
    gen->Builder.CreateStore(llvm::Constant::getNullValue(f.ret_info.abi_type),
                             ret_alloca);
    values.push_back(ret_alloca);
  }

  int i = 0;
  for (const auto &arg_val : arg_values) {
    is_valid_arg(gen, arg_val, line);
    llvm::Value *val = gen->gen_expr(*arg_val, false);

    if (val->getType()->isStructTy() && is_big_struct(val->getType(), gen)) {
      llvm::Value *val_slot = gen->Builder.CreateAlloca(val->getType());
      gen->Builder.CreateStore(val, val_slot);
      val = val_slot;
    }

    values.push_back(val);

    if (m_preprocessor_bool.contains(
            "__YASOS_EXPERIMENTAL_MEMORY_MANAGEMENT__")) {
      auto arg_valid = *arg_val;
      if (std::holds_alternative<NodeExprIdent>(arg_valid.var)) {
        auto ident = std::get<NodeExprIdent>(arg_valid.var);
        gen->m_vars.at(ident.ident.value.value()).is_owner = true;
        if (gen->m_vars.contains(ident.ident.value.value()) &&
            (gen->m_vars.at(ident.ident.value.value()).is_owner ||
             gen->m_vars.at(ident.ident.value.value()).is_borrowed)) {
          for (const auto &func : gen->m_funcs) {
            if (func.name == fn) {
              int var_size = gen->m_vars.size();

              int j = 0;
              for (const auto &arg : func.args) {
                if (i == j) {
                  if (gen->m_vars.at(ident.ident.value.value()).is_borrowed &&
                      arg.second.source_type.is_owner) {
                    add_error("can not give ownership from a borrow\n");
                    return std::nullopt;
                  }
                  gen->m_vars.at(ident.ident.value.value()).moved =
                      arg.second.source_type.is_owner &&
                      !arg.second.source_type.is_borrowed;
                }
                j++;
              }
            }
          }
        }
      }
      i++;
    }
  }

  for (const auto &func : gen->m_funcs) {
    if (func.name == fn && func.in_line) {
      int var_size = gen->m_vars.size();

      if (values.size() < func.args.size()) {
        add_error("not enough arguments passed to inline function", line);
      }

      int i = 0;
      for (const auto &arg : func.args) {
        TypeMapping type = map_type_to_llvm(arg.second.source_type, gen);
        llvm::Value *val = values.at(i++);
        llvm::Function *TheFunction =
            gen->Builder.GetInsertBlock()->getParent();

        llvm::AllocaInst *var_ptr =
            CreateEntryBlockAlloca(TheFunction, type.type, arg.first);
        llvm::Value *store_ptr = var_ptr;
        gen->Builder.CreateStore(val, store_ptr);

        gen->insert_var(arg.first, nullptr, type.type, type.base_type,
                        arg.second.source_type, var_ptr, true, false,
                        arg.second.source_type.user_type, true);
      }

      int n = gen->m_vars.size();
      for (auto stmt : func.code_branch) {
        int return_count = 0;
        llvm::Value *return_val;

        if (std::holds_alternative<NodeStmtRet>(stmt.var)) {
          NodeStmtRet stmt_ret = std::get<NodeStmtRet>(stmt.var);

          if (return_count++ > 0) {
            add_error("Only a return statment is allowed in an inline function",
                      stmt_ret.line);
            return std::nullopt;
          }

          return_val = gen->gen_expr(stmt_ret.value);
          if (!return_val) {
            add_error("Invalid expression", stmt_ret.line);
            return std::nullopt;
          }

          /*for (; gen->m_vars.size() > var_size;) {
            gen->m_vars.erase(std::prev(gen->m_vars.end()));
          }*/
          if (m_preprocessor_bool.contains(
                  "__YASOS_EXPERIMENTAL_MEMORY_MANAGEMENT__")) {
            if (std::holds_alternative<NodeExprIdent>(stmt_ret.value.var)) {
              const auto &val = std::get<NodeExprIdent>(stmt_ret.value.var);
              bool is_func_borrowed_type = false;

              for (const auto &func : gen->m_funcs) {
                if (func.name == gen->current_func)
                  is_func_borrowed_type = func.ret_info.source_type.is_borrowed;
              }

              if (gen->m_vars.contains(val.ident.value.value())) {
                gen->m_vars.at(val.ident.value.value()).moved =
                    gen->m_vars.at(val.ident.value.value()).is_owner &&
                    !gen->m_vars.at(val.ident.value.value()).is_borrowed &&
                    !is_func_borrowed_type;
              }
            }
          }
          clean_after_scope(gen, n, line);
          return return_val;
        }
        gen->gen_stmt(stmt);
      }

      /*for (; gen->m_vars.size() > var_size;) {
        gen->m_vars.erase(std::prev(gen->m_vars.end()));
      }*/
      clean_after_scope(gen, n, line);

      return std::nullopt;
    }
  }

  if (!gen->declared_funcs.contains(fn) || func == nullptr) {
    if (inexistent_error) add_error("Inexistent function (" + fn + ")", line);
    return std::nullopt;
  }

  if (!func->getReturnType()->isVoidTy()) {
    llvm::Value *call = gen->Builder.CreateCall(func, values, fn + "_ret");
    return call;
  } else {
    llvm::Value *call = gen->Builder.CreateCall(func, values);
    if (f.ret_info.indirect) {
      llvm::Value *return_value = gen->Builder.CreateLoad(
          f.ret_info.abi_type, ret_alloca, "ret_" + f.name + "_load");
      return return_value;
    }
  }

  return std::nullopt;
}

static std::optional<llvm::Value *> call_func_raw_args(
    const std::string &fn, std::vector<llvm::Value *> values, Generator *gen,
    int line, bool direct_call = false, bool inexistent_error = true) {
  // llvm::Function *func = gen->ModModule->getFunction(fn);
  llvm::Function *func;
  Generator::Func f;
  for (const auto &ff : gen->m_funcs) {
    if (ff.name == fn) {
      func = ff.llvm_func;
      f = ff;
      break;
    }
  }

  std::vector<llvm::Value *> fixed_values;

  llvm::Value *ret_alloca = nullptr;

  if (f.ret_info.indirect) {
    ret_alloca = gen->Builder.CreateAlloca(
        f.ret_info.abi_type,
        llvm::ConstantInt::get(llvm::Type::getInt32Ty(TheContext), 1),
        "ret_" + f.name + "_alloca");

    gen->Builder.CreateStore(llvm::Constant::getNullValue(f.ret_info.abi_type),
                             ret_alloca);

    fixed_values.push_back(ret_alloca);
  }

  for (auto &arg : values) {
    if (is_big_struct(arg->getType(), gen)) {
      llvm::Value *val_slot = gen->Builder.CreateAlloca(arg->getType());
      gen->Builder.CreateStore(arg, val_slot);
      arg = val_slot;
    }

    fixed_values.push_back(arg);
  }

  if (!gen->declared_funcs.contains(fn) || func == nullptr) {
    if (inexistent_error) add_error("Inexistent function (" + fn + ")", line);
    return std::nullopt;
  }

  if (!func->getReturnType()->isVoidTy()) {
    llvm::Value *call =
        gen->Builder.CreateCall(func, fixed_values, fn + "_ret");
    return call;
  } else {
    llvm::Value *call = gen->Builder.CreateCall(func, fixed_values);
    if (f.ret_info.indirect) {
      llvm::Value *return_value = gen->Builder.CreateLoad(
          f.ret_info.abi_type, ret_alloca, "ret_" + f.name + "_load");
      return return_value;
    }
  }

  return std::nullopt;
}

static void call_destroy(Generator *gen, Generator::Var &var,
                         bool return_as_not_moved = false) {
  if (!var.struct_template.empty() && var.destroy_after_scoup && !var.moved &&
      var.is_owner && !var.is_borrowed) {
    const std::string name = var.name;
    std::string func_name_mangled =
        "destroy" + std::string("$MOD") + var.base_type->getStructName().str();
    if (func_name_mangled == gen->current_func ||
        !gen->declared_funcs.contains(func_name_mangled)) {
          func_name_mangled = "drop" + std::string("$MOD") + var.base_type->getStructName().str();
          if (!gen->declared_funcs.contains(func_name_mangled))
            return;
        }

    llvm::Value *base = var.var_ptr;

    llvm::Value *base_ptr = base;
    llvm::Type *base_type = base->getType();

    llvm::Type *struct_type =
        gen->m_struct_templates.at(var.struct_template).llvm_type;

    int i = 0;
    Type current_type = var.meta_type;
    while (current_type.is_ref) {
      current_type = *current_type.pointee;
      i++;
    }

    while (i-- > 0) {
      base_ptr = gen->Builder.CreateLoad(base_ptr->getType(), base_ptr,
                                         "deref_destroy");
    }

    // If it is %Struct transform it into *Strut
    if (!base_ptr->getType()->isPointerTy()) {
      llvm::Value *tmp =
          gen->Builder.CreateAlloca(base_type, nullptr, "struct_tmp");
      gen->Builder.CreateStore(base_ptr, tmp);
      base_ptr = tmp;
    }

    std::vector<llvm::Value *> args;
    args.push_back(base_ptr);

    call_func_raw_args(func_name_mangled, args, gen, 0, false, false);
    var.moved = !return_as_not_moved;
  } else if (var.meta_type.kind == Type::Kind::Str && var.is_owner &&
             var.destroy_after_scoup && !var.moved && var.meta_type.is_ref) {
    const std::string func_name = "free$MODmem";

    llvm::Value *self = var.var_ptr;
    if (!self->getType()->isPointerTy()) return;

    llvm::Value *val =
        gen->Builder.CreateLoad(self->getType(), self, "str_free");
    call_func_raw_args(func_name, {val}, gen, 0, false, false);
  }
}

// GLOBAL variables will never be destroyed beacause modern OS manages to free
// the memory when the processes finish
static void clean_after_scope(Generator *gen, int vars_before_scope, int line) {
  // Call destroy functions of structs (if they have it)
  if (m_preprocessor_bool.contains(
          "__YASOS_EXPERIMENTAL_MEMORY_MANAGEMENT__")) {
    size_t to_erase = gen->m_vars.size() > vars_before_scope
                          ? gen->m_vars.size() - vars_before_scope
                          : 0;
    while (to_erase-- > 0) {
      if (!gen->m_vars.contains(gen->m_vars_order.back())) continue;
      Generator::Var &var = gen->m_vars.at(gen->m_vars_order.back());

      call_destroy(gen, var);

      gen->m_vars.erase(gen->m_vars_order.back());
      gen->m_vars_order.pop_back();
    }
  } else {
    size_t to_erase = gen->m_vars.size() > vars_before_scope
                          ? gen->m_vars.size() - vars_before_scope
                          : 0;
    while (to_erase-- > 0) {
      gen->m_vars.erase(gen->m_vars_order.back());
      gen->m_vars_order.pop_back();
    }
  }
}

llvm::Value *ensure_pointer(Generator *gen, llvm::Value *v, bool is_pointer) {
  if (is_pointer) return v;

  llvm::AllocaInst *alloca =
      gen->Builder.CreateAlloca(v->getType(), nullptr, "tmp_struct");

  gen->Builder.CreateStore(v, alloca);
  return alloca;
}

llvm::Value *Generator::gen_expr(const NodeExpr &expr, bool as_lvalue,
                                 bool get_pointer, bool no_val) {
  static Token base_propierty_tok = Token{};
  struct ExprVisitor {
    Generator *gen;
    bool as_lvalue;
    bool get_pointer;

    llvm::Value *operator()(const NodeExprIntLit &expr_int_lit) {
      auto valueStr = expr_int_lit.int_lit.value.value_or("0");
      if (expr_int_lit.type == IntType::Boolean) {
        context_type = std::make_optional<Type>(
            Type{Type::Kind::Boolean, false, true, false, ""});
        return llvm::ConstantInt::get(llvm::Type::getInt1Ty(TheContext),
                                      valueStr == "0" ? 0 : 1);
      }

      if (valueStr.empty()) valueStr = "255";  // Debug

      long long value = std::stoll(valueStr);

      bool fitsInt32 = (value >= INT32_MIN && value <= INT32_MAX);

      if (!fitsInt32) {
        return llvm::ConstantInt::get(llvm::Type::getInt64Ty(TheContext),
                                      value);
      }

      context_type = std::make_optional<Type>(
          Type{Type::Kind::Int, false, true, false, ""});
      return llvm::ConstantInt::get(llvm::Type::getInt32Ty(TheContext),
                                    static_cast<int32_t>(value));
    }

    llvm::Value *operator()(const NodeExprInlineStructDecl &expr) const {
      if (!gen->m_struct_templates.contains(
              expr.struct_type_tok.value.value())) {
        add_error("invalid struct type", expr.line);
        return nullptr;
      }

      llvm::StructType *struct_ty =
          gen->m_struct_templates.at(expr.struct_type_tok.value.value())
              .llvm_type;

      llvm::Value *agg = llvm::UndefValue::get(struct_ty);

      int i = 0;
      for (const auto &m : expr.members) {
        llvm::Value *v = gen->gen_expr(*m);

        agg = gen->Builder.CreateInsertValue(agg, v,
                                             {static_cast<unsigned>(i++)});
      }

      context_type = std::make_optional<Type>(
          gen->m_struct_templates.at(expr.struct_type_tok.value.value()).type);
      return agg;
    }

    llvm::Value *operator()(const NodeExprBinary &expr_bin) const {
      llvm::Value *lhs_val = gen->gen_expr(*expr_bin.lhs);
      llvm::Value *rhs_val = gen->gen_expr(*expr_bin.rhs);

      llvm::Type *v1 = lhs_val->getType();
      llvm::Type *v2 = rhs_val->getType();

      if (v1->isDoubleTy() || v2->isDoubleTy()) {
        if (!v1->isDoubleTy()) {
          lhs_val = gen->Builder.CreateSIToFP(
              lhs_val, llvm::Type::getDoubleTy(TheContext), "f_lhs");
          v1 = lhs_val->getType();
        }
        if (!v2->isDoubleTy()) {
          rhs_val = gen->Builder.CreateSIToFP(
              rhs_val, llvm::Type::getDoubleTy(TheContext), "f_rhs");
          v2 = rhs_val->getType();
        }
      } else if (v1->isIntegerTy(1) || v2->isIntegerTy(1)) {
        if (v1->isIntegerTy(1) && !v2->isIntegerTy(1)) {
          lhs_val = gen->Builder.CreateZExt(lhs_val, v2, "b_lhs");

          v1 = lhs_val->getType();
        }

        if (v2->isIntegerTy(1) && !v1->isIntegerTy(1)) {
          rhs_val = gen->Builder.CreateZExt(rhs_val, v1, "b_rhs");

          v2 = rhs_val->getType();
        }
      }

      llvm::Value *result;
      switch (expr_bin.op_token.type) {
        case TokenType::plus:
          if (v1->isDoubleTy() || v2->isDoubleTy())
            result = gen->Builder.CreateFAdd(lhs_val, rhs_val, "faddtmp");
          else if (v1->isPointerTy() && v2->isIntegerTy() ||
                   v2->isPointerTy() && v1->isIntegerTy()) {
            llvm::Type *i8ty = llvm::Type::getInt8Ty(TheContext);

            result = gen->Builder.CreateInBoundsGEP(i8ty, lhs_val, rhs_val,
                                                    "ptr.plus.len");
          } else if (is_string_literal(lhs_val) && is_string_literal(rhs_val)) {
            std::vector<llvm::Type *> param_types = {
                llvm::PointerType::getUnqual(llvm::Type::getInt8Ty(TheContext)),
                llvm::PointerType::getUnqual(
                    llvm::Type::getInt8Ty(TheContext))};

            llvm::Function *func = gen->ModModule->getFunction("strcat");
            if (func) {
              result = gen->Builder.CreateCall(func, {lhs_val, rhs_val},
                                               "strcattmp");
              break;
            }

            llvm::FunctionType *func_type = llvm::FunctionType::get(
                llvm::PointerType::getUnqual(llvm::Type::getInt8Ty(TheContext)),
                param_types, false);

            llvm::Function *strcat_func = llvm::Function::Create(
                func_type, llvm::Function::ExternalLinkage, "strcat",
                gen->ModModule.get());
            result = gen->Builder.CreateCall(strcat_func, {lhs_val, rhs_val},
                                             "strcat");
          } else
            result = gen->Builder.CreateAdd(lhs_val, rhs_val, "add");
          break;
        case TokenType::minus:
          if (v1->isDoubleTy() || v2->isDoubleTy())
            result = gen->Builder.CreateFSub(lhs_val, rhs_val, "fsub");
          else if (v1->isPointerTy() && v2->isIntegerTy() ||
                   v2->isPointerTy() && v1->isIntegerTy()) {
            llvm::Type *i8ty = llvm::Type::getInt8Ty(TheContext);

            result = gen->Builder.CreateInBoundsGEP(i8ty, lhs_val, rhs_val,
                                                    "ptr.sub.len");
          } else
            result = gen->Builder.CreateSub(lhs_val, rhs_val, "sub");
          break;
        case TokenType::star:
          if (v1->isDoubleTy() || v2->isDoubleTy())
            result = gen->Builder.CreateFMul(lhs_val, rhs_val, "fmul");
          else
            result = gen->Builder.CreateMul(lhs_val, rhs_val, "mul");
          break;
        case TokenType::slash:
          if (v1->isDoubleTy() || v2->isDoubleTy())
            result = gen->Builder.CreateFDiv(lhs_val, rhs_val, "fdiv");
          else
            result = gen->Builder.CreateSDiv(lhs_val, rhs_val, "div");
          break;
        case TokenType::percent:
          if (v1->isDoubleTy() || v2->isDoubleTy()) {
            llvm::Value *div = gen->Builder.CreateFDiv(lhs_val, rhs_val, "div");
            llvm::Value *trunc = gen->Builder.CreateFPToSI(
                div, llvm::Type::getInt32Ty(TheContext));
            llvm::Value *mul = gen->Builder.CreateFMul(
                rhs_val, gen->Builder.CreateSIToFP(trunc, v1, "mul"));
            result = gen->Builder.CreateFSub(lhs_val, mul, "fmod");
          } else
            result = gen->Builder.CreateSRem(lhs_val, rhs_val, "mod");
          break;
        case TokenType::eq_eq:
          if (v1->isDoubleTy() || v2->isDoubleTy()) {
            result = gen->Builder.CreateFCmpUEQ(lhs_val, rhs_val, "ueq");
          } else {
            result = gen->Builder.CreateICmpEQ(lhs_val, rhs_val, "seq");
          }
          result = gen->Builder.CreateZExt(
              result, llvm::Type::getInt32Ty(TheContext), "cmp");
          break;
        case TokenType::bang_eq:
          if (v1->isDoubleTy() || v2->isDoubleTy()) {
            result = gen->Builder.CreateFCmpUNE(lhs_val, rhs_val, "une");
          } else {
            result = gen->Builder.CreateICmpNE(lhs_val, rhs_val, "ine");
          }
          result = gen->Builder.CreateZExt(
              result, llvm::Type::getInt32Ty(TheContext), "neq");
          break;
        case TokenType::l_arrow:
          if (v1->isDoubleTy() || v2->isDoubleTy()) {
            result = gen->Builder.CreateFCmpULT(lhs_val, rhs_val, "ult");
          } else {
            result = gen->Builder.CreateICmpSLT(lhs_val, rhs_val, "slt");
          }
          result = gen->Builder.CreateZExt(
              result, llvm::Type::getInt32Ty(TheContext), "lt");
          break;
        case TokenType::lte:
          if (v1->isDoubleTy() || v2->isDoubleTy()) {
            result = gen->Builder.CreateFCmpULE(lhs_val, rhs_val, "ule");
          } else {
            result = gen->Builder.CreateICmpSLE(lhs_val, rhs_val, "sle");
          }
          result = gen->Builder.CreateZExt(
              result, llvm::Type::getInt32Ty(TheContext), "le");
          break;
        case TokenType::r_arrow:
          if (v1->isDoubleTy() || v2->isDoubleTy()) {
            result = gen->Builder.CreateFCmpUGT(lhs_val, rhs_val, "fgt");
          } else {
            result = gen->Builder.CreateICmpSGT(lhs_val, rhs_val, "sgt");
          }
          result = gen->Builder.CreateZExt(
              result, llvm::Type::getInt32Ty(TheContext), "gt");
          break;
        case TokenType::gte:
          if (v1->isDoubleTy() || v2->isDoubleTy()) {
            result = gen->Builder.CreateFCmpUGE(lhs_val, rhs_val, "fge");
          } else {
            result = gen->Builder.CreateICmpSGE(lhs_val, rhs_val, "sge");
          }
          result = gen->Builder.CreateZExt(
              result, llvm::Type::getInt32Ty(TheContext), "ge");
          break;
        case TokenType::_and:
        case TokenType::_or: {
          llvm::Function *function = gen->Builder.GetInsertBlock()->getParent();
          llvm::BasicBlock *entry_block = gen->Builder.GetInsertBlock();
          llvm::BasicBlock *rhs_block =
              llvm::BasicBlock::Create(TheContext, "rhs", function);
          llvm::BasicBlock *end_block =
              llvm::BasicBlock::Create(TheContext, "end", function);

          llvm::Value *lhs_bool = gen->Builder.CreateICmpNE(
              lhs_val, llvm::ConstantInt::get(lhs_val->getType(), 0),
              "and_or_lhs");
          if (expr_bin.op_token.type == TokenType::_and)
            gen->Builder.CreateCondBr(lhs_bool, rhs_block, end_block);
          else
            gen->Builder.CreateCondBr(lhs_bool, end_block, rhs_block);

          gen->Builder.SetInsertPoint(rhs_block);
          llvm::Value *rhs_bool = gen->Builder.CreateZExt(
              rhs_val, llvm::Type::getInt32Ty(TheContext), "and_or_rhs");
          gen->Builder.CreateBr(end_block);

          gen->Builder.SetInsertPoint(end_block);
          llvm::PHINode *phi = gen->Builder.CreatePHI(
              llvm::Type::getInt32Ty(TheContext), 2, "phi");
          if (expr_bin.op_token.type == TokenType::_and) {
            phi->addIncoming(
                llvm::ConstantInt::get(llvm::Type::getInt32Ty(TheContext), 0),
                entry_block);
            phi->addIncoming(rhs_bool, rhs_block);
          } else {
            phi->addIncoming(
                llvm::ConstantInt::get(llvm::Type::getInt32Ty(TheContext), 1),
                entry_block);
            phi->addIncoming(rhs_bool, rhs_block);
          }
          result = phi;
          break;
        }
        default:
          add_error("Binary Operator (" +
                        expr_bin.op_token.value.value_or("NULL_TOK") +
                        ") not supported",
                    expr_bin.line);
          break;
      }

      return result;
    }

    llvm::Value *operator()(const NodeExprUnary &expr_unary) const {
      llvm::Value *val = gen->gen_expr(*expr_unary.expr);
      if (val->getType()->isIntegerTy(1)) {
        val = gen->Builder.CreateZExt(val, llvm::Type::getInt32Ty(TheContext),
                                      "bool_to_int");
      }

      if (expr_unary.op.type == TokenType::bang) {
        llvm::Value *zero =
            llvm::ConstantInt::get(llvm::Type::getInt32Ty(TheContext), 0);
        llvm::Value *cmp = gen->Builder.CreateICmpEQ(val, zero, "cmp_zero");
        return gen->Builder.CreateZExt(cmp, llvm::Type::getInt32Ty(TheContext),
                                       "bang_cmp");
      } else if (expr_unary.op.type == TokenType::minus) {
        if (val->getType()->isDoubleTy()) {
          llvm::Value *zero_double =
              llvm::ConstantFP::get(llvm::Type::getDoubleTy(TheContext), .0);
          return gen->Builder.CreateFSub(zero_double, val, "fneg");
        } else {
          llvm::Value *zero =
              llvm::ConstantInt::get(llvm::Type::getInt32Ty(TheContext), 0);
          return gen->Builder.CreateSub(zero, val, "neg");
        }
      }
    }

    llvm::Value *operator()(const NodeExprBinaryAssign &expr_bin_assign) const {
      /*const std::string& op = expr_bin_assign.op_token.value.value();
      const std::string& var_name = expr_bin_assign.left_token.value.value();

      gen->gen_expr(*expr_bin_assign.right_expr, false);

      gen->write("  mov %rax, %rbx");

      size_t offset_bytes = gen->get_var(var_name, expr_bin_assign.line);
      gen->write("  mov " + std::to_string(offset_bytes) + "(%rsp), %rax");

      Type var_type = gen->m_vars.at(var_name).type;
      if (var_type.kind == Type::Kind::None ||
      std::holds_alternative<NodeExprNone>(expr_bin_assign.right_expr->var)) {
          add_error("Cannot operate with null values", expr_bin_assign.line);
      }
      if (op == "+=") {
          if (var_type.kind == Type::Kind::Int) gen->write("  add %rbx, %rax");
          else {
              gen->write("  mov %rax, %rdi");
              gen->write("  mov %rbx, %rsi");
              gen->call("strcat");
          }
      }
      else if (op == "-=") {
          gen->write("  sub %rbx, %rax");
      }
      else if (op == "*=") {
          gen->write("  imul %rbx, %rax");
      }
      else if (op == "/=") {
          gen->write("  xor %rdx, %rdx");
          gen->write("  idiv %rbx");
      }
      else {
          add_error("Invalid assignment operator", expr_bin_assign.line);
      }

      gen->write("  mov %" + reg + ", " + std::to_string(offset_bytes) +
      "(%rsp)");
      //if (push_result) gen->push("rax");*/
    }
    llvm::Value *operator()(
        const NodeExprUnaryIncDec &expr_unary_operator) const {};

    llvm::Value *operator()(const NodeExprIdent &expr_ident) const {
      const std::string &name = expr_ident.ident.value.value();

      if (gen->declared_funcs.contains(
              name)) {  // Ident can also be a call function with no args and
                        // with no parenthesis
        std::optional<llvm::Value *> ret_val =
            call_func(name, {}, gen, expr_ident.line, false);
        if (!ret_val.has_value()) {
        }
        return *ret_val;
      }

      if (gen->m_raw_var_exprs.contains(name)) {
        // gen->gen_expr(gen->m_raw_var_exprs.at(name), false, false, raw,
        // true);
      }

      if (m_preprocessor.contains(name)) {
        std::vector<Token> splited_value = m_preprocessor.at(name).first;
        Parser parser(std::move(splited_value));
        NodeExpr expr = *parser.parse_expr();

        llvm::Value *val = gen->gen_expr(expr);

        return val;
      }

      if (gen->m_vars.contains(name)) {
        if (gen->m_vars.at(name).is_globl || gen->m_vars.at(name).is_inline) {
          if (gen->m_vars.at(name).is_inline) {
            llvm::Value *val = gen->gen_expr(*gen->m_vars.at(name).inline_expr);
            return val;
          }

          llvm::GlobalVariable *var = gen->ModModule->getGlobalVariable(name);
          return gen->Builder.CreateLoad(var->getValueType(), var, name);
        } else {
          context_type =
              std::make_optional<Type>(gen->m_vars.at(name).meta_type);
          if (m_preprocessor_bool.contains(
                  "__YASOS_EXPERIMENTAL_MEMORY_MANAGEMENT__") &&
              gen->m_vars.at(name).is_owner && gen->m_vars.at(name).moved) {
            add_error("'" + name + "' is a moved value or is uninitalized",
                      expr_ident.line);
            return llvm::Constant::getNullValue(gen->m_vars.at(name).type);
          }

          llvm::Value *var = gen->m_vars.at(name).var_ptr;
          if (get_pointer) return var;
          return gen->Builder.CreateLoad(gen->m_vars.at(name).type, var, name);
        }
      } else {
        add_error("could not find '" + name + "'", expr_ident.line);
      }

      return nullptr;
    }

    llvm::Value *operator()(const NodeExprStrLit &expr_str_lit) const {
      std::string value = escape_string(expr_str_lit.str_lit.value.value());

      return str_to_val(gen, value);
    }

    llvm::Value *operator()(const NodeExprCharLit &expr_char_lit) const {
      char value = escape_string(expr_char_lit.char_lit.value.value())[0];
      return llvm::ConstantInt::get(llvm::Type::getInt8Ty(TheContext), value);
    }

    llvm::Value *operator()(const NodeExprFloatLit &expr_float_lit) const {
      context_type = std::make_optional<Type>(
          Type{Type::Kind::Float, false, true, false, ""});
      return llvm::ConstantFP::get(
          llvm::Type::getDoubleTy(TheContext),
          std::stof(expr_float_lit.float_lit.value.value()));
    }

    llvm::Value *operator()(const NodeExprNone &expr_none) const {
      return llvm::ConstantInt::get(llvm::Type::getInt32Ty(TheContext), 0);
    }

    llvm::Value *operator()(const NodeExprNullptr &expr_nullptr) const {
      return llvm::ConstantPointerNull::get(
          llvm::PointerType::get(gen->Builder.getInt8Ty(), 0));
    }

    llvm::Value *operator()(const NodeExprNoArg &expr_no_arg) const {}
    llvm::Value *operator()(const NodeExprCR &expr_cr) const {}

    llvm::Value *operator()(const NodeExprBoolValue &expr_bool) const {
      return llvm::ConstantInt::get(llvm::Type::getInt32Ty(TheContext),
                                    expr_bool.value);
    }

    llvm::Value *operator()(const NodeExprCall &expr_call) const {
      std::string fn = expr_call.name.value.value();

      if (gen->generic_functions.contains(fn)) {
        generate_function_definition_from_generic(
            gen, fn, last_box_type->template_types);
        fn = get_mangled_generic_name(fn, last_box_type->template_types);
      }

      std::vector<NodeExprPtr> arg_values = expr_call.args;
      std::optional<llvm::Value *> ret_val =
          call_func(fn, arg_values, gen, expr_call.line, false);
      if (!ret_val.has_value()) {
      }

      for (const auto &f : gen->m_funcs) {
        if (f.name == fn) {
          context_type = std::make_optional<Type>(f.ret_info.source_type);

          break;
        }
      }

      return *ret_val;
    }

    llvm::Value *operator()(const NodeExprProperty &expr_property) const {
      auto &var = gen->m_vars.at(expr_property.base_tok.value.value());
      llvm::Value *base =
          gen->gen_expr(*expr_property.base, false, !var.type->isPointerTy());
      std::string struct_name = var.struct_template;
      last_box_type = std::make_optional<Type>(var.meta_type);

      struct_name = get_mangled_generic_name(last_box_type->user_type, last_box_type->template_types, false);
      llvm::StructType *struct_type =
          gen->m_struct_templates.at(struct_name).llvm_type;

      llvm::Value *base_ptr = base;
      llvm::Type *base_type = base->getType();

      generate_struct_definition_from_generic(gen, var.meta_type.user_type,
                                              var.meta_type.template_types);

      if (!base->getType()->isPointerTy()) {
        llvm::Value *tmp =
            gen->Builder.CreateAlloca(base_type, nullptr, "struct_tmp");
        gen->Builder.CreateStore(base, tmp);
        base_ptr = tmp;
      }

      // ================= PROPERTY ACCESS =================

      llvm::Value *current_ptr = base_ptr;
      llvm::StructType *current_struct = struct_type;
      std::string current_name = struct_name;
      llvm::Value *property_ptr = base_ptr;

      llvm::Type *field_type = nullptr;
      Type meta_type;

      for (size_t i = 0; i < expr_property.path.size(); i++) {
        bool last = (i == expr_property.path.size() - 1);
        if (last && expr_property.is_func) break;

        auto &field =
            gen->m_struct_field_info.at(current_name).at(expr_property.path[i]);

        int index = field.index;
        field_type = field.llvm_type;
        meta_type = field.meta_type;
        last_box_type = meta_type;

        llvm::Value *field_ptr = gen->Builder.CreateStructGEP(
            current_struct, current_ptr, index, "field_ptr");

        property_ptr = field_ptr;
        current_ptr = property_ptr;

        if (last) {
          break;
        } else {
          if (!expr_property.is_func && (i + 1) < expr_property.path.size()) {
            // TODO
            int j = 0;
            Type current_type = var.meta_type;
            while (meta_type.is_ref) {
              meta_type = *meta_type.pointee;
              j++;
            }

            while (j-- > 0) {
              current_ptr = gen->Builder.CreateLoad(current_ptr->getType(),
                                                    current_ptr, "deref_path");
            }
          }
        }

        if (auto *StructTy = dyn_cast<llvm::StructType>(field.llvm_type)) {
          current_struct = StructTy;
        }
        current_name = field.struct_name;
        struct_name = current_name;
      }

      // ================= FUNC CALL =================
      if (expr_property.is_func) {
        if (gen->m_vars.at(expr_property.base_tok.value.value()).moved &&
          m_preprocessor_bool.contains("__YASOS_EXPERIMENTAL_MEMORY_MANAGEMENT__")) {
          add_error("'" + expr_property.base_tok.value.value() + "' is a moved value or is uninitalized", expr_property.line);
          return nullptr;
        }

        std::string func_name = expr_property.property.value.value();

        // Get the actual receiver type, not the original structure.
        Type &receiver_type = *last_box_type;

        std::string struct_owner = receiver_type.user_type;

        std::string mangled = func_name + "$MOD" + struct_owner;

        // Generic function instantiation
        if (gen->generic_functions.contains(mangled)) {
          generate_function_definition_from_generic(gen, mangled, receiver_type.template_types);
          mangled = get_mangled_generic_name(mangled, receiver_type.template_types);
        }

        if (!property_ptr->getType()->isPointerTy()) {
          llvm::Value *tmp = gen->Builder.CreateAlloca(property_ptr->getType(), nullptr, "function_property_alloca");
          gen->Builder.CreateStore(property_ptr, tmp);
          property_ptr = tmp;
        }

        std::vector<llvm::Value *> args;
        args.push_back(property_ptr);

        for (const auto &f : gen->m_funcs) {
          if (f.name == mangled) {
            if (!f.args.at(0).second.source_type.is_borrowed)
              gen->m_vars.at(expr_property.base_tok.value.value()).moved = true;
          }
        }

        for (auto &a : expr_property.args)
            args.push_back(gen->gen_expr(*a));

        std::optional<llvm::Value *> return_value = call_func_raw_args(mangled, args, gen, expr_property.line);

        if (return_value.has_value())
          return *return_value;

        return nullptr;
      }

      if (!as_lvalue)
        return gen->Builder.CreateLoad(field_type, property_ptr, "load_prop");

      return property_ptr;
    }

    llvm::Value *operator()(const NodeExprGetPtr &expr_ptr) const {
      const std::string &name = expr_ptr.ident.value.value();

      if (gen->m_vars.contains(name)) {
        if (gen->m_vars.at(name).is_globl) {
          llvm::GlobalVariable *var = gen->ModModule->getGlobalVariable(name);
          return var;
        } else {
          llvm::Value *var = gen->m_vars.at(name).var_ptr;
          return var;
        }
      } else if (gen->declared_funcs.contains(name)) {
        llvm::Function *func = gen->ModModule->getFunction(name);
        return func;
      }

      return nullptr;
    }

    llvm::Value *operator()(const NodeExprDeref &expr_ref) const {
      llvm::Value *ptr_val = gen->gen_expr(*expr_ref.expr);

      if (!ptr_val) return nullptr;

      if (!ptr_val->getType()->isPointerTy()) {
        add_error("Error: dereferencing non-pointer value");
        return nullptr;
      }

      llvm::Type *base_type = get_type(*expr_ref.expr, gen, true);

      if (as_lvalue) {
        return ptr_val;
      } else {
        return gen->Builder.CreateLoad(base_type, ptr_val, "deref");
      }
    }

    llvm::Value *operator()(const NodeExprList &expr_list) const {}

    llvm::Value *operator()(
        const NodeExprListElement &expr_list_element) const {
      llvm::Value *index = gen->gen_expr(*expr_list_element.index);
      llvm::Value *list_val = gen->gen_expr(*expr_list_element.list_expr);

      llvm::Type *base_type = get_type(*expr_list_element.list_expr, gen, true);
      base_type = get_base_type_from_opaque(base_type);

      if (!list_val) {
        llvm::errs() << "Error: list_expr evaluated to null\n";
        return nullptr;
      }

      if (!base_type) {
        llvm::errs() << "Error: base_type is null\n";
        return nullptr;
      }

      if (!index) {
        llvm::errs() << "Error: index expression evaluated to null\n";
        return nullptr;
      }

      llvm::Value *element_ptr = gen->Builder.CreateInBoundsGEP(
          base_type, list_val, index, "element_ptr");

      if (as_lvalue) return element_ptr;
      return gen->Builder.CreateLoad(base_type, element_ptr, "loadelem");
    }

    llvm::Value *operator()(const NodeExprStruct &expr_struct) const {}

    llvm::Value *operator()(const NodeExprNew &stmt_new) const {
      llvm::StructType *struct_ty =
          gen->m_struct_templates.at(stmt_new.struct_name).llvm_type;

      llvm::Function *malloc_fn = gen->ModModule->getFunction("alloc$MODmem");

      auto size = gen->ModModule->getDataLayout().getTypeAllocSize(struct_ty);

      llvm::Value *raw_ptr = *call_func_raw_args(
          "alloc$MODmem",
          {llvm::ConstantInt::get(llvm::Type::getInt64Ty(TheContext), size)},
          gen, stmt_new.line, false, true);

      llvm::Value *typed_ptr =
          gen->Builder.CreateBitCast(raw_ptr, struct_ty->getPointerTo());

      return typed_ptr;
    }

    llvm::Value *operator()(const NodeExprIsDef &expr_is_def) const {
      if (m_preprocessor_bool.contains(expr_is_def.name.value.value()))
        return llvm::ConstantInt::get(llvm::Type::getInt32Ty(TheContext), 1);
      return llvm::ConstantInt::get(llvm::Type::getInt32Ty(TheContext), 0);
    }
    llvm::Value *operator()(const NodeExprIsNotDef &expr_is_ndef) const {
      if (m_preprocessor_bool.contains(expr_is_ndef.name.value.value()))
        return llvm::ConstantInt::get(llvm::Type::getInt32Ty(TheContext), 0);
      return llvm::ConstantInt::get(llvm::Type::getInt32Ty(TheContext), 1);
    }

    llvm::Value *operator()(const NodeExprSizeOf &expr_sizeof) const {
      llvm::Type *type = map_type_to_llvm(expr_sizeof.type, gen).type;

      if (type != nullptr) {
        const llvm::DataLayout &DL = gen->ModModule->getDataLayout();
        uint64_t size_in_bytes = DL.getTypeAllocSize(type);

        return llvm::ConstantInt::get(llvm::Type::getInt32Ty(TheContext),
                                      size_in_bytes);
      }
    }

    llvm::Value *operator()(const NodeExprCast &expr_cast) const {
      llvm::Value *val = gen->gen_expr(*expr_cast.expr);
      TypeMapping target = map_type_to_llvm(expr_cast.target_type, gen, true);

      /*if (!val->getType()->isPointerTy()) {
        add_error("Bitcast only works on pointers", expr_cast.line);
      }*/

      return gen->Builder.CreateBitCast(val, target.type);
    }

    llvm::Value *operator()(const NodeExprFact &expr_fact) const {
      llvm::Value *val = gen->gen_expr(*expr_fact.expr);
      if (val == nullptr) return nullptr;

      std::vector<llvm::Type *> param_types = {
          llvm::Type::getInt32Ty(TheContext),
          llvm::Type::getInt32Ty(TheContext)};

      llvm::Value *result;

      llvm::Function *func = gen->ModModule->getFunction("fact");
      if (func) {
        result = gen->Builder.CreateCall(func, {val}, "facttemp");
        return result;
      }

      llvm::FunctionType *func_type = llvm::FunctionType::get(
          llvm::Type::getInt32Ty(TheContext), param_types, false);

      llvm::Function *strcat_func =
          llvm::Function::Create(func_type, llvm::Function::ExternalLinkage,
                                 "fact", gen->ModModule.get());
      result = gen->Builder.CreateCall(strcat_func, {val}, "fact");

      return result;
    }

    llvm::Value *operator()(const NodeExprAbs &expr_abs) const {
      llvm::Value *val = gen->gen_expr(*expr_abs.expr);
      if (val == nullptr) return nullptr;

      llvm::Type *type = val->getType();
      const std::string &func_name = type->isDoubleTy() ? "fabs" : "abs";

      std::vector<llvm::Type *> param_types = {
          type->isDoubleTy() ? llvm::Type::getDoubleTy(TheContext)
                             : llvm::Type::getInt32Ty(TheContext),
      };

      llvm::FunctionType *func_type = llvm::FunctionType::get(
          type->isDoubleTy() ? llvm::Type::getDoubleTy(TheContext)
                             : llvm::Type::getInt32Ty(TheContext),
          param_types, false);

      llvm::Function *abs_func =
          llvm::Function::Create(func_type, llvm::Function::ExternalLinkage,
                                 func_name, gen->ModModule.get());
      llvm::Value *result = gen->Builder.CreateCall(abs_func, {val}, func_name);

      return result;
    }
  };

  ExprVisitor visitor{
      .gen = this, .as_lvalue = as_lvalue, .get_pointer = get_pointer};
  llvm::Value *value = std::visit(visitor, expr.var);

  if (no_val) return NULL;

  return value;
}

void Generator::gen_stmt(NodeStmt &stmt, bool avoid_code_generation) {
  struct StmtVisitor {
    Generator *gen;
    bool avoid_code_generation = false;

    void operator()(const NodeStmtAsmUserWrite &stmt_asm) const {}

    void operator()(const NodeStmtUse &stmt_import) const {
      const std::string &name = stmt_import.mod_name.value.value();
      const std::string &path = "/usr/include/ysinclude/" + name + ".ys";
      std::ifstream input_file(path);
      if (!input_file.is_open()) {
        std::cerr << "Error: Could not open " << name << "\n";
      }

      std::stringstream full_source;
      std::string line;
      current_source_file = path;

      while (std::getline(input_file, line)) {
        full_source << line << '\n';
        ++current_line;
      }
      std::string source_code = full_source.str();

      Lexer lexer(std::move(source_code));
      std::vector<Token> tokens = lexer.tokenize();

      Parser parser(std::move(tokens));
      std::optional<NodeProg> program = parser.parse_prog();

      if (!program.has_value()) {
        std::cerr << "Parsing failed in file: " << name << "\n";
      }

      std::string base_name = fs::path(path).stem().string();
      std::string gen_name = base_name;

      auto temp_module = std::make_unique<llvm::Module>("temp", TheContext);
      Generator generator(program.value(), name,
                          std::move(temp_module));  // temporal module
      generator.gen_prog(true);

      llvm::SmallVector<llvm::ReturnInst *, 8> Returns;

      for (auto &f : generator.ModModule->functions()) {
        llvm::ValueToValueMapTy VMap;
        llvm::Function *new_f = llvm::Function::Create(
            f.getFunctionType(), llvm::GlobalValue::ExternalLinkage,
            f.getName(), gen->ModModule.get());

        auto new_arg_it = new_f->arg_begin();
        for (auto &Arg : f.args()) {
          VMap[&Arg] = &*new_arg_it;
          ++new_arg_it;
        }

        llvm::CloneFunctionInto(new_f, &f, VMap,
                                llvm::CloneFunctionChangeType::LocalChangesOnly,
                                Returns);
        new_f->copyAttributesFrom(&f);
      }

      for (const auto &glob_var : generator.m_vars) {
        if (glob_var.second.is_globl) gen->m_vars.insert(glob_var);
        llvm::GlobalVariable *g = new llvm::GlobalVariable(
            *gen->ModModule, glob_var.second.type, false,
            llvm::GlobalValue::ExternalLinkage, nullptr, glob_var.first);
      }

      /*llvm::ValueToValueMapTy VMap;
      for (auto &g : generator.ModModule->globals()) {
        llvm::GlobalVariable *new_g = new llvm::GlobalVariable(
            *gen->ModModule, g.getValueType(), g.isConstant(), g.getLinkage(),
            nullptr, g.getName());

        VMap[&g] = new_g;

        if (g.hasInitializer()) {
          llvm::Constant *new_init = llvm::MapValue(g.getInitializer(), VMap);
          new_g->setInitializer(new_init);
        }

        new_g->setAlignment(g.getAlign());
        new_g->setThreadLocalMode(g.getThreadLocalMode());
        new_g->setExternallyInitialized(g.isExternallyInitialized());
      }*/

      for (const auto &declared_func : generator.declared_funcs) {
        gen->declared_funcs.insert(declared_func);
      }

      for (const auto &declared_func : generator.m_funcs) {
        gen->m_funcs.push_back(declared_func);
      }

      for (const auto &fnc_custom_ret : generator.m_fnc_custom_ret) {
        gen->m_fnc_custom_ret.insert(fnc_custom_ret);
      }

      for (const auto &struct_template : generator.m_struct_templates) {
        gen->m_struct_templates.insert(struct_template);
      }

      for (const auto &struct_arg_template : generator.m_struct_arg_templates) {
        gen->m_struct_arg_templates.insert(struct_arg_template);
      }
    }

    void operator()(const NodeStmtImport &stmt_import) const {
      const std::string &name = stmt_import.mod_name.value.value();
      const std::string &path = "/usr/include/ysinclude/" + name + ".ys";
      std::ifstream input_file(path);
      if (!input_file.is_open()) {
        std::cerr << "Error: Could not open " << name << "\n";
      }

      std::stringstream full_source;
      std::string line;
      current_source_file = path;

      while (std::getline(input_file, line)) {
        full_source << line << '\n';
        ++current_line;
      }
      std::string source_code = full_source.str();

      Lexer lexer(std::move(source_code));
      std::vector<Token> tokens = lexer.tokenize();

      Parser parser(std::move(tokens));
      std::optional<NodeProg> program = parser.parse_prog();

      if (!program.has_value()) {
        std::cerr << "Parsing failed in file: " << name << "\n";
      }

      std::string base_name = fs::path(path).stem().string();
      std::string gen_name = base_name;

      auto temp_module = std::make_unique<llvm::Module>("temp", TheContext);
      Generator generator(program.value(), name,
                          std::move(temp_module));  // temporal module
      generator.gen_prog(true);

      llvm::SmallVector<llvm::ReturnInst *, 8> Returns;

      /*for (auto &f : generator.ModModule->functions()) {
        if (gen->declared_funcs.contains(f.getName().str())) continue;
        llvm::ValueToValueMapTy VMap;
        llvm::Function *new_f = llvm::Function::Create(
            f.getFunctionType(), llvm::GlobalValue::ExternalLinkage,
            f.getName(), gen->ModModule.get());

        auto new_arg_it = new_f->arg_begin();
        for (auto &Arg : f.args()) {
          VMap[&Arg] = &*new_arg_it;
          ++new_arg_it;
        }

        llvm::CloneFunctionInto(new_f, &f, VMap,
                                llvm::CloneFunctionChangeType::LocalChangesOnly,
                                Returns);
        new_f->copyAttributesFrom(&f);
      }*/

      /*llvm::ValueToValueMapTy VMap;
      for (auto &g : generator.ModModule->globals()) {
        llvm::GlobalVariable *new_g = new llvm::GlobalVariable(
            *gen->ModModule, g.getValueType(), g.isConstant(), g.getLinkage(),
            nullptr, g.getName());

        VMap[&g] = new_g;

        if (g.hasInitializer()) {
          llvm::Constant *new_init = llvm::MapValue(g.getInitializer(), VMap);
          new_g->setInitializer(new_init);
        }

        new_g->setAlignment(g.getAlign());
        new_g->setThreadLocalMode(g.getThreadLocalMode());
        new_g->setExternallyInitialized(g.isExternallyInitialized());
      }*/

      for (const auto &declared_func : generator.m_funcs) {
        if (gen->ModModule->getFunction(declared_func.name)) continue;

        llvm::Function *fn = llvm::Function::Create(
            declared_func.llvm_functype, llvm::Function::ExternalLinkage,
            declared_func.name, *gen->ModModule);
        gen->m_funcs.push_back({declared_func.name, declared_func.args,
                                declared_func.ret_info, declared_func.in_line,
                                fn, declared_func.llvm_functype,
                                declared_func.code_branch});
      }

      for (const auto &declared_func : generator.declared_funcs) {
        if (gen->declared_funcs.contains(declared_func.first)) continue;
        gen->declared_funcs.insert(declared_func);
      }

      for (const auto &fnc_custom_ret : generator.m_fnc_custom_ret) {
        if (gen->m_fnc_custom_ret.contains(fnc_custom_ret.first)) continue;
        gen->m_fnc_custom_ret.insert(fnc_custom_ret);
      }

      for (const auto &struct_template : generator.m_struct_templates) {
        if (gen->m_struct_templates.contains(struct_template.first)) continue;
        gen->m_struct_templates.insert(struct_template);
      }

      for (const auto &struct_arg_template : generator.m_struct_arg_templates) {
        if (gen->m_struct_arg_templates.contains(struct_arg_template.first))
          continue;
        gen->m_struct_arg_templates.insert(struct_arg_template);
      }
    }

    void operator()(const NodeStmtMkpub mkpub) const {
      if (gen->current_mode == Mode::Function) {
        add_error(
            "Making public a function inside of another function is not "
            "allowed",
            mkpub.line);
      }
      for (const auto &func : mkpub.functions) {
        bool func_exists = false;
        for (const auto &mapped_func : gen->m_fnc_args) {
          if (mapped_func.first == func.value.value()) {
            func_exists = true;
          }
        }
        if (!func_exists) {
          /*for (const auto& e : gen->m_fnc_args) {
              std::cerr << e.first << "\n";
          }*/
          add_error("Making public an inexistent function (" +
                        func.value.value() + ")",
                    mkpub.line);
        }
        gen->write("  .globl " + func.value.value());
        gen->write("  .type " + func.value.value() + ", @function");
        if (func.value.value() == "main") continue;
        gen->m_output << ".globl " << func.value.value() << "\n";
        gen->m_output << ".type " << func.value.value() << ", " << "@function"
                      << "\n";
      }
    }

    void operator()(const NodeStmtVar &stmt_var) const {
      if (stmt_var.ident.value.value() == "_") {
        return;  // Is a discard variable -> variable can not be used
      }

      const std::string &name = stmt_var.ident.value.value();
      bool is_owner = false;
      bool expr_retains_ownership = true;
      bool is_borrowed = false;

      if (m_preprocessor_bool.contains(
              "__YASOS_EXPERIMENTAL_MEMORY_MANAGEMENT__")) {
        if (std::holds_alternative<NodeExprNew>(stmt_var.expr.var)) {
          const auto &val = std::get<NodeExprNew>(stmt_var.expr.var);
          is_owner = true;
          expr_retains_ownership = false;
        } else if (std::holds_alternative<NodeExprCall>(stmt_var.expr.var)) {
          const auto &val = std::get<NodeExprCall>(stmt_var.expr.var);
          const std::string &name = val.name.value.value();

          for (const auto &func : gen->m_funcs) {
            if (func.name == name) {
              is_owner = !func.ret_info.source_type.is_borrowed &&
                         !stmt_var.type.is_borrowed;
              expr_retains_ownership = true;
            }
          }
        } else if (std::holds_alternative<NodeExprProperty>(
                       stmt_var.expr.var)) {
          const auto &expr_property =
              std::get<NodeExprProperty>(stmt_var.expr.var);
          if (expr_property.is_func) {
            // std::cerr << expr_property.property.value.value() << "\n";
            const std::string &func_name = expr_property.property.value.value();
            std::string struct_template;
            std::string struct_name =
                gen->m_vars.at(expr_property.base_tok.value.value())
                    .struct_template;

            for (const auto &var : gen->m_vars) {
              if (var.second.base_type->isStructTy() &&
                  expr_property.base_tok.value.value() == var.second.name) {
                struct_name = var.second.name;
                struct_template = var.second.base_type->getStructName().str();
              }
            }

            const std::string &func_name_mangled =
                func_name + std::string("$MOD") + struct_template;

            for (const auto &func : gen->m_funcs) {
              if (func.name == func_name_mangled) {
                is_owner = func.ret_info.source_type.is_ref &&
                           !func.ret_info.source_type.is_borrowed;
                expr_retains_ownership = true;
              }
            }
          } else {
            is_owner = false;
          }
        } else if (std::holds_alternative<NodeExprIdent>(stmt_var.expr.var)) {
          const auto &expr_ident = std::get<NodeExprIdent>(stmt_var.expr.var);
          if (gen->m_vars.contains(expr_ident.ident.value.value())) {
            is_owner = gen->m_vars.at(expr_ident.ident.value.value()).is_owner;
            expr_retains_ownership = is_owner;
          }

          if (!stmt_var.type.is_borrowed &&
              gen->m_vars.at(expr_ident.ident.value.value()).is_borrowed) {
            add_error("can not transfer ownership from a borrow\n",
                      stmt_var.line);
            return;
          }
        }

        if (stmt_var.type.is_borrowed) {
          is_borrowed = true;
          is_owner = false;
          expr_retains_ownership = true;
        }
      }

      if (is_owner && gen->mod == Mode::Loop) {
        /*add_error("move action is forbidden in loops, use borrows instead",
                  stmt_var.line);*/
      }

      llvm::Value *var_ptr = nullptr;
      llvm::Value *init_val = nullptr;

      Type var_type = stmt_var.type;

      generate_struct_definition_from_generic(gen, var_type.user_type, var_type.template_types);
      /*if (!stmt_var.type.template_types.empty()) {
        var_type.user_type = get_mangled_generic_name(
            stmt_var.type.user_type, stmt_var.type.template_types);
      }*/

      last_box_type = std::make_optional<Type>(var_type);
      if (stmt_var.has_initial_value && !stmt_var.is_inline &&
          gen->current_mode != Mode::Global) {
        init_val = gen->gen_expr(stmt_var.expr);
        gen->m_raw_var_exprs.insert({name, stmt_var.expr});
      }

      if (!stmt_var.has_initial_value && !context_type.has_value() &&
          stmt_var.type.kind == Type::Kind::None) {
        add_error("could not deduce type for variable '" + name +
                      "', use static typing",
                  stmt_var.line);
        return;
      }

      TypeMapping type_mapping;
      if (var_type.kind != Type::Kind::None || stmt_var.is_inline) {
        type_mapping = map_type_to_llvm(var_type, gen, var_type.is_ref);
      } else {
        type_mapping = map_type_to_llvm(context_type.value(), gen,
                                        context_type.value().is_ref);
      }

      llvm::Type *base_type = type_mapping.base_type;
      llvm::Type *llvm_type = type_mapping.type;
      llvm::Constant *initializer = nullptr;

      if (init_val) {
        if (llvm::isa<llvm::Constant>(init_val)) {
          initializer = llvm::cast<llvm::Constant>(init_val);
        } else {
          if (llvm_type->isPointerTy()) {
            initializer = llvm::ConstantPointerNull::get(
                llvm::cast<llvm::PointerType>(llvm_type));
          } else if (llvm_type->isIntegerTy()) {
            initializer = llvm::ConstantInt::get(llvm_type, 0);
          } else if (llvm_type->isFloatingPointTy()) {
            initializer = llvm::ConstantFP::get(llvm_type, 0.0);
          } else if (llvm_type->isStructTy() &&
                     !llvm::cast<llvm::StructType>(llvm_type)->isOpaque()) {
            initializer = llvm::ConstantAggregateZero::get(llvm_type);
          } else {
            initializer = nullptr;
            add_error("Cannot create null initializer for this type",
                      stmt_var.line);
          }
        }
      } else {
        if (llvm_type->isPointerTy()) {
          /*initializer = llvm::ConstantPointerNull::get(
              llvm::cast<llvm::PointerType>(llvm_type));*/
          initializer = llvm::Constant::getNullValue(llvm_type);
        } else if (llvm_type->isIntegerTy()) {
          initializer = llvm::ConstantInt::get(llvm_type, 0);
        } else if (llvm_type->isFloatingPointTy()) {
          initializer = llvm::ConstantFP::get(llvm_type, 0.0);
        } else if (llvm_type->isStructTy()) {
          initializer = llvm::Constant::getNullValue(llvm_type);
        } else {
          initializer = nullptr;
        }
      }

      if (stmt_var.is_inline) {
        Var var = gen->insert_var(
            stmt_var.ident.value.value(), nullptr, llvm_type, base_type,
            var_type, var_ptr, stmt_var.is_mutable,
            gen->current_mode == Mode::Global, var_type.user_type);
        gen->m_vars.at(var.name).is_inline = true;
        gen->m_vars.at(var.name).inline_expr =
            std::make_optional<NodeExpr>(stmt_var.expr);

        gen->m_vars.at(var.name).is_owner = is_owner;
        gen->m_vars.at(var.name).is_borrowed = is_borrowed;
        gen->m_vars.at(var.name).moved = (init_val == nullptr);

        if (m_preprocessor_bool.contains(
                "__YASOS_EXPERIMENTAL_MEMORY_MANAGEMENT__") &&
            std::holds_alternative<NodeExprIdent>(stmt_var.expr.var)) {
          const auto &val = std::get<NodeExprIdent>(stmt_var.expr.var);
          const auto &var = gen->m_vars.at(val.ident.value.value());
          if (var.is_owner && !is_borrowed) {
            gen->m_vars.at(val.ident.value.value()).moved = true;
          }
        }

        return;
      }

      bool initialized = false;
      if (gen->current_mode == Mode::Global) {
        llvm::Constant *global_init_val;

        if (llvm_type->isPointerTy()) {
          initializer = llvm::Constant::getNullValue(llvm_type);
        } else if (llvm_type->isIntegerTy()) {
          initializer = llvm::ConstantInt::get(llvm_type, 0);
        } else if (llvm_type->isFloatingPointTy()) {
          initializer = llvm::ConstantFP::get(llvm_type, 0.0);
        } else if (llvm_type->isStructTy()) {
          initializer = llvm::ConstantAggregateZero::get(llvm_type);
        } else {
          initializer = nullptr;
        }

        if (m_preprocessor_bool.contains("__YASOS_HEADER__") &&
            !stmt_var.has_initial_value) {
          var_ptr = new llvm::GlobalVariable(
              *gen->ModModule, llvm_type, !stmt_var.is_mutable,
              llvm::GlobalValue::ExternalLinkage, initializer,
              stmt_var.ident.value.value());
        } else if (init_val != nullptr &&
                   (global_init_val = dyn_cast<llvm::Constant>(init_val))) {
          var_ptr = new llvm::GlobalVariable(
              *gen->ModModule, llvm_type, !stmt_var.is_mutable,
              llvm::GlobalValue::ExternalLinkage, global_init_val,
              stmt_var.ident.value.value());
        } else {
          if (m_preprocessor_bool.contains("__YASOS_HEADER__")) {
            add_error(
                "headers files must only have constant values as global "
                "variables initializers",
                stmt_var.line);
            return;
          }

          var_ptr = new llvm::GlobalVariable(
              *gen->ModModule, llvm_type, !stmt_var.is_mutable,
              llvm::GlobalValue::ExternalLinkage, initializer,
              stmt_var.ident.value.value());
          gen->Builder.SetInsertPoint(gen->global_init_block);
          init_val = gen->gen_expr(stmt_var.expr);
          gen->Builder.CreateStore(init_val, var_ptr);
        }
      } else {
        llvm::Function *TheFunction =
            gen->Builder.GetInsertBlock()->getParent();

        if (!gen->stmt_orde.empty()) {
          /*llvm::BasicBlock *bb = gen->stmt_orde.top().first;

          llvm::IRBuilder<> tmp_builder(bb->getTerminator());

          var_ptr = tmp_builder.CreateAlloca(llvm_type, nullptr, name);*/
          var_ptr = CreateEntryBlockAlloca(TheFunction, llvm_type, name);
        } else {
          var_ptr = CreateEntryBlockAlloca(TheFunction, llvm_type, name);
        }

        if (init_val) {
          llvm::Value *store_ptr = var_ptr;
          gen->Builder.CreateStore(init_val, store_ptr);
        } else {
          const std::string &on_ins_name =
              "on_instance$MOD" + var_type.user_type;
          if (gen->declared_funcs.contains(on_ins_name)) {
            llvm::Value *ins_val =
                *call_func(on_ins_name, {}, gen, stmt_var.line);
            gen->Builder.CreateStore(ins_val, var_ptr);
            initialized = true;
            if (!var_type.is_borrowed) {
              is_owner = true;
              is_borrowed = false;
            }
          }
        }
      }

      Type current_context_type;
      if (context_type.has_value()) current_context_type = *context_type;

      const auto &t =
          var_type.kind != Type::Kind::None ? var_type : current_context_type;

      Var var =
          gen->insert_var(stmt_var.ident.value.value(), nullptr, llvm_type,
                          base_type, t, var_ptr, stmt_var.is_mutable,
                          gen->current_mode == Mode::Global, t.user_type);
      gen->m_vars.at(var.name).is_owner = is_owner;
      gen->m_vars.at(var.name).is_borrowed = is_borrowed;
      gen->m_vars.at(var.name).moved = (!initialized && init_val == nullptr);

      if (m_preprocessor_bool.contains(
              "__YASOS_EXPERIMENTAL_MEMORY_MANAGEMENT__") &&
          std::holds_alternative<NodeExprIdent>(stmt_var.expr.var)) {
        const auto &val = std::get<NodeExprIdent>(stmt_var.expr.var);
        const auto &var = gen->m_vars.at(val.ident.value.value());
        if (var.is_owner && !is_borrowed) {
          gen->m_vars.at(val.ident.value.value()).moved = true;
        }
      }
    }

    void operator()(
        const NodeStmtAssign &stmt) const {  // -> value, target, op_token
      bool is_owner = false;
      bool expr_retains_ownership = true;
      bool is_borrowed = false;
      Type type;

      if (std::holds_alternative<NodeExprIdent>(stmt.target.var)) {
        const auto &ident = std::get<NodeExprIdent>(stmt.target.var);
        if (gen->m_vars.contains(ident.ident.value.value()))
          type = gen->m_vars.at(ident.ident.value.value()).meta_type;

        call_destroy(gen, gen->m_vars.at(ident.ident.value.value()), true);
      }

      if (m_preprocessor_bool.contains(
              "__YASOS_EXPERIMENTAL_MEMORY_MANAGEMENT__")) {
        if (std::holds_alternative<NodeExprNew>(stmt.value.var)) {
          const auto &val = std::get<NodeExprNew>(stmt.value.var);
          is_owner = true;
          expr_retains_ownership = false;
        } else if (std::holds_alternative<NodeExprCall>(stmt.value.var)) {
          const auto &val = std::get<NodeExprCall>(stmt.value.var);
          const std::string &name = val.name.value.value();

          for (const auto &func : gen->m_funcs) {
            if (func.name == name) {
              is_owner = func.ret_info.source_type.is_ref &&
                         !func.ret_info.source_type.is_borrowed &&
                         !type.is_borrowed;
              expr_retains_ownership = true;
            }
          }
        } else if (std::holds_alternative<NodeExprProperty>(stmt.value.var)) {
          const auto &expr_property =
              std::get<NodeExprProperty>(stmt.value.var);
          if (expr_property.is_func) {
            // std::cerr << expr_property.property.value.value() << "\n";
            const std::string &func_name = expr_property.property.value.value();
            std::string struct_template;
            std::string struct_name =
                gen->m_vars.at(expr_property.base_tok.value.value())
                    .struct_template;

            for (const auto &var : gen->m_vars) {
              if (var.second.base_type->isStructTy() &&
                  expr_property.base_tok.value.value() == var.second.name) {
                struct_name = var.second.name;
                struct_template = var.second.base_type->getStructName().str();
              }
            }

            const std::string &func_name_mangled =
                func_name + std::string("$MOD") + struct_template;

            for (const auto &func : gen->m_funcs) {
              if (func.name == func_name_mangled) {
                is_owner = func.ret_info.source_type.is_ref &&
                           !func.ret_info.source_type.is_borrowed;
                expr_retains_ownership = true;
              }
            }
          } else {
            is_owner = false;
          }
        } else if (std::holds_alternative<NodeExprIdent>(stmt.value.var)) {
          const auto &expr_ident = std::get<NodeExprIdent>(stmt.value.var);
          if (gen->m_vars.contains(expr_ident.ident.value.value())) {
            is_owner = gen->m_vars.at(expr_ident.ident.value.value()).is_owner;
            expr_retains_ownership = is_owner;
          }

          if (!type.is_borrowed &&
              gen->m_vars.at(expr_ident.ident.value.value()).is_borrowed) {
            add_error("can not transfer ownership from a borrow\n", stmt.line);
            return;
          }

          if (!type.is_borrowed &&
              gen->m_vars.at(expr_ident.ident.value.value()).is_owner) {
            // gen->m_vars.at(expr_ident.ident.value.value()).moved = true;
            expr_retains_ownership = false;
          }

          /*if (std::holds_alternative<NodeExprIdent>(stmt.target.var)) {
            const auto &var_ident = std::get<NodeExprIdent>(stmt.target.var);
            gen->m_vars.at(var_ident.ident.value.value()).is_borrowed =
          }*/
        }

        if (type.is_borrowed) {
          is_borrowed = true;
          is_owner = false;
          expr_retains_ownership = true;
        }
      }

      llvm::Value *target_ptr = nullptr;

      if (std::holds_alternative<NodeExprIdent>(stmt.target.var)) {
        NodeExprIdent expr_ident = std::get<NodeExprIdent>(stmt.target.var);
        const std::string &name = expr_ident.ident.value.value();

        if (gen->m_raw_var_exprs.contains(name)) {
          auto it = gen->m_raw_var_exprs.find(name);
          it->second = stmt.value;
        }

        if (!gen->m_vars.contains(name)) {
          add_error("Variable (" + name + ") not declared", stmt.line);
          return;
        }

        if (!gen->m_vars.at(name).is_mutable) {
          add_error("Variable (" + name + ") is not mutable", stmt.line);
          return;
        }

        target_ptr = gen->m_vars.at(name).var_ptr;
        gen->m_vars.at(name).moved = false;
      } else if (std::holds_alternative<NodeExprListElement>(stmt.target.var)) {
        NodeExprListElement expr_ele =
            std::get<NodeExprListElement>(stmt.target.var);
        target_ptr = gen->gen_expr(expr_ele, true);
      } else if (std::holds_alternative<NodeExprDeref>(stmt.target.var)) {
        NodeExprDeref expr_deref = std::get<NodeExprDeref>(stmt.target.var);
        target_ptr = gen->gen_expr(expr_deref, true);
      } else if (std::holds_alternative<NodeExprProperty>(stmt.target.var)) {
        NodeExprProperty expr_property =
            std::get<NodeExprProperty>(stmt.target.var);
        target_ptr = gen->gen_expr(expr_property, true);
      } else {
        throw std::runtime_error(
            "Solo asignaciones a identificadores soportadas por ahora");
      }

      llvm::Value *value = gen->gen_expr(stmt.value);
      if (stmt.op_tok.type == TokenType::plus_eq ||
          stmt.op_tok.type == TokenType::minus_eq ||
          stmt.op_tok.type == TokenType::star_eq ||
          stmt.op_tok.type == TokenType::slash_eq) {
        TokenType tok;
        if (stmt.op_tok.type == TokenType::plus_eq)
          tok = TokenType::plus;
        else if (stmt.op_tok.type == TokenType::minus_eq)
          tok = TokenType::minus;
        else if (stmt.op_tok.type == TokenType::star_eq)
          tok = TokenType::star;
        else
          tok = TokenType::slash;

        NodeExpr expr_bin = NodeExpr(NodeExprBinary{
            .lhs = std::make_shared<NodeExpr>(stmt.target),
            .op_token = Token{.type = tok, .value = "", .line = stmt.line},
            .rhs = std::make_shared<NodeExpr>(stmt.value),
            .line = stmt.line});

        value = gen->gen_expr(expr_bin);
      }
      llvm::Value *store_ptr = target_ptr;
      llvm::Type *target_type = target_ptr->getType();

      if (target_type->isPointerTy() && value->getType() != target_type) {
        store_ptr = gen->Builder.CreateBitCast(
            target_ptr, value->getType()->getPointerTo());
      }

      gen->Builder.CreateStore(value, store_ptr);

      /*if (m_preprocessor_bool.contains(
              "__YASOS_EXPERIMENTAL_MEMORY_MANAGEMENT__") &&
          std::holds_alternative<NodeExprIdent>(stmt.value.var)) {
        const auto &val = std::get<NodeExprIdent>(stmt.value.var);
        const auto &var = gen->m_vars.at(val.ident.value.value());
        if (var.is_owner) {
          gen->m_vars.at(val.ident.value.value()).moved = true;
        }
      }*/

      if (std::holds_alternative<NodeExprIdent>(stmt.value.var)) {
        gen->m_vars
            .at(std::get<NodeExprIdent>(stmt.value.var).ident.value.value())
            .moved = !expr_retains_ownership;
      }
    }

    void operator()(const NodeStmtVarRe &stmt_var) const {
      // Obsolete function: now StmtAssign is use for all
    }

    void operator()(const NodeStmtIf &stmt_if) const {
      static int label_counter = 0;
      int var_n = gen->m_vars.size();

      llvm::Function *function = gen->Builder.GetInsertBlock()->getParent();

      int current = label_counter++;
      llvm::BasicBlock *endBlock = llvm::BasicBlock::Create(
          TheContext, "endif_" + std::to_string(current), function);
      llvm::BasicBlock *elseBlock = llvm::BasicBlock::Create(
          TheContext, "else_" + std::to_string(current), function);

      llvm::BasicBlock *ifBlock = llvm::BasicBlock::Create(
          TheContext, "if_" + std::to_string(current), function);

      std::vector<llvm::BasicBlock *> elifBlocks;
      for (size_t i = 0; i < stmt_if.elif_conditions.size(); ++i) {
        elifBlocks.push_back(llvm::BasicBlock::Create(
            TheContext,
            "elif_" + std::to_string(current) + "_" + std::to_string(i),
            function));
      }

      llvm::Value *condVal = gen->gen_expr(stmt_if.condition);
      llvm::Value *condBool = gen->Builder.CreateICmpNE(
          condVal, llvm::ConstantInt::get(condVal->getType(), 0), "if_cond");

      std::optional<bool> constant_val = is_constant_value(gen, condBool);
      bool always_if = false;
      if (constant_val.has_value()) {
        if (constant_val.value()) {
          add_warning(
              "constant expression as 'true' in if, erase the conditional o "
              "build a scope or the compiler will never reach elif and else",
              stmt_if.line);
          always_if = true;
        } else
          add_warning(
              "constant expression as 'false' in if, compiler will never be "
              "able to reach it",
              stmt_if.line);
      }

      if (!stmt_if.elif_conditions.empty()) {
        gen->Builder.CreateCondBr(condBool, ifBlock, elifBlocks[0]);
      } else {
        gen->Builder.CreateCondBr(condBool, ifBlock, elseBlock);
      }

      gen->Builder.SetInsertPoint(ifBlock);
      for (auto stmt : stmt_if.then_branch) {
        gen->gen_stmt(stmt);
      }
      clean_after_scope(gen, var_n, stmt_if.line);
      gen->Builder.CreateBr(endBlock);

      for (size_t i = 0; i < stmt_if.elif_conditions.size(); ++i) {
        gen->Builder.SetInsertPoint(elifBlocks[i]);
        llvm::Value *elifCond = gen->gen_expr(stmt_if.elif_conditions[i]);
        llvm::Value *elifBool = gen->Builder.CreateICmpNE(
            elifCond, llvm::ConstantInt::get(elifCond->getType(), 0),
            "elif_cond");

        std::optional<bool> constant_val = is_constant_value(gen, elifBool);
        if (constant_val.has_value()) {
          if (constant_val.value() && !always_if)
            add_warning(
                "constant expression as 'true' in elif, compiler will always "
                "ignore 'if' and other 'elif'",
                stmt_if.line);
          else if (!always_if)
            add_warning(
                "constant expression as 'false' in elif, compiler will never "
                "be able to reach it",
                stmt_if.line);
        }

        llvm::BasicBlock *nextBlock = (i + 1 < stmt_if.elif_conditions.size())
                                          ? elifBlocks[i + 1]
                                          : elseBlock;

        gen->Builder.CreateCondBr(
            elifBool,
            llvm::BasicBlock::Create(TheContext,
                                     "elif_body_" + std::to_string(current) +
                                         "_" + std::to_string(i),
                                     function),
            nextBlock);

        gen->Builder.SetInsertPoint(llvm::cast<llvm::BasicBlock>(
            gen->Builder.GetInsertBlock()->getTerminator()->getSuccessor(0)));
        for (auto stmt : stmt_if.elif_branches[i]) {
          gen->gen_stmt(stmt);
        }
        clean_after_scope(gen, var_n, stmt_if.line);
        gen->Builder.CreateBr(endBlock);
      }

      gen->Builder.SetInsertPoint(elseBlock);
      for (auto stmt : stmt_if.else_branch) {
        gen->gen_stmt(stmt);
      }

      clean_after_scope(gen, var_n, stmt_if.line);

      gen->Builder.CreateBr(endBlock);

      gen->Builder.SetInsertPoint(endBlock);
    }

    void operator()(const NodeStmtWhile &stmt_while) const {
      static int label_counter = 0;
      int current = ++label_counter;

      llvm::Function *function = gen->Builder.GetInsertBlock()->getParent();

      llvm::BasicBlock *startBlock = llvm::BasicBlock::Create(
          TheContext, "while_" + std::to_string(current) + "_start", function);
      llvm::BasicBlock *bodyBlock = llvm::BasicBlock::Create(
          TheContext, "while_" + std::to_string(current) + "_body", function);
      llvm::BasicBlock *endBlock = llvm::BasicBlock::Create(
          TheContext, "while_" + std::to_string(current) + "_end", function);
      gen->stmt_orde.push({startBlock, {endBlock, nullptr}});

      gen->Builder.CreateBr(startBlock);

      gen->Builder.SetInsertPoint(startBlock);
      llvm::Value *condVal = gen->gen_expr(stmt_while.condition);
      llvm::Value *condBool = gen->Builder.CreateICmpNE(
          condVal, llvm::ConstantInt::get(condVal->getType(), 0), "while_cond");
      gen->Builder.CreateCondBr(condBool, bodyBlock, endBlock);
      gen->Builder.SetInsertPoint(bodyBlock);

      std::optional<bool> constant_val = is_constant_value(gen, condBool);
      if (constant_val.has_value()) {
        if (constant_val.value())
          add_warning(
              "constant expression as 'true' in while, use loop instead",
              stmt_while.line);
        else
          add_warning(
              "constant expression as 'false' in while, compiler will never be "
              "able to reach it",
              stmt_while.line);
      }

      size_t var_n = gen->m_vars.size();
      Mode last_mode = gen->mod;
      gen->mod = Mode::Loop;
      for (auto stmt : stmt_while.then_branch) {
        gen->gen_stmt(stmt);
      }
      gen->mod = last_mode;
      clean_after_scope(gen, var_n, stmt_while.line);

      gen->Builder.CreateBr(startBlock);

      gen->Builder.SetInsertPoint(endBlock);
      gen->stmt_orde.pop();
    }
    void operator()(const NodeStmtLoop &stmt_loop) const {
      static int label_counter = 0;
      int current = ++label_counter;

      llvm::Function *function = gen->Builder.GetInsertBlock()->getParent();

      llvm::BasicBlock *loopBlock = llvm::BasicBlock::Create(
          TheContext, "loop_" + std::to_string(current) + "_start", function);
      llvm::BasicBlock *endBlock = llvm::BasicBlock::Create(
          TheContext, "loop_" + std::to_string(current) + "_end", function);
      gen->stmt_orde.push({loopBlock, {endBlock, nullptr}});

      gen->Builder.CreateBr(loopBlock);

      gen->Builder.SetInsertPoint(loopBlock);

      size_t var_n = gen->m_vars.size();
      Mode last_mode = gen->mod;
      gen->mod = Mode::Loop;
      for (auto stmt : stmt_loop.then_branch) {
        gen->gen_stmt(stmt);
      }
      gen->mod = last_mode;
      clean_after_scope(gen, var_n, stmt_loop.line);

      gen->Builder.CreateBr(loopBlock);

      gen->Builder.SetInsertPoint(endBlock);
      gen->stmt_orde.pop();
    }

    void operator()(const NodeStmtFor &stmt_for) const {
      size_t var_n_before_loop = gen->m_vars.size();

      for (auto stmt : stmt_for.init) gen->gen_stmt(stmt);

      static int label_counter = 0;
      int current = ++label_counter;

      llvm::Function *func = gen->Builder.GetInsertBlock()->getParent();

      llvm::BasicBlock *start_bb = llvm::BasicBlock::Create(
          TheContext, "for_start_" + std::to_string(current), func);
      llvm::BasicBlock *body_bb = llvm::BasicBlock::Create(
          TheContext, "for_body_" + std::to_string(current), func);
      llvm::BasicBlock *update_bb = llvm::BasicBlock::Create(
          TheContext, "for_update_" + std::to_string(current), func);
      llvm::BasicBlock *end_bb = llvm::BasicBlock::Create(
          TheContext, "for_end_" + std::to_string(current), func);

      gen->stmt_orde.push({start_bb, {end_bb, update_bb}});

      gen->Builder.CreateBr(start_bb);

      gen->Builder.SetInsertPoint(start_bb);
      llvm::Value *cond_val = gen->gen_expr(stmt_for.condition);
      llvm::Value *cond_bool = gen->Builder.CreateICmpNE(
          cond_val, llvm::ConstantInt::get(cond_val->getType(), 0), "for_cond");
      gen->Builder.CreateCondBr(cond_bool, body_bb, end_bb);

      std::optional<bool> constant_val = is_constant_value(gen, cond_bool);
      if (constant_val.has_value()) {
        if (constant_val.value())
          add_warning("constant expression as 'true' in for, use loop instead",
                      stmt_for.line);
        else
          add_warning(
              "constant expression as 'false' in for, compiler will never be "
              "able to reach it",
              stmt_for.line);
      }

      gen->mod = Mode::Loop;
      size_t var_n_before_iteration = gen->m_vars.size();
      gen->Builder.SetInsertPoint(body_bb);
      for (auto stmt : stmt_for.code_branch) gen->gen_stmt(stmt);
      clean_after_scope(gen, var_n_before_iteration, stmt_for.line);
      gen->Builder.CreateBr(update_bb);

      gen->Builder.SetInsertPoint(update_bb);
      Mode last_mode = gen->mod;
      for (auto stmt : stmt_for.update) gen->gen_stmt(stmt);
      gen->mod = last_mode;
      gen->Builder.CreateBr(start_bb);

      gen->Builder.SetInsertPoint(end_bb);

      clean_after_scope(gen, var_n_before_loop, stmt_for.line);

      gen->stmt_orde.pop();
    }

    void operator()(const NodeStmtForeach &stmt) const {
      size_t var_n = gen->m_vars.size();
      static int counter = 0;

      llvm::Function *func = gen->Builder.GetInsertBlock()->getParent();
      llvm::BasicBlock *init_block =
          llvm::BasicBlock::Create(TheContext, "foreach_init", func);
      llvm::BasicBlock *body_block =
          llvm::BasicBlock::Create(TheContext, "foreach_body", func);
      llvm::BasicBlock *update_block =
          llvm::BasicBlock::Create(TheContext, "foreach_update", func);
      llvm::BasicBlock *end_block =
          llvm::BasicBlock::Create(TheContext, "foreach_end", func);

      TypeMapping type = map_type_to_llvm(stmt.type, gen);
      llvm::Value *val_foreach =
          gen->Builder.CreateAlloca(type.type, nullptr, "val_foreach");

      gen->insert_var(stmt.ident.value.value(), nullptr, type.type,
                      type.base_type, stmt.type, val_foreach, false, false,
                      stmt.type.user_type, false);

      llvm::Type *integer_type = llvm::Type::getInt32Ty(TheContext);
      llvm::Value *zero =
          llvm::ConstantInt::get(llvm::Type::getInt32Ty(TheContext), 0);
      llvm::Value *i_foreach =
          gen->Builder.CreateAlloca(integer_type, nullptr, "i_foreach");
      gen->Builder.CreateStore(zero, i_foreach);
      gen->insert_var("__foreach_i__" + std::to_string(counter++), nullptr,
                      integer_type, integer_type,
                      Type{Type::Kind::Int, false, true, false, "", nullptr},
                      i_foreach, true, false, "", false);

      gen->stmt_orde.push({init_block, {end_block, update_block}});
      gen->Builder.CreateBr(init_block);
      gen->Builder.SetInsertPoint(init_block);
      llvm::Value *i_value =
          gen->Builder.CreateLoad(integer_type, i_foreach, "i_value_foreach");

      if (std::holds_alternative<NodeExprIdent>(stmt.value.var)) {
        const auto &ident = std::get<NodeExprIdent>(stmt.value.var);
        const auto &var = gen->m_vars.at(ident.ident.value.value());

        if (var.meta_type.user_type == "") return;

        const std::string &func_name = "iterate";
        std::string struct_template = var.base_type->getStructName().str();
        ;

        const std::string &func_name_mangled =
            func_name + std::string("$MOD") + struct_template;

        llvm::Value *base = gen->gen_expr(stmt.value);
        llvm::Value *base_ptr = base;
        llvm::Type *base_type = base->getType();

        if (!base->getType()->isPointerTy()) {
          llvm::Value *tmp =
              gen->Builder.CreateAlloca(base_type, nullptr, "struct_tmp");
          gen->Builder.CreateStore(base, tmp);
          base_ptr = tmp;
        }

        std::vector<llvm::Value *> args;
        // auto va = gen->Builder.CreateLoad(var.type, var.var_ptr, "a");
        // args.push_back(va);
        args.push_back(base_ptr);
        args.push_back(i_foreach);

        gen->Builder.CreateStore(
            *call_func_raw_args(func_name_mangled, args, gen, stmt.line),
            val_foreach);
      }
      i_value = gen->Builder.CreateLoad(integer_type, i_foreach, "i_load");
      llvm::Value *condition = gen->Builder.CreateICmpNE(
          i_value,
          llvm::ConstantInt::get(llvm::Type::getInt32Ty(TheContext), -1),
          "foreach_condition");
      gen->Builder.CreateCondBr(condition, body_block, end_block);

      size_t var_n_before_iteration = gen->m_vars.size();
      gen->Builder.SetInsertPoint(body_block);
      for (auto stmt : stmt.code_branch) {
        gen->gen_stmt(stmt);
      }
      clean_after_scope(gen, var_n_before_iteration, stmt.line);
      gen->Builder.CreateBr(update_block);

      gen->Builder.SetInsertPoint(update_block);
      llvm::Value *new_i_val = gen->Builder.CreateAdd(
          i_value, llvm::ConstantInt::get(integer_type, 1), "foreach_inc");
      gen->Builder.CreateStore(new_i_val, i_foreach);
      gen->Builder.CreateBr(init_block);

      gen->Builder.SetInsertPoint(end_block);
      clean_after_scope(gen, var_n, stmt.line);
      gen->stmt_orde.pop();
    }

    void operator()(const NodeStmtStop &stmt_stop) const {
      if (gen->stmt_orde.empty()) {
        add_error("Can not stop an inexistent loop", stmt_stop.line);
      }
      llvm::BasicBlock *loop_end = gen->stmt_orde.top().second.first;
      gen->Builder.CreateBr(loop_end);

      llvm::Function *func = gen->Builder.GetInsertBlock()->getParent();
      llvm::BasicBlock *after_stop =
          llvm::BasicBlock::Create(TheContext, "after_stop");
      gen->Builder.SetInsertPoint(after_stop);
    }

    void operator()(const NodeStmtContinue &stmt_continue) const {
      if (gen->stmt_orde.empty()) {
        add_error("Can not use 'continue' in an inexistent loop",
                  stmt_continue.line);
      }

      if (gen->stmt_orde.top().second.second != nullptr) {  // is for
        llvm::BasicBlock *for_update = gen->stmt_orde.top().second.second;
        gen->Builder.CreateBr(for_update);
      } else {
        llvm::BasicBlock *loop_start = gen->stmt_orde.top().first;
        gen->Builder.CreateBr(loop_start);
      }

      llvm::Function *func = gen->Builder.GetInsertBlock()->getParent();
      llvm::BasicBlock *after_continue =
          llvm::BasicBlock::Create(TheContext, "after_continue");
      gen->Builder.SetInsertPoint(after_continue);
    }

    void operator()(NodeStmtDefFunc &stmt_def_func) const {
      std::string name = stmt_def_func.name.value.value();
      bool is_pub = stmt_def_func.is_pub;
      bool is_extern = stmt_def_func.is_extern;
      bool is_inline = false;
      bool is_super_main = false;
      bool no_discard = false;

      if (is_string_in_vec("main", stmt_def_func.flags)) {
        name = "main";
        is_super_main = true;
      }
      if (is_string_in_vec("pub", stmt_def_func.flags)) is_pub = true;
      if (is_string_in_vec("extern", stmt_def_func.flags)) is_extern = true;
      if (is_string_in_vec("inline", stmt_def_func.flags)) is_inline = true;
      if (is_string_in_vec("no-discard", stmt_def_func.flags))
        no_discard = true;

      NodeStmtDefFunc generic_func = stmt_def_func;  // for generic
      for (const auto &mod : m_mod) {
        name.append("$MOD" + mod);
        generic_func.impls.push_back(mod);
      }
      const std::string &last_func = gen->current_func;
      gen->current_func = name;

      std::vector<std::pair<std::string, FuncParamInfo>> args;

      if (stmt_def_func.generic) {
        gen->generic_functions.insert({name, {generic_func, {}}});
        return;
      }

      bool ret_indirect = is_big_struct(
          map_type_to_llvm(stmt_def_func.return_type, gen).type, gen);
      if (ret_indirect)
        args.push_back(
            {"__yshidden__ret__",
             FuncParamInfo{
                 stmt_def_func.return_type,
                 map_type_to_llvm(stmt_def_func.return_type, gen).type,
                 false}});

      for (const auto &arg : stmt_def_func.args) {
        args.push_back({arg.name, FuncParamInfo{arg.arg_type, NULL, false}});
        args.back().second.source_type.is_borrowed = arg.is_borrowed;
        args.back().second.source_type.is_owner =
            !arg.is_borrowed && arg.is_ref && name != "main";
      }

      size_t var_n = gen->m_vars.size();

      llvm::Type *ret_type =
          map_type_to_llvm(stmt_def_func.return_type, gen,
                           stmt_def_func.return_type.is_ref, true)
              .type;
      llvm::Type *ret_type_c =
          map_type_to_llvm(stmt_def_func.ret_var.type, gen,
                           stmt_def_func.ret_var.type.is_ref, true)
              .type;

      // is_valid_ret_type(gen, ret_type_c, stmt_def_func.line);

      if (name == "main") ret_type = llvm::Type::getInt32Ty(TheContext);

      std::vector<llvm::Type *> param_types;
      if (ret_indirect)
        param_types.push_back(llvm::PointerType::getUnqual(
            map_type_to_llvm(stmt_def_func.return_type, gen).type));

      int i_ind = 0;
      for (auto &c_arg : stmt_def_func.args) {
        TypeMapping tym =
            map_type_to_llvm(c_arg.arg_type, gen, c_arg.arg_type.is_ref);
        if (is_big_struct(tym.type, gen)) {
          param_types.push_back(llvm::PointerType::getUnqual(tym.type));
          args[i_ind].second.abi_type = tym.type;
          args[i_ind++].second.indirect = true;
        } else {
          param_types.push_back(tym.type);
          args[i_ind++].second.abi_type = tym.type;
        }
      }

      gen->declared_funcs.insert(
          {name,
           {stmt_def_func.ret_var.line == -1 ? ret_type : ret_type_c,
            param_types}});

      llvm::FunctionType *func_type = llvm::FunctionType::get(
          ret_indirect ? llvm::Type::getVoidTy(TheContext) : ret_type,
          param_types, stmt_def_func.is_vargs);

      FuncRetInfo ret_info{
          stmt_def_func.return_type,
          map_type_to_llvm(stmt_def_func.return_type, gen).type, ret_indirect};
      Func f = {name,
                args,
                ret_info,
                is_inline,
                nullptr,
                func_type,
                stmt_def_func.code_branch,
                stmt_def_func.source_code,
                no_discard};

      llvm::GlobalValue::LinkageTypes linkage =
          is_extern ? llvm::Function::ExternalLinkage
                    : llvm::Function::InternalLinkage;

      linkage = is_pub ? llvm::Function::ExternalLinkage : linkage;

      if (is_inline) {
        gen->m_funcs.push_back(f);
        return;
      };

      if (name == "main") {
        linkage = llvm::Function::ExternalLinkage;
      }

      llvm::Function *func;
      if (is_super_main) {
        llvm::FunctionType *func_type_main = llvm::FunctionType::get(
            llvm::Type::getInt32Ty(TheContext),
            {llvm::Type::getInt32Ty(TheContext),
             llvm::PointerType::getUnqual(llvm::Type::getInt8Ty(TheContext))},
            false);

        func = llvm::Function::Create(func_type_main, linkage, "main",
                                      *gen->ModModule);
      } else {
        func =
            llvm::Function::Create(func_type, linkage, name, *gen->ModModule);
      }

      f.llvm_func = func;
      gen->m_funcs.push_back(f);

      func->addFnAttr("stackrealign");
      func->setCallingConv(llvm::CallingConv::C);

      if (ret_indirect) {
        func->addParamAttr(0, llvm::Attribute::getWithStructRetType(
                                  TheContext, ret_info.abi_type));
        func->addParamAttr(
            0, llvm::Attribute::getWithAlignment(TheContext, llvm::Align(8)));
      }

      for (int i = 0; i < f.args.size(); i++) {
        if (f.args[i].second.indirect) {
          int j = i + (ret_indirect ? 1 : 0);
          func->addParamAttr(j, llvm::Attribute::getWithByValType(
                                    TheContext, f.args[i].second.abi_type));
          func->addParamAttr(
              j, llvm::Attribute::getWithAlignment(TheContext, llvm::Align(8)));
        }
      } 

      if (!stmt_def_func.is_defined || is_extern) return;

      llvm::BasicBlock *entry =
          llvm::BasicBlock::Create(TheContext, name, func);
      gen->Builder.SetInsertPoint(entry);

      llvm::AllocaInst *ret_slot = nullptr;

      if (!ret_type || ret_type->isVoidTy()) {
        gen->return_slot = nullptr;
      } else {
        gen->return_slot = gen->Builder.CreateAlloca(ret_type, nullptr, "ret");
      }

      Mode last_mode = gen->current_mode;
      gen->current_mode = Mode::Function;
      gen->current_func = last_func;

      if (stmt_def_func.ret_var.line != 1) {
        TypeMapping type_mapping = map_type_to_llvm(
            stmt_def_func.ret_var.type, gen, stmt_def_func.ret_var.type.is_ref);
        llvm::Type *base_type = type_mapping.base_type;
        llvm::Type *llvm_type = type_mapping.type;

        llvm::Value *var_ptr =
            gen->Builder.CreateAlloca(llvm_type, nullptr, name);

        Var var = gen->insert_var(stmt_def_func.ret_var.ident.value.value(),
                                  nullptr, llvm_type, base_type,
                                  stmt_def_func.ret_var.type, var_ptr, true,
                                  gen->current_mode == Mode::Global, "", true);
      }

      if (is_super_main) {
        llvm::StructType *struct_ty =
            gen->m_struct_templates.at("EnvArgs").llvm_type;

        llvm::Value *env_args =
            *call_func_raw_args("new$MODEnvArgs",
                                {
                                    func->getArg(0),  // argc
                                    func->getArg(1)   // argv
                                },
                                gen, stmt_def_func.line, false, true);

        Type built_type = Type{
            Type::Kind::UserDefined,
            false,
            true,
            false,
            "EnvArgs",
            std::make_shared<Type>(Type{Type::Kind::UserDefined, false, false,
                                        false, "EnvArgs", nullptr})};
        llvm::AllocaInst *alloca =
            gen->Builder.CreateAlloca(struct_ty, nullptr, "envargs_alloca");
        gen->Builder.CreateStore(env_args, alloca);
        gen->insert_var("args", nullptr, struct_ty, struct_ty, built_type,
                        alloca, false, false, "EnvArgs", true);
        gen->m_vars.at("args").is_owner = true;
      }

      auto argIt = func->arg_begin();
      int i = 0;

      if (ret_indirect || ret_info.indirect) {
        argIt->setName("__yshidden_ret__");
        gen->insert_var("__yshidden_ret__", nullptr, ret_info.abi_type, nullptr,
                        ret_info.source_type, &*argIt, true, false,
                        ret_info.source_type.user_type, true);
        ++argIt;
      }

      for (const auto &c_arg : stmt_def_func.args) {
        argIt->setName(c_arg.name);
        TypeMapping type_mapping =
            map_type_to_llvm(c_arg.arg_type, gen, c_arg.arg_type.is_ref);
        llvm::Type *type = type_mapping.type;
        llvm::Type *base_type = type_mapping.base_type;

        if (!args[i].second.indirect) {
          llvm::AllocaInst *alloca_inst = gen->Builder.CreateAlloca(
              argIt->getType(), nullptr, c_arg.name + "_local");

          gen->Builder.CreateStore(&*argIt, alloca_inst);

          gen->insert_var(c_arg.name, nullptr, type, base_type, c_arg.arg_type,
                          alloca_inst, true, false, c_arg.arg_type.user_type,
                          true);
        } else {
          llvm::Value *ptr = &*argIt;
          gen->insert_var(c_arg.name, nullptr, type, base_type, c_arg.arg_type,
                          ptr, true, false, c_arg.arg_type.user_type, true);
        }
        if (c_arg.is_ref && !c_arg.is_borrowed && name != "main")
          gen->m_vars.at(c_arg.name).is_owner = true;
        if (c_arg.is_borrowed) gen->m_vars.at(c_arg.name).is_borrowed = true;

        ++argIt;
      }

      llvm::BasicBlock *clean = llvm::BasicBlock::Create(TheContext, name);
      gen->current_clean_block = clean;
      for (auto stmt : stmt_def_func.code_branch) {
        gen->gen_stmt(stmt);
      }

      bool destroy = false;
      size_t start = 0;
      while (true) {
        size_t end = name.find('$', start);

        std::string segment;
        if (end == std::string::npos) {
          segment = name.substr(start);
        } else {
          segment = name.substr(start, end - start);
        }

        if (segment == "destroy" || segment == "drop") {
          destroy = true;
        }

        if (end == std::string::npos) break;
        start = end + 1;
      }

      if (ret_type->isVoidTy() && stmt_def_func.ret_var.line == -1 &&
          name != "__yshidden_global_init_block__") {
        gen->Builder.CreateBr(gen->current_clean_block);
      } else if (name == "main" && !gen->returned) {
        llvm::Value *val =
            llvm::ConstantInt::get(llvm::Type::getInt32Ty(TheContext), 0);
        gen->Builder.CreateStore(val, gen->return_slot);
        gen->Builder.CreateBr(gen->current_clean_block);
      } else if (stmt_def_func.ret_var.line != -1) {
        llvm::Value *ret_val = nullptr;
        if (gen->m_vars.contains(stmt_def_func.ret_var.ident.value.value())) {
          llvm::Value *var =
              gen->m_vars.at(stmt_def_func.ret_var.ident.value.value()).var_ptr;
          if (true) ret_val = var;
          ret_val = gen->Builder.CreateLoad(
              gen->m_vars.at(stmt_def_func.ret_var.ident.value.value()).type,
              var, stmt_def_func.ret_var.ident.value.value());
        }
        gen->Builder.CreateStore(ret_val, gen->return_slot);
      }

      gen->Builder.ClearInsertionPoint();
      if (name == "__yshidden_global_init_block__") goto stmt_def_end;

      func->insert(func->end(), clean);
      gen->Builder.SetInsertPoint(clean);

      if (ret_indirect) {
        llvm::Value *ret_arg = gen->m_vars.at("__yshidden_ret__").var_ptr;
        llvm::Value *ret_val = gen->Builder.CreateLoad(
            ret_info.abi_type, gen->return_slot, "ret_indirect_load");
        gen->Builder.CreateStore(ret_val, ret_arg);
      }

      clean_after_scope(gen, var_n, stmt_def_func.line);

      if (gen->return_slot != nullptr && ret_info.indirect) {
        gen->Builder.CreateRetVoid();
      } else if (gen->return_slot != nullptr) {
        llvm::Value *ret_val =
            gen->Builder.CreateLoad(ret_type, gen->return_slot, "ret_load");
        gen->Builder.CreateRet(ret_val);
      } else
        gen->Builder.CreateRetVoid();

    stmt_def_end:
      gen->current_mode = last_mode;
      gen->returned = false;
      if (name == "__yshidden_global_init_block__") {
        gen->global_init_block = entry;
        llvm::appendToGlobalCtors(*gen->ModModule, func, 65535);
        return;
      }
      gen->Builder.ClearInsertionPoint();
    }

    void operator()(const NodeStmtEndfn &stmt_end_fn)
        const {  // NOTE: OBSOLETE AND NOT USED FUNCTION
      add_warning(
          "'endfn' instruction won't work anymore, function will end after "
          "bracket being closed",
          stmt_end_fn.line);
    }

    void operator()(const NodeStmtRet &stmt_ret) const {
      llvm::Value *ret_val = gen->gen_expr(stmt_ret.value);
      gen->Builder.CreateStore(ret_val, gen->return_slot);
      gen->Builder.CreateBr(gen->current_clean_block);
      gen->returned = true;

      if (m_preprocessor_bool.contains(
              "__YASOS_EXPERIMENTAL_MEMORY_MANAGEMENT__")) {
        if (std::holds_alternative<NodeExprIdent>(stmt_ret.value.var)) {
          const auto &val = std::get<NodeExprIdent>(stmt_ret.value.var);
          bool is_func_borrowed_type = false;

          for (const auto &func : gen->m_funcs) {
            if (func.name == gen->current_func)
              is_func_borrowed_type = func.ret_info.source_type.is_borrowed;
          }

          if (gen->m_vars.contains(val.ident.value.value())) {
            gen->m_vars.at(val.ident.value.value()).moved =
                gen->m_vars.at(val.ident.value.value()).is_owner &&
                !gen->m_vars.at(val.ident.value.value()).is_borrowed &&
                !is_func_borrowed_type;
          }
        }
      }
    }

    void operator()(const NodeStmtUnload &stmt_unload) const {
      add_warning(
          "'unuse' instruction won't work anymore, use scopes or let the "
          "ownership rules do its shit",
          stmt_unload.line);
      // Not used (at least by the moment)
    }

    void operator()(const NodeStmtCall &stmt_call) const {
      const std::string &fn = stmt_call.name.value.value();

      std::vector<NodeExprPtr> arg_values = stmt_call.args;
      call_func(fn, arg_values, gen, stmt_call.line, false, true, false);
    }

    void operator()(const NodeStmtProperty &stmt_property) const {
      llvm::Value *val = gen->gen_expr(stmt_property.expr);
    }

    void operator()(const NodeStmtDeclmod &stmt_declmod) const {
      const std::string &ident = stmt_declmod.module_name.value.value();
      m_mod.push_back(ident);
    }
    void operator()(const NodeStmtEndmod &stmt_endmod) const {
      m_mod.pop_back();
    }
    void operator()(const NodeStmtUmod &stmt_umod) const {
      const std::string &name = stmt_umod.module_name.value.value();
      int mod_exists = false;
      for (int i = 0; i < m_mod.size(); ++i) {
        if (m_mod[i] == name) mod_exists = true;
      }
      if (!mod_exists) {
        add_error("Module '" + name + "' not found", stmt_umod.line);
      }

      for (const auto &fnc : m_fnc_mod) {
        if (fnc.first == name) gen->write("  .extern " + fnc.second);
      }
    }
    void operator()(const NodeStmtUbeepmod &stmt_umod) const {
      const std::string &name = stmt_umod.module_name.value.value();
      const std::vector<std::string> beepmodules = {"string", "std"};

      for (const std::string &module : beepmodules) {
        if (name == module) {
          const std::string &loc = "/usr/include/beepc/" + name + ".o";
          modules.push_back(loc);
          return;
        }
      }
      add_error("Unknown beep module", stmt_umod.line);
    }

    void operator()(const NodeStmtLlibrary &stmt_llibrary) const {
      gen->libraries.push_back(stmt_llibrary.name.value.value());
    }
    void operator()(const NodeStmtLibpath &stmt_libpath) const {
      gen->libpaths.push_back(stmt_libpath.path.value.value());
    }

    void operator()(const NodeStmtSetPtr &stmt_ptr) const {}

    void operator()(const NodeStmtGlobl &stmt_globl) const {
      // Not used (by the moment)
    }

    void operator()(const NodeStmtHeader &stmt_header) const {
      gen->is_header = true;
    }

    void operator()(const NodeStmtUhead &stmt_import) const {
      const std::string &name = stmt_import.mod_name.value.value();
      const std::string &path = name;

      const auto &real_path = seek_for_file(gen, path);
      std::ifstream input_file(real_path.string());

      if (!input_file.is_open()) {
        std::cerr << "Error: Could not open " << path << "\n";
      }

      std::stringstream full_source;
      std::string line;
      current_source_file = path;

      while (std::getline(input_file, line)) {
        full_source << line << '\n';
        ++current_line;
      }
      std::string source_code = full_source.str();

      Lexer lexer(std::move(source_code));
      std::vector<Token> tokens = lexer.tokenize();

      Parser parser(std::move(tokens));
      std::optional<NodeProg> program = parser.parse_prog();

      if (!program.has_value()) {
        std::cerr << "Parsing failed in file: " << name << "\n";
      }

      std::string base_name = fs::path(path).stem().string();
      std::string gen_name = base_name;

      auto temp_module = std::make_unique<llvm::Module>("temp", TheContext);
      Generator generator(program.value(), name,
                          std::move(temp_module));  // temporal module
      generator.include_directories = gen->include_directories;
      generator.include_directories.push_back(real_path.parent_path().string());
      generator.gen_prog(true);

      llvm::SmallVector<llvm::ReturnInst *, 8> Returns;

      for (const auto &glob_var : generator.m_vars) {
        if (glob_var.second.is_globl) gen->m_vars.insert(glob_var);
        llvm::GlobalVariable *g = new llvm::GlobalVariable(
            *gen->ModModule, glob_var.second.type, false,
            llvm::GlobalValue::ExternalLinkage, nullptr, glob_var.first);
      }

      /*llvm::ValueToValueMapTy VMap;
      for (auto &g : generator.ModModule->globals()) {
        llvm::GlobalVariable *new_g = new llvm::GlobalVariable(
            *gen->ModModule, g.getValueType(), g.isConstant(), g.getLinkage(),
            nullptr, g.getName());

        VMap[&g] = new_g;

        if (g.hasInitializer()) {
          llvm::Constant *new_init = llvm::MapValue(g.getInitializer(), VMap);
          new_g->setInitializer(new_init);
        }

        new_g->setAlignment(g.getAlign());
        new_g->setThreadLocalMode(g.getThreadLocalMode());
        new_g->setExternallyInitialized(g.isExternallyInitialized());
      }*/

      for (const auto &declared_func : generator.m_funcs) {
        if (gen->declared_funcs.contains(declared_func.name)) continue;

        llvm::Function *fn = llvm::Function::Create(
            declared_func.llvm_functype, llvm::Function::ExternalLinkage,
            declared_func.name, *gen->ModModule);

        for (int i = 0; i < declared_func.args.size(); i++) {
          if (declared_func.args[i].second.indirect) {
            int j = i + (declared_func.ret_info.indirect ? 1 : 0);
            fn->addParamAttr(
                j, llvm::Attribute::getWithByValType(
                       TheContext, declared_func.args[i].second.abi_type));
            fn->addParamAttr(j, llvm::Attribute::getWithAlignment(
                                    TheContext, llvm::Align(8)));
          }
        }

        if (declared_func.ret_info.indirect) {
          fn->addParamAttr(0, llvm::Attribute::getWithStructRetType(
                                  TheContext, declared_func.ret_info.abi_type));
          fn->addParamAttr(
              0, llvm::Attribute::getWithAlignment(TheContext, llvm::Align(8)));
        }

        gen->m_funcs.push_back(
            {declared_func.name, declared_func.args, declared_func.ret_info,
             declared_func.in_line, fn, declared_func.llvm_functype,
             declared_func.code_branch, declared_func.source_code,
             declared_func.no_discard});
      }

      for (const auto &declared_func : generator.declared_funcs) {
        if (gen->declared_funcs.contains(declared_func.first)) continue;
        gen->declared_funcs.insert(declared_func);
      }

      for (const auto &fnc_custom_ret : generator.m_fnc_custom_ret) {
        if (gen->m_fnc_custom_ret.contains(fnc_custom_ret.first)) continue;
        gen->m_fnc_custom_ret.insert(fnc_custom_ret);
      }

      for (const auto &struct_template : generator.m_struct_templates) {
        if (gen->m_struct_templates.contains(struct_template.first)) continue;
        gen->m_struct_templates.insert(struct_template);
      }

      for (const auto &struct_arg_template : generator.m_struct_arg_templates) {
        if (gen->m_struct_arg_templates.contains(struct_arg_template.first))
          continue;
        gen->m_struct_arg_templates.insert(struct_arg_template);
      }

      for (const auto &field_info : generator.m_struct_field_info) {
        if (gen->m_struct_field_info.contains(field_info.first)) continue;
        gen->m_struct_field_info.insert(field_info);
      }
    }

    void operator()(const NodeStmtLeave &stmt_leave) const {
      gen->Builder.CreateRetVoid();
    }

    void operator()(const NodeStmtListElement &stmt_list_element) const {}

    void operator()(const NodeStmtStruct &stmt_struct) const {
      std::string name = stmt_struct.name.value.value();
      if (gen->m_struct_templates.contains(name)) return;
      if (stmt_struct.generic_types) {
        gen->generic_structs.insert({name, {stmt_struct, {}}});
        return;
      }

      llvm::StructType *the_struct =
          llvm::StructType::getTypeByName(TheContext, name);

      if (!the_struct) the_struct = llvm::StructType::create(TheContext, name);

      gen->m_struct_templates.insert(
          {name,
           StructInfo{name, Type{Type::Kind::Struct, false, true, false, name},
                      the_struct}});
      std::vector<llvm::Type *> parsed_fields;
      std::map<std::string, Type> raw_types;
      std::map<std::string, std::pair<int, llvm::Type *>> args;
      std::map<std::string, StructFieldInfo> field_info;

      int index = 0;
      for (const auto &field : stmt_struct.fields) {
        auto llvm_field_type =
            map_type_to_llvm(field.second, gen, field.second.is_ref).type;
        if (!llvm_field_type) {
          std::cerr << "Error: type for field " << field.first
                    << " is nullptr!\n";
          continue;
        }

        parsed_fields.push_back(llvm_field_type);
        raw_types.insert({field.first, field.second});
        args.insert({field.first, {index, llvm_field_type}});

        TypeMapping tym =
            map_type_to_llvm(field.second, gen, field.second.is_ref);
        while (true) {
          if (!tym.type->isPointerTy()) break;
          tym = map_type_to_llvm(tym.base_meta_type, gen, field.second.is_ref);
        }
        bool field_is_struct = tym.type->isStructTy();

        field_info.insert(
            {field.first,
             StructFieldInfo{
                 index, field.second, llvm_field_type, field_is_struct,
                 field_is_struct ? tym.type->getStructName().str() : ""}});
        index++;
      }

      the_struct->setBody(parsed_fields);
      gen->m_struct_templates.at(name) = StructInfo{
          name, Type{Type::Kind::Struct, false, true, false, name}, the_struct};
      gen->m_struct_arg_templates.insert({name, args});
      gen->m_struct_field_info.insert({name, field_info});
    }

    void operator()(NodeStmtImpl &stmt_impl) const {
      m_mod.push_back(stmt_impl.struct_name.value.value());

      for (auto &stmt : stmt_impl.funcs) {
        if (stmt_impl.traits.contains("Generic")) {
          std::vector<std::string> generic_names =
              gen->generic_structs.at(stmt_impl.struct_name.value.value())
                  .first.generic_names;
          stmt.generic = true;
          stmt.generic_names = generic_names;
        }

        NodeStmt encapsuled_stmt = NodeStmt{.var = stmt};
        gen->gen_stmt(encapsuled_stmt);
      }

      m_mod.pop_back();
    }

    void operator()(const NodeStmtDefine &stmt_def) const {
      if (m_preprocessor_bool.contains(stmt_def.name.value.value())) {
        add_warning("Preprocessor '" + stmt_def.name.value.value() +
                        "'  already defined",
                    stmt_def.line);
        return;
      }

      m_preprocessor_bool.insert({stmt_def.name.value.value(), PreprocessorType::UserDefined});
      if (!stmt_def.value.empty()) {
        m_preprocessor.insert({stmt_def.name.value.value(), {stmt_def.value, PreprocessorType::UserDefined}});
      }
    }
    void operator()(const NodeStmtUndef &stmt_undef) const {
      if (!m_preprocessor_bool.contains(stmt_undef.name.value.value())) {
        add_error("Inexistent preprocessor", stmt_undef.line);
        return;
      }

      m_preprocessor_bool.erase(stmt_undef.name.value.value());
    }

    void operator()(const NodeStmtPreprocessorCond &stmt_if) const {
      if (m_preprocessor_bool.contains(stmt_if.condition.value.value())) {
        for (auto stmt : stmt_if.then_branch) {
          gen->gen_stmt(stmt);
        }
        return;
      }

      int elif_index = 0;
      for (const auto &elif : stmt_if.elif_conditions) {
        if (m_preprocessor_bool.contains(elif.value.value())) {
          for (auto stmt : stmt_if.elif_branches[elif_index]) {
            gen->gen_stmt(stmt);
          }
          return;
        }
        ++elif_index;
      }

      for (auto stmt : stmt_if.else_branch) {
        gen->gen_stmt(stmt);
      }
    }

    void operator()(const NodeStmtPreError &stmt_error) const {
      add_error(stmt_error.err_msg, stmt_error.line);
    }
    void operator()(const NodeStmtPreWarning &stmt_warning) const {
      add_warning(stmt_warning.warn_msg, stmt_warning.line);
    }

    void operator()(const NodeStmtPrint &stmt_print) const {
      const std::string &fn = "print$MODstd";
      std::vector<llvm::Value *> values;

      values.push_back(
          gen->gen_expr(NodeExpr(NodeExprStrLit{.str_lit = stmt_print.fmt,
                                                .line = stmt_print.line}),
                        false));
      for (const auto &arg_val : stmt_print.args) {
        values.push_back(gen->gen_expr(arg_val, false));
      }

      llvm::Function *func = gen->ModModule->getFunction(fn);
      if (!func) {
        std::vector<llvm::Type *> param_types = {
            llvm::PointerType::getUnqual(llvm::Type::getInt8Ty(TheContext))};

        llvm::FunctionType *func_type = llvm::FunctionType::get(
            llvm::Type::getVoidTy(TheContext), param_types, true);

        func =
            llvm::Function::Create(func_type, llvm::Function::ExternalLinkage,
                                   fn, gen->ModModule.get());
      }
      llvm::Value *call = gen->Builder.CreateCall(func, values);
    }

    void operator()(const NodeStmtLabel &stmt_label) const {
      if (gen->current_mode != Mode::Function) {
        add_error("'label' instruction must be inside of a function",
                  stmt_label.line);
        return;
      }

      llvm::Function *function = gen->Builder.GetInsertBlock()->getParent();
      llvm::BasicBlock *block;
      auto it = gen->m_declared_blocks.find(stmt_label.ident.value.value());
      if (it == gen->m_declared_blocks.end()) {
        block = llvm::BasicBlock::Create(
            TheContext, stmt_label.ident.value.value(), function);
        gen->m_declared_blocks[stmt_label.ident.value.value()] = block;
      } else {
        block = it->second;
      }

      llvm::BasicBlock *prev_block = gen->Builder.GetInsertBlock();
      if (!prev_block->getTerminator()) {
        gen->Builder.CreateBr(block);
      }

      gen->Builder.SetInsertPoint(block);
    }

    void operator()(const NodeStmtGoto &stmt_goto) const {
      if (gen->current_mode != Mode::Function) {
        add_error("'goto' instruction must be inside of a function",
                  stmt_goto.line);
        return;
      }

      if (!gen->m_declared_blocks.contains(stmt_goto.ident.value.value())) {
        llvm::Function *function = gen->Builder.GetInsertBlock()->getParent();
        llvm::BasicBlock *block = llvm::BasicBlock::Create(
            TheContext, stmt_goto.ident.value.value(), function);
        gen->m_declared_blocks.insert({stmt_goto.ident.value.value(), block});
      }

      gen->Builder.CreateBr(
          gen->m_declared_blocks.at(stmt_goto.ident.value.value()));
    }

    void operator()(const NodeStmtScope &stmt_scope) {
      static int label_counter = 0;
      int current = ++label_counter;

      llvm::Function *function = gen->Builder.GetInsertBlock()->getParent();

      llvm::BasicBlock *scope = llvm::BasicBlock::Create(
          TheContext, "scope_" + std::to_string(current) + "_start", function);
      gen->stmt_orde.push({scope, {nullptr, nullptr}});

      gen->Builder.CreateBr(scope);

      gen->Builder.SetInsertPoint(scope);

      size_t var_n = gen->m_vars.size();
      for (auto stmt : stmt_scope.code_branch) {
        gen->gen_stmt(stmt);
      }

      clean_after_scope(gen, var_n, stmt_scope.line);

      gen->stmt_orde.pop();
    }

    void operator()(const NodeStmtNmem &stmt_nmem) const {
      const std::string &name = stmt_nmem.ident.value.value();

      if (!gen->m_vars.contains(name)) {
        add_error("Variable not existent\n", stmt_nmem.line);
        return;
      }

      gen->m_vars.at(name).destroy_after_scoup = false;
    }

    void operator()(const NodeStmtSynonym &stmt_syn) const {
      // The job resides in the parser
    }

    void operator()(const NodeStmtEnum &stmt_enum) const {
      if (gen->m_enums.contains(stmt_enum.ident.value.value())) {
        add_error("ENUM already exists", stmt_enum.line);
        return;
      }

      gen->m_enums.insert({stmt_enum.ident.value.value(), stmt_enum.values});
    }
  };

  StmtVisitor visitor{.gen = this,
                      .avoid_code_generation = avoid_code_generation};
  std::visit(visitor, stmt.var);
}

void Generator::gen_prog(bool avoid_code_generation) {
#ifdef __linux__
  ModModule->setTargetTriple("x86_64-pc-linux-gnu");
#endif
  llvm::InitializeNativeTarget();
  llvm::InitializeNativeTargetAsmPrinter();
  llvm::InitializeNativeTargetAsmParser();

  std::string target_triple = llvm::sys::getDefaultTargetTriple();

  ModModule->setTargetTriple(target_triple);

  std::string error;
  const llvm::Target *target =
    llvm::TargetRegistry::lookupTarget(target_triple, error);

  if (!target) {
    throw std::runtime_error(error);
  }

  llvm::TargetOptions options;

  std::unique_ptr<llvm::TargetMachine> target_machine(
    target->createTargetMachine(
      target_triple,
      "generic",
      "",
      options,
      llvm::Reloc::PIC_
    )
  );

  ModModule->setDataLayout(target_machine->createDataLayout());

  declared_funcs.clear();
  bool new_init_block = false;

  llvm::BasicBlock *generic_section =
      llvm::BasicBlock::Create(TheContext, "__ys_generic_section_block__");
  current_generic_section_block = generic_section;

  if (!global_init_block_existence &&
      !m_preprocessor_bool.contains("__YASOS_HEADER__")) {
    NodeStmt stmt_global_init =
        NodeStmt{.var = NodeStmtDefFunc{
                     .name = Token{.type = TokenType::ident,
                                   .value = std::make_optional<std::string>(
                                       "__yshidden_global_init_block__"),
                                   .line = -1},
                     .args = {},
                     .return_type = Type{Type::Kind::None, false, false, false,
                                         "", nullptr},
                     .is_defined = true,
                     .code_branch = {},
                     .is_pub = false,
                     .is_extern = false,
                     .absolute_type_name_args = {},
                     .is_vargs = false,
                     .ret_var = {.line = -1},
                     .flags = {},
                     .line = -1,
                 }};

    gen_stmt(stmt_global_init, avoid_code_generation);
    new_init_block = true;
    global_init_block_existence = true;
  }

  for (NodeStmt &stmt : m_prog.stmts) {
    gen_stmt(stmt, avoid_code_generation);
  }

  if (new_init_block && !m_preprocessor_bool.contains("__YASOS_HEADER__")) {
    // auto saved_ip = Builder.saveIP();
    Builder.SetInsertPoint(global_init_block);
    Builder.CreateRetVoid();
    // Builder.restoreIP(saved_ip);
  }
}
