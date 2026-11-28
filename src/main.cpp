#include "Lexer.hpp"
#include "Library.hpp"
#include "Parser.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#if defined(AGC_PLATFORM_WINDOWS)
#include <process.h>
#else
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

struct EmitTarget {
  bool        enabled   = false;
  bool        to_stdout = false;
  std::string path;
};

void
print_usage(std::ostream& output) {
  output << "Usage: agc <file> [options]\n"
            "\n"
            "Options:\n"
            "  -o <path>        Build an LLVM executable at <path>\n"
            "  --llvm-ir [path] Write textual LLVM IR (stdout when path is omitted)\n"
            "  -ir [path]       Write textual AGC IR (stdout when path is omitted)\n"
            "  -json [path]     Write JSON result (stdout when path is omitted)\n"
            "  -I <dir>         Add a module search path (repeatable)\n"
            "  -L <dir>         Add a library search path (repeatable)\n"
            "  -l <name>        Link a system library, e.g. -lGL or -lm (repeatable)\n"
            "  --link-arg <arg> Pass one extra argument to the linker\n"
            "  --lib-root <dir> Add a source-library root (repeatable)\n"
            "  --no-system-libs Disable AGC_PATH, user, and system library roots\n"
            "  --parse-only     Parse without semantic analysis or code generation\n"
            "  --install <dir>  Install an AGC package into the user library root\n"
            "  --prefix <dir>   Use <dir> as install prefix for --install\n"
            "  --list-libraries List installed AGC packages\n"
            "  -h, --help       Show this help\n"
            "\n"
            "Legacy forms:\n"
            "  agc <file> -o json <path>   Write JSON result\n"
            "\n"
            "Examples:\n"
            "  agc main.ag -o test\n"
            "  agc main.ag -I lib -o test\n"
            "  agc main.ag --lib-root ./libs -o test\n"
            "  agc --install ./my_library\n"
            "  agc --list-libraries\n"
            "  agc main.ag --llvm-ir test.ll\n"
            "  agc main.ag -ir test.ir\n"
            "  agc main.ag -json test.json\n"
            "  agc gl.ag -I lib -L /usr/lib -l glfw -l GL -o app\n";
}

EmitTarget
parse_emit_target(int&  index,
                  int   argc,
                  char* argv[]) {
  EmitTarget target;
  target.enabled = true;

  if (index < argc && argv[index][0] != '-') {
    target.path = argv[index++];
  } else {
    target.to_stdout = true;
  }

  return target;
}

bool
write_text(const EmitTarget&  target,
           const std::string& text) {
  if (!target.enabled)
    return true;

  if (target.to_stdout) {
    std::cout << text;
    if (!text.empty() && text.back() != '\n')
      std::cout << '\n';
    return true;
  }

  std::ofstream output(target.path, std::ios::binary);
  if (!output.is_open()) {
    std::cerr << "Error: cannot open output file '" << target.path << "'\n";
    return false;
  }

  output << text;
  if (!output) {
    std::cerr << "Error: failed to write output file '" << target.path << "'\n";
    return false;
  }

  return true;
}

int
host_process_id() {
#if defined(AGC_PLATFORM_WINDOWS)
  return static_cast<int>(::_getpid());
#else
  return static_cast<int>(::getpid());
#endif
}

