/*
 * yasos - a compiler for yasos language
 * Copyright (c) 2025-2026 DameChocolateYa
 * Licensed under the BSD 3-Clause License.
 * See LICENSE file in the project root for full license text.
*/

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <variant>
#include <vector>

#include "lexer.hh"

struct Type {
  enum class Kind {
    Int,
    I64,
    Float, // This should be double but whatever, we can change it later if we want to
    Boolean,
    Str,
    Char,
    None,
    List,
    Struct,
    Var,
    Any,
    Ptr,
    NoArg,
    NxtUndefNum,
    UserDefined,
    Generic // compilator will replace it when it finds its right definition
  };

  Kind kind;
  bool is_ref = false; // if type has & before type ident
  bool is_owner = false;
  bool is_borrowed = false;
  std::string user_type = "";

  std::shared_ptr<Type> pointee = nullptr;
  std::vector<Type> template_types;
};

enum Trait {
  Generic,
  Undefined
};

struct NodeExpr;
using NodeExprPtr = std::shared_ptr<NodeExpr>;

enum class IntType {
  I32,
  I64,
  Boolean // This is a little weird but it is easier to handle it as an int type
};
struct NodeExprIntLit {
  Token int_lit;
  IntType type; // i32, i64 or boolean
  int line;
};

struct NodeExprIdent {
  Token ident;
  int line;
};

struct NodeExprStrLit {
  Token str_lit;
  int line;
};

struct NodeExprCharLit {
  Token char_lit;
  int line;
};

struct NodeExprFloatLit {
  Token float_lit;
  int line;
};

struct NodeExprNone {
  int line;
};

struct NodeExprNullptr {
  int line;
};

struct NodeExprNoArg {
  Token no_arg;
  int line;
};

struct NodeExprBinary {
  NodeExprPtr lhs;
  Token op_token;
  NodeExprPtr rhs;
  int line;
};

struct NodeExprBinaryAssign {
  Token left_token;
  Token op_token;
  NodeExprPtr right_expr;
  int line;
};

struct NodeExprUnary {
  Token op;
  std::shared_ptr<NodeExpr> expr;
  int line;
};

struct NodeExprUnaryIncDec {
  Token ident;
  Token op_token;
  int line;
};

struct NodeExprCall {
  Token name;
  std::vector<NodeExprPtr> args;
  int line;
};

struct NodeExprCR {
  Token token;
  int line;
};

struct CustomFuncArgs {
  std::string name;
  Type arg_type;
  bool is_ref = false;
  bool is_borrowed = false;
  int line = 0;
};

struct NodeExprBoolValue {
  int value;
  int line;
};

struct NodeExprProperty {
  std::shared_ptr<NodeExpr> base;
  Token base_tok;
  Token property;
  std::vector<std::string> path;

  int is_func = false;
  std::vector<NodeExprPtr> args; // optional

  int line;
};

struct NodeExprGetPtr {
  Token ident;

  int line;
};

struct NodeExprDeref {
  NodeExprPtr expr;
  int line;
};

struct NodeExprList {
  std::vector<NodeExpr> elements;

  int line;
};

struct NodeExprListElement {
  NodeExprPtr list_expr;
  NodeExprPtr index;
  int line;
};

struct NodeExprInlineStructDecl {
  Token struct_type_tok;
  std::vector<NodeExprPtr> members;
  int line;
};

struct NodeExprStruct {
  Token template_name;
  std::vector<NodeExprPtr> fields;
  int line;
};

struct NodeExprNew {
  std::string func_name;
  std::vector<std::shared_ptr<NodeExpr>> args;
  std::string struct_name;
  int line;
};

struct NodeExprIsDef {
  Token name;
  int line;
};

struct NodeExprIsNotDef {
  Token name;
  int line;
};

struct NodeExprSizeOf {
  Type type;
  int line;
};

struct NodeExprCast {
  NodeExprPtr expr;
  Type target_type;
  int line;
};

struct NodeExprFact {
  NodeExprPtr expr;
  int line;
};

struct NodeExprAbs {
  NodeExprPtr expr;
  int line;
};

struct NodeExpr {
  std::variant<NodeExprIntLit, NodeExprIdent, NodeExprStrLit, NodeExprCharLit,
    NodeExprFloatLit, NodeExprCall, NodeExprBinary, NodeExprBinaryAssign,
    NodeExprUnary, NodeExprUnaryIncDec, NodeExprInlineStructDecl, NodeExprNoArg, NodeExprNone,
    NodeExprNullptr, NodeExprCR, NodeExprBoolValue, NodeExprProperty,
    NodeExprGetPtr, NodeExprDeref, NodeExprList, NodeExprListElement,
    NodeExprStruct, NodeExprNew, NodeExprIsDef, NodeExprIsNotDef,
    NodeExprSizeOf, NodeExprCast, NodeExprFact, NodeExprAbs>
      var;

