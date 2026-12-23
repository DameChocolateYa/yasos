/*
 * yasos - a compiler for yasos language
 * Copyright (c) 2025-2026 DameChocolateYa
 * Licensed under the BSD 3-Clause License.
 * See LICENSE file in the project root for full license text.
*/

#include "lexer.hh"
#include "error.hh"

std::vector<Token> Lexer::tokenize() {
  std::vector<Token> tokens{};

  std::string buf = "";
  int local_lines = 1;
  int tokens_in_current_line = 0;

  while (peek().has_value()) {
    if (std::isalpha(peek().value()) || peek().value() == '_' ||
        peek().value() == '$') {
      buf.push_back(consume());
      while (peek().has_value() &&
             (std::isalnum(peek().value()) || peek().value() == '_')) {
        buf.push_back(consume());
      }

      if (buf == "var") {
        tokens.push_back({.type = TokenType::var, .value = "let", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "cnst" || buf == "const" || buf == "let") {
        if (buf == "cnst" || buf == "const") {
          add_warning("'const/cnst' is allowed, but obsolete, use 'let' instead", local_lines, false);
        }
        tokens.push_back({.type = TokenType::cnst, .value = "const", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "str") {
        tokens.push_back({.type = TokenType::str_type, .value = "str", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "char") {
        tokens.push_back({.type = TokenType::char_type, .value = "char", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "int" || buf == "i32") { // i32 is literally int, let the suffer begin with i64, i128...
        tokens.push_back({.type = TokenType::int_type, .value = "i32", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "i64") {
        tokens.push_back({.type = TokenType::i64_type, .value = "i64", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "double") {
        tokens.push_back({.type = TokenType::double_type, .value = "double", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "boolean" || buf == "bool") {
        tokens.push_back({.type = TokenType::boolean_type, .value = "bool", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "any") {
        tokens.push_back({.type = TokenType::any_type, .value = "any", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "ptr") {
        tokens.push_back({.type = TokenType::ptr_type, .value = "ptr", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "add") {
        tokens.push_back({.type = TokenType::plus, .value = "+", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "mul") {
        tokens.push_back({.type = TokenType::star, .value = "*", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "div") {
        tokens.push_back({.type = TokenType::slash, .value = "/", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "adding") {
        tokens.push_back(
            {.type = TokenType::plus_eq, .value = "+=", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "subing") { // substracting
        tokens.push_back(
            {.type = TokenType::minus_eq, .value = "-=", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "muling") { // multiplicating
        tokens.push_back(
            {.type = TokenType::star_eq, .value = "*=", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "diving") { // dividing
        tokens.push_back(
            {.type = TokenType::slash_eq, .value = "/=", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "inc") {
        tokens.push_back(
            {.type = TokenType::plusplus, .value = "++", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "dec") {
        tokens.push_back(
            {.type = TokenType::minusminus, .value = "--", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "if") {
        tokens.push_back({.type = TokenType::_if, .value = "if", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "else") {
        tokens.push_back(
            {.type = TokenType::_else, .value = "else", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "elif") {
        tokens.push_back(
            {.type = TokenType::_elif, .value = "elif", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "and") {
        tokens.push_back({.type = TokenType::_and, .value = "&&", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "or") {
        tokens.push_back({.type = TokenType::_or, .value = "||", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "eq") {
        tokens.push_back(
            {.type = TokenType::eq_eq, .value = "==", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "neq") {
        tokens.push_back(
            {.type = TokenType::bang_eq, .value = "!=", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "gt") {
        tokens.push_back({.type = TokenType::gt, .value = ">", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "gte") {
        tokens.push_back({.type = TokenType::gte, .value = ">=", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "lt") {
        tokens.push_back({.type = TokenType::lt, .value = "<", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "lte") {
        tokens.push_back({.type = TokenType::lte, .value = "<=", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "import") {
        tokens.push_back({.type = TokenType::import, .value = "import", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "use") {
        tokens.push_back({.type = TokenType::use, .value = "uhead", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "none") {
        tokens.push_back({.type = TokenType::none, .value = "none", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "nil") {
        tokens.push_back(
            {.type = TokenType::_nullptr, .value = "nil", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "NoArg" || buf == "noarg") {
        tokens.push_back({.type = TokenType::no_arg, .value = "noarg", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "cr") {
        tokens.push_back({.type = TokenType::cr, .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "fun") {
        tokens.push_back({.type = TokenType::_fnc, .value = "fun", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "endfn") {
        tokens.push_back({.type = TokenType::endfn, .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "ret") {
        tokens.push_back({.type = TokenType::ret, .value = "ret", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "mkpub") {
        tokens.push_back({.type = TokenType::mkpub, .line = local_lines});
        buf.clear();
        continue;
      } /*else if (buf == "get") {
        tokens.push_back({.type = TokenType::get, .line = local_lines});
        buf.clear();
        continue;
      }*/ else if (buf == "while") {
        tokens.push_back({.type = TokenType::_while, .value = "while", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "loop") {
        tokens.push_back({.type = TokenType::_loop, .value = "loop", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "for") {
        tokens.push_back({.type = TokenType::_for, .value = "for", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "foreach") {
        tokens.push_back({.type = TokenType::_foreach, .value = "foreach", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "stop") {
        tokens.push_back({.type = TokenType::_stop, .value = "stop", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "continue") {
        tokens.push_back({.type = TokenType::_continue, .value = "continue", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "true") {
        tokens.push_back({.type = TokenType::_true, .value = "true", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "false") {
        tokens.push_back({.type = TokenType::_false, .value = "false", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "unload") {
        tokens.push_back({.type = TokenType::_unload, .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "declmod") {
        tokens.push_back({.type = TokenType::_declmod, .value = "declmod", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "endmod") {
        tokens.push_back({.type = TokenType::_endmod, .value = "endmod", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "umod") {
        tokens.push_back({.type = TokenType::_umod, .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "ubeepmod") {
        tokens.push_back({.type = TokenType::_ubeepmod, .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "llibrary") {
        tokens.push_back({.type = TokenType::_llibrary, .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "libpath") {
        tokens.push_back({.type = TokenType::_libpath, .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "ref") {
        tokens.push_back({.type = TokenType::ref, .value = "&", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "deref") {
        tokens.push_back({.type = TokenType::deref, .value = "*", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "globl") {
        tokens.push_back({.type = TokenType::_globl, .value = "globl", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "header") {
        tokens.push_back({.type = TokenType::_header, .value = "header", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "uhead") {
        tokens.push_back({.type = TokenType::_uhead, .value = "uhead", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "leave") {
        tokens.push_back({.type = TokenType::_leave, .value = "leave", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "pub") {
        tokens.push_back({.type = TokenType::_pub, .value = "pub", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "extern") {
        tokens.push_back({.type = TokenType::_extern, .value = "extern", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "inline" || buf == "inl") {
        tokens.push_back({.type = TokenType::_inline, .value = "inline", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "list") {
        tokens.push_back({.type = TokenType::_list, .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "struct") {
        tokens.push_back({.type = TokenType::_struct, .value = "struct", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "impl") {
        tokens.push_back({.type = TokenType::_impl, .value = "impl", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "nwstruct") {
        tokens.push_back({.type = TokenType::_nwstruct, .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "aloc") {
        tokens.push_back({.type = TokenType::_new, .value = "aloc", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "goto") {
        tokens.push_back(
            {.type = TokenType::_goto, .value = "goto", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "nmem") {
        tokens.push_back({.type = TokenType::_nmem, .value = "nmem", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "borrow") {
        tokens.push_back({.type = TokenType::_borrow, .value = "borrow", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "in") {
        tokens.push_back({.type = TokenType::_in, .value = "in", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "with") {
        tokens.push_back({.type = TokenType::_with, .value = "with", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "synonym") {
        tokens.push_back({.type = TokenType::_synonym, .value = "synonym", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "block") {
        tokens.push_back({.type = TokenType::_block, .value = "block", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "enum") {
        tokens.push_back({.type = TokenType::_enum, .value = "enum", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "$def") {
        tokens.push_back(
            {.type = TokenType::_def, .value = "$def", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "$undef") {
        tokens.push_back(
            {.type = TokenType::_undef, .value = "$undef", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "$isdef") {
        tokens.push_back(
            {.type = TokenType::_is_def, .value = "$isdef", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "$isndef") {
        tokens.push_back(
            {.type = TokenType::_is_ndef, .value = "$isndef", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "$if") {
        tokens.push_back(
            {.type = TokenType::_pre_if, .value = "$if", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "$elif") {
        tokens.push_back(
            {.type = TokenType::_pre_elif, .value = "$elif", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "$else") {
        tokens.push_back(
            {.type = TokenType::_pre_else, .value = "$else", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "$endif") {
        tokens.push_back(
            {.type = TokenType::_pre_endif, .value = "$endif", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "$err") {
        tokens.push_back(
            {.type = TokenType::_pre_error, .value = "$error", .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "$warn") {
        tokens.push_back({.type = TokenType::_pre_warning,
                          .value = "$warning",
                          .line = local_lines});
        buf.clear();
        continue;
      } else if (buf == "$sizeof") {
        tokens.push_back(
            {.type = TokenType::_size_of, .value = "$sizeof", .line = local_lines});
        buf.clear();
        continue;
      } else {
        tokens.push_back({.type = TokenType::ident, .value = buf, .line = local_lines});
        buf.clear();
      }
      ++tokens_in_current_line;
    } else if (((peek().value() == '-' || peek().value() == '+') &&
                peek(1).has_value() &&
                (std::isdigit(peek(1).value()) || peek(1).value() == '.')) ||
               std::isdigit(peek().value()) ||
               (peek().value() == '.' && peek(1).has_value() &&
                std::isdigit(peek(1).value()))) {
      if (peek().value() == '-' || peek().value() == '+') {
        buf.push_back(consume());
      }

      bool is_float = false;
      if (peek().has_value() && peek().value() == '.') {
        is_float = true;
        buf.push_back(consume());
      }

      while (peek().has_value() && std::isdigit(peek().value())) {
        buf.push_back(consume());
      }

      if (peek().has_value() && peek().value() == '.' && !is_float) {
        is_float = true;
        buf.push_back(consume()); // Consume '.'

        while (peek().has_value() && std::isdigit(peek().value())) {
          buf.push_back(consume());
        }
      } else if (peek().has_value() && peek().value() == '.' && is_float) {
        add_error("'.' found after another one in decimal expression", local_lines);
      }

      tokens.push_back({.type = is_float ? TokenType::float_lit : TokenType::int_lit,
                        .value = buf,
                        .line = local_lines});
      buf.clear();
      ++tokens_in_current_line;
    } else if (peek().value() == '"') {
      consume();
      while (peek().has_value() && peek().value() != '"') {
        buf.push_back(consume());
      }
      if (!peek().has_value() || peek().value() != '"') {
        add_error("Undeterminated string literal");
        exit(EXIT_FAILURE);
      }
      consume();

      tokens.push_back({.type = TokenType::str_lit, .value = buf, .line = local_lines});
      buf.clear();
      ++tokens_in_current_line;
    } else if (peek().value() == '\'') {
      consume();
      int counter = 0; // max 1 - else it is not a true char
      while (peek().has_value() && peek().value() != '\'') {
        buf.push_back(consume());
        ++counter;
      }
      if (!peek().has_value() || peek().value() != '\'') {
        add_error("Undeterminated char literal");
        exit(EXIT_FAILURE);
      }
      consume();

      tokens.push_back(
          {.type = TokenType::char_lit, .value = buf, .line = local_lines});
      buf.clear();
      ++tokens_in_current_line;
    } else if (peek().value() == '(') {
      consume();
      tokens.push_back(
          {.type = TokenType::open_paren, .value = "(", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == ')') {
      consume();
      tokens.push_back(
          {.type = TokenType::close_paren, .value = ")", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == ';') {
      consume();
      tokens.push_back({.type = TokenType::semi, .value = ";", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == ':') {
      consume();
      tokens.push_back({.type = TokenType::dp, .value = ":", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == ',') {
      consume();
      tokens.push_back({.type = TokenType::comma, .value = ",", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '.') {
      consume();
      tokens.push_back({.type = TokenType::dot, .value = ".", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '+' && peek(1).has_value() && peek(1).value() == '+') {
      consume();
      consume();
      tokens.push_back(
          {.type = TokenType::plusplus, .value = "++", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '-' && peek(1).has_value() && peek(1).value() == '-') {
      consume();
      consume();
      tokens.push_back(
          {.type = TokenType::minusminus, .value = "--", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '=' && peek(1).has_value() && peek(1).value() == '=') {
      consume();
      consume();
      tokens.push_back({.type = TokenType::eq_eq, .value = "==", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '!' && peek(1).has_value() && peek(1).value() == '=') {
      consume();
      consume();
      tokens.push_back(
          {.type = TokenType::bang_eq, .value = "!=", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '!') {
      consume();
      tokens.push_back({.type = TokenType::bang, .value = "!", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '<' && peek(1).has_value() && peek(1).value() == '-') {
      consume(); consume();
      tokens.push_back({.type = TokenType::eq, .value = "=", .line = local_lines});
      ++tokens_in_current_line;
    } else if (peek().value() == '+' && peek(1).has_value() && peek(1).value() == '=') {
      consume();
      consume();
      tokens.push_back(
          {.type = TokenType::plus_eq, .value = "+=", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '-' && peek(1).has_value() && peek(1).value() == '=') {
      consume();
      consume();
      tokens.push_back(
          {.type = TokenType::minus_eq, .value = "-=", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '*' && peek(1).has_value() && peek(1).value() == '=') {
      consume();
      consume();
      tokens.push_back(
          {.type = TokenType::star_eq, .value = "*=", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '/' && peek(1).has_value() && peek(1).value() == '=') {
      consume();
      consume();
      tokens.push_back(
          {.type = TokenType::slash_eq, .value = "/=", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '=') {
      consume();
      tokens.push_back({.type = TokenType::eq, .value = "=", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '+') {
      consume();
      tokens.push_back({.type = TokenType::plus, .value = "+", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '-' &&
               (!peek(1).has_value() || peek(1).value() != '#')) {
      consume();
      tokens.push_back({.type = TokenType::minus, .value = "-", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '#' && peek(1).has_value() && peek(1).value() == '-') {
      consume();
      consume();
      while (peek().has_value() && peek().value() != '\n') {
        consume();
      }
      continue;
    } else if (peek().value() == '-' && peek(1).has_value() && peek(1).value() == '#' &&
               peek(2).has_value() && peek(2).value() == '-') {
      while (tokens_in_current_line > 0) {
        tokens.pop_back();
        --tokens_in_current_line;
      }
      consume();
      consume();
      consume();
      while (peek().has_value() && peek().value() != '\n')
        consume();
      continue;
    } else if (peek().value() == '-' && peek(1).has_value() && peek(1).value() == '#') {
      while (tokens_in_current_line > 0) {
        tokens.pop_back();
        --tokens_in_current_line;
      }
      consume();
      consume();
    } else if (peek().value() == '#' && peek(1).has_value() && peek(1).value() == '*') {
      consume();
      consume();
      while (peek().has_value()) {
        if (peek().has_value() && peek().value() == '*' && peek(1).has_value() &&
            peek(1).value() == '#')
          break;
        consume(); // ignore all inside of comment
      }
      if (peek().has_value() && peek().value() == '*' && peek(1).has_value() &&
          peek(1).value() == '#') {
        consume();
        consume(); // consume '*#'
      } else {
        add_error("Expected end of comment", local_lines);
      }
      continue;
    } else if (peek().value() == '*') {
      consume();
      tokens.push_back({.type = TokenType::star, .value = "*", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '&') {
      consume();
      tokens.push_back({.type = TokenType::amp, .value = "&", .line = local_lines});
      ++tokens_in_current_line;
    } else if (peek().value() == '|') {
      consume();
      tokens.push_back({.type = TokenType::pipe, .value = "|", .line = local_lines});
      ++tokens_in_current_line;
    } else if (peek().value() == '/') {
      consume();
      tokens.push_back({.type = TokenType::slash, .value = "/", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '%') {
      consume();
      tokens.push_back({.type = TokenType::percent, .value = "%", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '<' && peek(1).has_value() && peek(1).value() == '=') {
      consume();
      consume();
      tokens.push_back({.type = TokenType::lte, .value = "<=", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '>' && peek(1).has_value() && peek(1).value() == '=') {
      consume();
      consume();
      tokens.push_back({.type = TokenType::gte, .value = ">=", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '<') {
      consume();
      tokens.push_back({.type = TokenType::l_arrow, .value = "<", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '>') {
      consume();
      tokens.push_back({.type = TokenType::r_arrow, .value = ">", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '{') {
      consume();
      tokens.push_back({.type = TokenType::l_key, .value = "{", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '}') {
      consume();
      tokens.push_back({.type = TokenType::r_key, .value = "}", .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '[') {
      consume();
      tokens.push_back({.type = TokenType::l_bracket, .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == ']') {
      consume();
      tokens.push_back({.type = TokenType::r_bracket, .line = local_lines});
      ++tokens_in_current_line;
      continue;
    } else if (peek().value() == '\n') {
      consume();
      ++local_lines;
      tokens_in_current_line = 0;
      continue;
    } else if (std::isspace(peek().value())) {
      consume();
      continue;
    } else {
      add_error("TOKEN ERROR: " + std::to_string(peek().value()), local_lines);
      exit(EXIT_FAILURE);
    }
  }
  m_index = 0;
  return tokens;
}