// Invoke clang directly with an argument vector.  This avoids shell quoting
// entirely, so paths and link arguments behave the same on POSIX and Windows.
bool
run_clang(const std::vector<std::string>& arguments) {
#if defined(AGC_PLATFORM_WINDOWS)
  std::vector<const char*> argv;
  argv.reserve(arguments.size() + 1);
  for (const auto& argument : arguments)
    argv.push_back(argument.c_str());
  argv.push_back(nullptr);
  return ::_spawnvp(_P_WAIT, "clang", argv.data()) == 0;
#else
  std::vector<char*> argv;
  argv.reserve(arguments.size() + 1);
  for (const auto& argument : arguments)
    argv.push_back(const_cast<char*>(argument.c_str()));
  argv.push_back(nullptr);

  const pid_t child = ::fork();
  if (child < 0) {
    std::cerr << "Error: cannot start clang: " << std::strerror(errno) << '\n';
    return false;
  }
  if (child == 0) {
    ::execvp("clang", argv.data());
    ::_exit(127);
  }

  int status = 0;
  while (::waitpid(child, &status, 0) < 0) {
    if (errno != EINTR) {
      std::cerr << "Error: cannot wait for clang: " << std::strerror(errno) << '\n';
      return false;
    }
  }
  return WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
}

std::filesystem::path
library_root_for_prefix(const std::filesystem::path& prefix) {
  if (prefix.empty())
    return {};
  return prefix / "share" / "agc" / "modules";
}

int
list_libraries() {
  namespace fs = std::filesystem;

  const auto roots = ag::library_roots(true);
  std::cout << "Library roots:\n";
  if (roots.empty()) {
    std::cout << "  (none)\n";
  } else {
    for (const auto& root : roots)
      std::cout << "  " << root.string() << '\n';
  }

  std::cout << "\nInstalled packages:\n";
  bool found = false;
  for (const auto& root : roots) {
    std::error_code error;
    if (!fs::is_directory(root, error) || error)
      continue;

    for (fs::directory_iterator iterator(root, error), end;
         !error && iterator != end;
         iterator.increment(error)) {
      const auto& entry = *iterator;
      if (!entry.is_directory(error) || error) {
        error.clear();
        continue;
      }

      const auto manifest = ag::read_library_manifest(entry.path() / "agc.mod");
      if (!manifest || manifest->package.empty())
        continue;

      found = true;
      std::cout << "  " << manifest->package;
      if (!manifest->version.empty())
        std::cout << " " << manifest->version;
      if (!manifest->module_namespace.empty())
        std::cout << " (namespace " << manifest->module_namespace << ")";
      std::cout << "  [" << entry.path().string() << "]\n";
    }
  }
  if (!found)
    std::cout << "  (none)\n";

  return EXIT_SUCCESS;
}

int
install_library(const std::filesystem::path& source,
                const std::filesystem::path& prefix) {
  namespace fs = std::filesystem;

  std::error_code error;
  if (!fs::is_directory(source, error) || error) {
    std::cerr << "Error: library source is not a directory: " << source.string() << '\n';
    return EXIT_FAILURE;
  }

  const auto manifest = ag::read_library_manifest(source / "agc.mod");
  if (!manifest) {
    std::cerr << "Error: library directory needs an agc.mod manifest: "
              << source.string() << '\n';
    return EXIT_FAILURE;
  }
  if (manifest->package.empty() || !ag::is_valid_package_name(manifest->package)) {
    std::cerr << "Error: agc.mod has an invalid package name\n";
    return EXIT_FAILURE;
  }

  const auto root   = prefix.empty() ? ag::user_library_root() : library_root_for_prefix(prefix);
  const auto target = root / manifest->package;

  std::error_code source_error;
  std::error_code target_error;
  const auto      canonical_source = fs::weakly_canonical(source, source_error);
  const auto      canonical_target = fs::weakly_canonical(target, target_error);
  if (!source_error && !target_error && canonical_source == canonical_target) {
    std::cerr << "Error: library source and install target are the same directory\n";
    return EXIT_FAILURE;
  }

  if (fs::exists(target, error)) {
    fs::remove_all(target, error);
    if (error) {
      std::cerr << "Error: cannot replace existing package at '" << target.string()
                << "': " << error.message() << '\n';
      return EXIT_FAILURE;
    }
  }
  error.clear();

  fs::create_directories(root, error);
  if (error) {
    std::cerr << "Error: cannot create library root '" << root.string()
              << "': " << error.message() << '\n';
    return EXIT_FAILURE;
  }

  fs::copy(source, target, fs::copy_options::recursive, error);
  if (error) {
    std::cerr << "Error: cannot install library to '" << target.string()
              << "': " << error.message() << '\n';
    return EXIT_FAILURE;
  }

  std::cout << "Installed " << manifest->package;
  if (!manifest->version.empty())
    std::cout << " " << manifest->version;
  std::cout << " to " << target.string() << '\n';
  return EXIT_SUCCESS;
}

