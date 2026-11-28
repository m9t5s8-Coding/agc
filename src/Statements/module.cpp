#include "Statements/module.hpp"

#include "Lexer.hpp"
#include "Library.hpp"
#include "Parser.hpp"
#include "Statements/Utils.hpp"
#include "Token.hpp"
#include "error_msg.hpp"
#include "macro.hpp"

#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace ag {
namespace {

struct ModuleFile {
  std::filesystem::path    path;
  std::vector<std::string> link_arguments;
};

std::string
qualify_module_path(const Parser& parser, std::string_view path) {
  const std::string& scope = parser.current_module_path();
  if (scope.empty() || path == scope)
    return std::string(path);

  if (path.size() > scope.size() &&
      path.compare(0, scope.size(), scope) == 0 &&
      path.compare(scope.size(), 2, "::") == 0)
    return std::string(path);

  return scope + "::" + std::string(path);
}

std::string
module_package_name(const std::string& relative_path) {
  const auto separator = relative_path.find('/');
  return separator == std::string::npos
             ? std::string{}
             : relative_path.substr(0, separator);
}

std::string
module_inside_package(const std::string& relative_path) {
  const auto separator = relative_path.find('/');
  if (separator == std::string::npos)
    return relative_path;
  return relative_path.substr(separator + 1);
}

std::string
module_lookup_key(const std::string& inside_path) {
  const std::string extension = ".ag";
  if (inside_path.size() > extension.size() &&
      inside_path.compare(inside_path.size() - extension.size(), extension.size(), extension) == 0)
    return inside_path.substr(0, inside_path.size() - extension.size());
  return inside_path;
}

std::filesystem::path
manifest_module_path(const LibraryManifest& manifest,
                     const std::string&     inside_path) {
  const auto key = module_lookup_key(inside_path);
  auto       it  = manifest.module_paths.find(key);
  if (it == manifest.module_paths.end())
    it = manifest.module_paths.find(inside_path);
  if (it == manifest.module_paths.end())
    return inside_path;

  std::filesystem::path path(it->second);
  if (path.extension() != ".ag")
    path.replace_extension(".ag");
  return path;
}

std::optional<ModuleFile>
find_module_file(const Parser& parser, const std::string& relative_path) {
  const std::filesystem::path filename(relative_path);
  const std::filesystem::path current_file(parser.get_filename());

  std::vector<std::filesystem::path> roots;
  roots.push_back(current_file.parent_path());
  for (const auto& include_path : parser.include_paths())
    roots.emplace_back(include_path);
  roots.emplace_back(); // bare path relative to the current directory

  const std::string package = module_package_name(relative_path);
  const std::string inside  = module_inside_package(relative_path);
  std::error_code   error;

  for (const auto& root : roots) {
    if (!package.empty()) {
      for (const auto& package_directory : package_directories(root, package)) {
        const auto manifest = read_library_manifest(package_directory / "agc.mod");
        auto       effective = manifest ? manifest_module_path(*manifest, inside)
                                        : std::filesystem::path(inside);
        if (manifest && !manifest->source_root.empty() && manifest->source_root != ".")
          effective = manifest->source_root / effective;

        const auto candidate = package_directory / effective;
        if (std::filesystem::is_regular_file(candidate, error) && !error) {
          ModuleFile result;
          result.path = candidate;
          if (manifest)
            result.link_arguments = manifest->link_arguments;
          return result;
        }
        error.clear();
      }
    }

    const auto legacy = root.empty() ? filename : root / filename;
    if (std::filesystem::is_regular_file(legacy, error) && !error)
      return ModuleFile{legacy, {}};
    error.clear();
  }
  return std::nullopt;
}
} // namespace

ModuleStatement::~ModuleStatement() = default;