  NodeExpr() = default;
  NodeExpr(std::nullptr_t)
    : var(NodeExprNullptr{}) {}
  virtual ~NodeExpr() = default;

  template <typename T> NodeExpr(T val) : var(std::move(val)) {}

  int line;
};

struct NodeExit {
  NodeExpr expr;
  int line;
};

struct NodeStmtAsmUserWrite {
  std::vector<std::string> format_instructions;
  std::vector<std::vector<NodeExpr>> exprs;
  int line;
};

struct NodeStmtAssign {
  NodeExpr target;
  Token op_tok;
  NodeExpr value;
  int line;
};

struct NodeStmtVar {
  Token ident;
  Type type = Type{Type::Kind::None};
  NodeExpr expr;
  bool has_initial_value = true;
  bool is_mutable = true;
  bool is_inline = false;
  int line;
};

struct NodeStmtVarRe {
  Token ident;
  Type type;
  NodeExpr expr;
  int line;
};

struct NodeStmtCall {
  Token name;
  std::vector<NodeExprPtr> args;
  int line;
};

struct NodeStmtUse {
  Token mod_name;
  std::vector<std::string> to_import;
  int line;
};

struct NodeStmtImport {
  Token mod_name;
  std::vector<std::string> to_import;
  int line;
};

struct NodeStmtDeclmod {
  Token module_name;
  int line;
};

struct NodeStmtEndmod {
  int line;
};

struct NodeStmtUmod {
  Token module_name;
  int line;
};

struct NodeStmtUbeepmod {
  Token module_name;
  int line;
};

struct NodeStmtMkpub {
  std::vector<Token> functions;
  int line;
};

struct NodeStmt;

struct NodeStmtIf {
  NodeExpr condition;
  std::vector<NodeStmt> then_branch;
  std::vector<NodeExpr> elif_conditions;
  std::vector<std::vector<NodeStmt>> elif_branches;
  std::vector<NodeStmt> else_branch;
  int line;
};

struct NodeStmtWhile {
  NodeExpr condition;
  std::vector<NodeStmt> then_branch;
  std::vector<NodeStmt> bfw; // before while
  std::vector<NodeStmt> afi; // after iteration
  int line;
};

struct NodeStmtLoop {
  std::vector<NodeStmt> then_branch;
  int line;
};

struct NodeStmtFor {
  std::vector<NodeStmt> init;
  NodeExpr condition;
  std::vector<NodeStmt> update;
  std::vector<NodeStmt> code_branch;
  int line;
};

struct NodeStmtForeach {
  Token ident;
  Type type;
  NodeExpr value;
  std::vector<NodeStmt> code_branch;
  int line;
};

struct NodeStmtDefFunc {
  Token name;
  std::vector<CustomFuncArgs> args;
  Type return_type;
  bool is_defined;
  std::vector<NodeStmt> code_branch;
  std::string source_code; // for generics
  bool is_pub = false;
  bool is_extern = false;
  std::vector<std::string> absolute_type_name_args;
  bool is_vargs;
  NodeStmtVar ret_var; // Optional...
  std::vector<std::string> flags;
  bool generic = false;
  std::vector<std::string> generic_names;
  std::vector<std::string> impls; // For generation.cc
  int line;
};

struct NodeStmtEndfn {
  // We dont need anything here...
  int line;
};

struct NodeStmtRet { // Return a value
  NodeExpr value;
  int line;
};

struct NodeStmtUnload {
  std::vector<Token> vars;
  int line;
};

struct NodeStmtStop {
  // We dont need anything here...
  int line;
};

struct NodeStmtContinue {
  // We dont need anything here...
  int line;
};

struct NodeStmtProperty {
  Token ident;
  NodeExpr expr;
  int line;
};

struct NodeStmtLlibrary {
  Token name;
  int line;
};
struct NodeStmtLibpath {
  Token path;
  int line;
};

struct NodeStmtSetPtr {
  Token ident;
  NodeExpr expr;

  int line;
};

struct NodeStmtGlobl {
  Token ident;
  int line;
};

struct NodeStmtHeader {
  int line;
};

struct NodeStmtUhead {
  Token mod_name;
  std::vector<std::string> to_import;
  int line;
};

struct NodeStmtLeave {
  int line;
};

struct NodeStmtListElement {
  Token list_name;
  NodeExpr index;
  NodeExpr expr;
  int line;
};