int
run_library_tool(int   argc,
                 char* argv[]) {
  namespace fs = std::filesystem;

  fs::path source;
  fs::path prefix;
  bool     install = false;
  bool     list    = false;

  for (int index = 1; index < argc;) {
    const std::string argument = argv[index++];
    if (argument == "--install") {
      if (index >= argc) {
        std::cerr << "Error: --install requires a directory\n";
        return EXIT_FAILURE;
      }
      source  = argv[index++];
      install = true;
    } else if (argument == "--prefix") {
      if (index >= argc) {
        std::cerr << "Error: --prefix requires a directory\n";
        return EXIT_FAILURE;
      }
      prefix = argv[index++];
    } else if (argument == "--list-libraries") {
      list = true;
    } else if (argument == "-h" || argument == "--help") {
      print_usage(std::cout);
      return EXIT_SUCCESS;
    } else {
      std::cerr << "Error: unknown library option '" << argument << "'\n";
      print_usage(std::cerr);
      return EXIT_FAILURE;
    }
  }

  if (install == list) {
    std::cerr << "Error: choose either --install <dir> or --list-libraries\n";
    print_usage(std::cerr);
    return EXIT_FAILURE;
  }
  if (install)
    return install_library(source, prefix);
  return list_libraries();
}

bool
build_executable(const std::string&              llvm_ir,
                 const std::string&              output_path,
                 const std::vector<std::string>& link_arguments) {
  namespace fs = std::filesystem;

  std::error_code error;
  const auto      temp_directory = fs::temp_directory_path(error);
  if (error) {
    std::cerr << "Error: cannot find a temporary directory: " << error.message() << '\n';
    return false;
  }

  const auto llvm_path = temp_directory / ("agc-" + std::to_string(host_process_id()) + ".ll");

  {
    std::ofstream llvm_file(llvm_path, std::ios::binary);
    if (!llvm_file.is_open()) {
      std::cerr << "Error: cannot create temporary LLVM file '" << llvm_path.string() << "'\n";
      return false;
    }
    llvm_file << llvm_ir;
    if (!llvm_file) {
      std::cerr << "Error: failed to write temporary LLVM file '" << llvm_path.string() << "'\n";
      fs::remove(llvm_path, error);
      return false;
    }
  }

  // clang accepts textual LLVM IR and links it against the C runtime, which
  // is where the LLVM backend's __ag_* helpers get calloc/write/read/exit.
  std::vector<std::string> clang_arguments = {
      "clang", "-x", "ir", "-O0", "-o", output_path, llvm_path.string()};
  // `-x ir` persists across inputs.  Reset the language before an object file
  // or archive path so clang does not try to parse it as LLVM IR.
  const bool has_link_input
      = std::any_of(link_arguments.begin(), link_arguments.end(), [](const std::string& argument) {
          return argument.empty() || argument.front() != '-';
        });
  if (has_link_input) {
    clang_arguments.push_back("-x");
    clang_arguments.push_back("none");
  }
  for (const auto& argument : link_arguments)
    clang_arguments.push_back(argument);

  const bool compiled = run_clang(clang_arguments);

  fs::remove(llvm_path, error);

  if (!compiled) {
    std::cerr << "Error: failed to build LLVM executable '" << output_path << "' (is clang installed?)\n";
    return false;
  }

  return true;
}

} // namespace