AG_scope<Statements>
ModuleStatement::ParseModule(Parser& parser) {
  const Token module_token = parser.current_token();
  parser.advance(); // `mod`
  parser.take_pending_public(); // module visibility is not enforced yet

  auto module_stmt        = AG_cscope<ModuleStatement>();
  module_stmt->m_location = {module_token.line, module_token.column};

  std::vector<std::string> components;
  std::string              name;
  AG_EXPECT_GET_ID_OR_RETURN(
      parser, error::ExpectedModuleName, name, nullptr, TokenName::AG_IDENTIFIER);
  components.push_back(name);

  std::string requested_path = name;
  while (parser.match(TokenName::AG_DOUBLE_COLON)) {
    if (!parser.check(TokenName::AG_IDENTIFIER)) {
      print_error(parser.is_at_end() ? error::UnexpectedEndOfFile : error::ExpectedModuleName,
                  parser);
      return nullptr;
    }
    name = parser.current_token().value;
    parser.advance();
    components.push_back(name);
    requested_path += "::";
    requested_path += name;
  }

  // `mod ag::String;` is a file part of the `ag` namespace: it loads
  // `ag/String.ag`, but declarations inside it are named `ag::Foo`, not
  // `ag::String::Foo`.  Inline `mod ag::String { ... }` keeps the normal
  // nested-module meaning.
  const bool  is_inline_module = parser.check(TokenName::AG_LEFT_BRACE);
  std::string module_file_name;
  if (components.size() > 1 && !is_inline_module) {
    std::string parent_path;
    for (size_t i = 0; i + 1 < components.size(); ++i) {
      if (!parent_path.empty())
        parent_path += "::";
      parent_path += components[i];
    }

    module_stmt->m_path = qualify_module_path(parser, parent_path);

    for (size_t i = 0; i < components.size(); ++i) {
      if (i != 0)
        module_file_name += "/";
      module_file_name += components[i];
    }
    module_file_name += ".ag";

    get_module_table().add_module_part(qualify_module_path(parser, requested_path),
                                       module_stmt->m_path);
  } else {
    if (components.size() > 1)
      module_stmt->m_path = qualify_module_path(parser, requested_path);
    else
      module_stmt->m_path = parser.qualify_name(requested_path);
    module_file_name = name + ".ag";
  }

  get_module_table().declare_module(module_stmt->m_path);

  if (parser.match(TokenName::AG_SEMICOLON)) {
    const auto module_file = find_module_file(parser, module_file_name);
    if (!module_file) {
      print_error("\"Could not open module file\"", parser, module_stmt->m_location);
      return nullptr;
    }
    parser.add_library_link_arguments(module_file->link_arguments);

    // The same module file can legitimately be named by several importers.
    // Parse it only once; later `mod` statements become empty.
    std::error_code    canonical_error;
    std::string        module_key = std::filesystem::weakly_canonical(module_file->path,
                                                              canonical_error)
                                        .string();
    if (canonical_error)
      module_key = module_file->path.string();

    if (get_module_table().is_module_file_loaded(module_key))
      return module_stmt;
    get_module_table().mark_module_file_loaded(std::move(module_key));

    std::ifstream file(module_file->path, std::ios::binary);
    if (!file.is_open()) {
      print_error("\"Could not open module file\"", parser, module_stmt->m_location);
      return nullptr;
    }

    std::stringstream source;
    source << file.rdbuf();
    module_stmt->m_source = source.str();

    module_stmt->m_lexer = std::make_unique<Lexer>();
    module_stmt->m_lexer->set_source_code(module_stmt->m_source);
    module_stmt->m_lexer->set_filename(module_file->path.string());
    module_stmt->m_lexer->tokenize();

    parser.parse_module_tokens(*module_stmt->m_lexer,
                               module_stmt->m_path,
                               module_stmt->m_statements);
    return module_stmt;
  }

  AG_EXPECT_OR_RETURN(parser, TokenName::AG_LEFT_BRACE, error::ExpectedLeftBrace, nullptr);

  parser.push_module_path(module_stmt->m_path);

  while (!parser.check(TokenName::AG_RIGHT_BRACE)) {
    if (parser.is_at_end()) {
      parser.pop_module_path();
      print_error(error::UnexpectedEndOfFile, parser);
      return nullptr;
    }

    const size_t position_before_statement = parser.get_current_position();
    auto         statement                 = parser.parse_statement();
    if (!statement) {
      parser.pop_module_path();
      return nullptr;
    }

    module_stmt->m_statements.emplace_back(std::move(statement));

    if (parser.get_current_position() == position_before_statement) {
      parser.pop_module_path();
      print_error(error::UnexpectedToken, parser);
      return nullptr;
    }
  }

  parser.pop_module_path();
  parser.advance(); // `}`
  return module_stmt;
}

bool
ModuleStatement::analyze_semantics(Parser& parser) {
  Lexer* previous_lexer = nullptr;
  if (m_lexer)
    previous_lexer = parser.swap_lexer(m_lexer.get());

  parser.push_module_path(m_path);

  bool valid = true;
  for (const auto& statement : m_statements) {
    if (!statement->analyze_semantics(parser)) {
      valid = false;
      break;
    }
  }

  parser.pop_module_path();
  if (m_lexer)
    parser.swap_lexer(previous_lexer);

  return valid;
}

void
ModuleStatement::generate_ir(LabelCounters& counter,
                             Parser&        parser) {
  Lexer* previous_lexer = nullptr;
  if (m_lexer)
    previous_lexer = parser.swap_lexer(m_lexer.get());

  parser.push_module_path(m_path);
  for (const auto& statement : m_statements)
    statement->generate_ir(counter, parser);
  parser.pop_module_path();

  if (m_lexer)
    parser.swap_lexer(previous_lexer);
}
} // namespace ag