struct NodeStmtStruct {
  Token name;
  std::vector<std::pair<std::string, Type>> fields;
  bool generic_types = false;
  std::vector<std::string> generic_names;
  std::string source_code;
  int line;
};

struct NodeStmtImpl {
  Token struct_name;
  std::vector<NodeStmtDefFunc> funcs; // this will be a little weird to program
  std::unordered_map<std::string, Trait> traits;
  std::vector<std::string> generic_names;
  int line;
};

enum DefineType {
  Cond,
  Value,
  Func,
};

struct NodeStmtDefine {
  Token name;
  std::vector<Token> value;
  int line;
};

struct NodeStmtUndef {
  Token name;
  int line;
};

struct NodeStmtPreprocessorCond {
  Token condition;
  std::vector<NodeStmt> then_branch;
  std::vector<Token> elif_conditions;
  std::vector<std::vector<NodeStmt>> elif_branches;
  std::vector<NodeStmt> else_branch;
  int line;
};

struct NodeStmtPreError {
  std::string err_msg;
  int line;
};
struct NodeStmtPreWarning {
  std::string warn_msg;
  int line;
};

struct NodeStmtPrint {
  Token fmt;
  std::vector<NodeExpr> args;
  int line;
};

struct NodeStmtLabel {
  Token ident;
  int line;
};
struct NodeStmtGoto {
  Token ident;
  int line;
};

struct NodeStmtScope {
  std::vector<NodeStmt> code_branch;
  int line;
};

struct NodeStmtNmem {
  Token ident;
  int line;
};

struct NodeStmtSynonym {
  Token ident;
  std::vector<Token> meaning;
  int line;
};

struct NodeStmtEnum {
  Token ident;
  std::map<std::string, int> values;
  int line;
};

struct NodeStmt {
  std::variant<NodeStmtAsmUserWrite, NodeStmtAssign, NodeStmtVar, NodeStmtVarRe,
    NodeStmtCall, NodeStmtImport, NodeStmtUse, NodeStmtIf, NodeStmtWhile,
    NodeStmtLoop, NodeStmtFor, NodeStmtForeach, NodeStmtDefFunc, NodeStmtEndfn, NodeStmtRet,
    NodeStmtMkpub, NodeStmtUnload, NodeStmtStop, NodeStmtContinue,
    NodeStmtProperty, NodeStmtDeclmod, NodeStmtEndmod, NodeStmtUmod,
    NodeStmtUbeepmod, NodeStmtLlibrary, NodeStmtLibpath, NodeStmtSetPtr,
    NodeStmtGlobl, NodeStmtHeader, NodeStmtUhead, NodeStmtLeave,
    NodeStmtListElement, NodeStmtStruct, NodeStmtImpl, NodeStmtDefine, NodeStmtUndef,
    NodeStmtPreprocessorCond, NodeStmtPreError, NodeStmtPreWarning,
    NodeStmtPrint, NodeStmtLabel, NodeStmtGoto, NodeStmtScope, NodeStmtNmem, NodeStmtSynonym, NodeStmtEnum>
      var;
  int line;
};

struct NodeProg {
  std::vector<NodeStmt> stmts;
  NodeExpr expr;
};

class Parser {
private:
  [[nodiscard]] inline std::optional<Token> peek(int offset = 0) const {
    if (m_index + offset >= m_tokens.size()) {
      return {};
    } else {
      return m_tokens.at(m_index + offset);
    }
  }

  Token consume() {
    if (m_index >= m_tokens.size()) {
      std::cerr << "TRIED TO CONSUME TOKEN OUT OF BOUNDS\n";
      exit(EXIT_FAILURE);
    }
    return m_tokens.at(m_index++);
  }

  size_t m_index = 0;
  std::vector<Token> m_tokens;

  std::unordered_map<std::string, std::vector<Token>> m_syn;

public:
  inline explicit Parser(std::vector<Token> tokens) : m_tokens(std::move(tokens)), m_syn({}) {}
  inline std::string parse_value_as_str(Token tok) {
    if (tok.type == TokenType::str_lit) {
      return '"' + tok.value.value() + '"';
    }

    return tok.value.value();
  }

  Type parse_type(bool consume = true);
  std::string get_next_type_as_str();
  Trait parse_trait();
  std::string parse_mangled_chain();
  std::optional<NodeExpr> parse_property_chain(std::optional<NodeExpr> base_expr = std::nullopt, Token base = Token{.value = "(NULL)"});
  std::optional<NodeExpr> parse_primary_expr();
  std::optional<NodeExpr> parse_expr(int min_precedence = 0);
  std::optional<NodeStmt> parse_stmt();
  std::optional<NodeProg> parse_prog(bool parse_only_one_expr = false);
};