int
main(int   argc,
     char* argv[]) {
  if (argc < 2) {
    print_usage(std::cerr);
    return EXIT_FAILURE;
  }

  const std::string first_argument = argv[1];
  const bool        library_tool
      = first_argument == "--install" || first_argument == "--prefix"
        || first_argument == "--list-libraries";
  if (library_tool)
    return run_library_tool(argc, argv);

  if (first_argument == "-h" || first_argument == "--help") {
    print_usage(std::cout);
    return EXIT_SUCCESS;
  }

  if (first_argument.empty() || first_argument.front() == '-') {
    print_usage(std::cerr);
    return EXIT_FAILURE;
  }

  const std::string input_file = first_argument;

  EmitTarget               ir_target;
  EmitTarget               json_target;
  EmitTarget               llvm_ir_target;
  std::string              executable_path;
  std::vector<std::string> include_paths;
  std::vector<std::string> library_roots;
  std::vector<std::string> link_arguments;
  bool                     no_system_libraries = false;

  ag::OutputFormat legacy_format = ag::OutputFormat::NONE;
  std::string      legacy_output_file;
  bool             parse_only = false;

  // Keep the old `agc <file> -o json <path>` interface working.  Native
  // assembly output (`-o text`) has been removed while LLVM is the active
  // executable backend.
  const bool legacy_text_mode = argc == 5 && std::string(argv[2]) == "-o" && std::string(argv[3]) == "text";
  if (legacy_text_mode) {
    std::cerr << "Error: native assembly output has been removed; use --llvm-ir for LLVM IR\n";
    return EXIT_FAILURE;
  }

  const bool legacy_mode = argc == 5 && std::string(argv[2]) == "-o" && std::string(argv[3]) == "json";

  if (legacy_mode) {
    legacy_format      = ag::OutputFormat::JSON;
    legacy_output_file = argv[4];
  } else {
    for (int index = 2; index < argc;) {
      const std::string argument = argv[index++];

      if (argument == "-o") {
        if (index >= argc) {
          std::cerr << "Error: -o requires an output path\n";
          return EXIT_FAILURE;
        }
        executable_path = argv[index++];
      } else if (argument == "--llvm" || argument == "-llvm") {
        // Accepted for backwards compatibility; -o now always uses LLVM.
      } else if (argument == "--llvm-ir" || argument == "-llvm-ir" || argument == "--emit-llvm") {
        llvm_ir_target = parse_emit_target(index, argc, argv);
      } else if (argument == "-ir" || argument == "--ir" || argument == "--emit-ir") {
        ir_target = parse_emit_target(index, argc, argv);
      } else if (argument == "-json" || argument == "--json") {
        json_target = parse_emit_target(index, argc, argv);
      } else if (argument == "-I" || argument == "--include") {
        if (index >= argc) {
          std::cerr << "Error: " << argument << " requires a directory\n";
          return EXIT_FAILURE;
        }
        include_paths.emplace_back(argv[index++]);
      } else if (argument.rfind("-I", 0) == 0 && argument.size() > 2) {
        include_paths.push_back(argument.substr(2));
      } else if (argument == "--lib-root" || argument == "--library-root") {
        if (index >= argc) {
          std::cerr << "Error: " << argument << " requires a directory\n";
          return EXIT_FAILURE;
        }
        library_roots.emplace_back(argv[index++]);
      } else if (argument == "--no-system-libs" || argument == "--no-system-libraries") {
        no_system_libraries = true;
      } else if (argument == "--link-arg" || argument == "-link-arg") {
        if (index >= argc) {
          std::cerr << "Error: " << argument << " requires a value\n";
          return EXIT_FAILURE;
        }
        link_arguments.emplace_back(argv[index++]);
      } else if (argument == "-L" || argument == "--library-path") {
        if (index >= argc) {
          std::cerr << "Error: " << argument << " requires a directory\n";
          return EXIT_FAILURE;
        }
        link_arguments.push_back("-L" + std::string(argv[index++]));
      } else if (argument.rfind("-L", 0) == 0 && argument.size() > 2) {
        link_arguments.push_back(argument);
      } else if (argument == "-l" || argument == "--library") {
        if (index >= argc) {
          std::cerr << "Error: " << argument << " requires a library name\n";
          return EXIT_FAILURE;
        }
        link_arguments.push_back("-l" + std::string(argv[index++]));
      } else if (argument.rfind("-l", 0) == 0 && argument.size() > 2) {
        link_arguments.push_back(argument);
      } else if (argument == "-asm" || argument == "--asm" || argument == "--emit-asm") {
        std::cerr << "Error: native assembly output has been removed; use --llvm-ir for LLVM IR\n";
        return EXIT_FAILURE;
      } else if (argument == "--parse-only" || argument == "-parse-only") {
        parse_only = true;
      } else if (argument == "-h" || argument == "--help") {
        print_usage(std::cout);
        return EXIT_SUCCESS;
      } else {
        std::cerr << "Error: unknown option '" << argument << "'\n";
        print_usage(std::cerr);
        return EXIT_FAILURE;
      }
    }
  }

  if (!legacy_mode && !parse_only && !ir_target.enabled && !json_target.enabled && !llvm_ir_target.enabled
      && executable_path.empty()) {
    print_usage(std::cerr);
    return EXIT_FAILURE;
  }

  std::stringstream source;
  {
    std::ifstream file(input_file, std::ios::binary);
    if (!file.is_open()) {
      std::cerr << "Error: could not open source file '" << input_file << "'\n";
      return EXIT_FAILURE;
    }
    source << file.rdbuf();
  }

  ag::Parser parser;
  ag::Lexer  lexer;

  // The lexer keeps a view of the source text, so it must outlive tokenize().
  std::string source_text = source.str();

  lexer.set_filename(input_file);
  lexer.set_source_code(source_text);
  lexer.tokenize();

  parser.set_output_format(legacy_format);
  parser.set_output_file(legacy_output_file);
  parser.set_emit_llvm(!executable_path.empty() || llvm_ir_target.enabled);
  parser.set_emit_native_assembly(json_target.enabled || legacy_format == ag::OutputFormat::JSON);
  for (const auto& include_path : include_paths)
    parser.add_include_path(include_path);
  for (const auto& library_root : library_roots)
    parser.add_include_path(library_root);
  if (!no_system_libraries) {
    for (const auto& root : ag::library_roots(true))
      parser.add_include_path(root.string());
  }
  parser.set_lexer(lexer);
  parser.set_parse_only(parse_only);
  parser.parse();

  // Manifests of loaded library packages contribute native link arguments.
  // Command-line flags win on duplicates, and ordering stays deterministic.
  for (const auto& argument : parser.library_link_arguments()) {
    if (std::find(link_arguments.begin(), link_arguments.end(), argument) == link_arguments.end())
      link_arguments.push_back(argument);
  }

  if (legacy_mode)
    return EXIT_SUCCESS;

  if (parse_only) {
    if (!parser.is_syntax_valid()) {
      std::cerr << parser.get_error_message();
      return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
  }

  if (!parser.is_syntax_valid()) {
    std::cerr << parser.get_error_message();
  }

  bool success = true;

  if (json_target.enabled)
    success = write_text(json_target, parser.to_json()) && success;

  if (llvm_ir_target.enabled)
    success = write_text(llvm_ir_target, parser.get_llvm_ir()) && success;

  if (ir_target.enabled)
    success = write_text(ir_target, parser.get_ir()) && success;

  if (!executable_path.empty()) {
    if (parser.is_syntax_valid()) {
      success = build_executable(parser.get_llvm_ir(), executable_path, link_arguments) && success;
    } else {
      success = false;
    }
  }

  return success && parser.is_syntax_valid() ? EXIT_SUCCESS : EXIT_FAILURE;
}
