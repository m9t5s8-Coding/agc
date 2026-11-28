#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace ag {

struct LibraryManifest {
  std::string                  package;
  std::string                  version;
  std::string                  module_namespace;
  std::filesystem::path        source_root = ".";
  std::map<std::string, std::string> module_paths;
  std::vector<std::string>     link_arguments;
};

std::string
install_prefix();

std::filesystem::path
user_library_root();

std::filesystem::path
system_library_root();

std::vector<std::filesystem::path>
library_roots(bool include_environment = true);

std::string
expand_prefix(const std::string& value);

bool
is_valid_package_name(const std::string& name);

std::optional<LibraryManifest>
read_library_manifest(const std::filesystem::path& manifest_path);

// Active package directory first, then versioned directories in descending
// version order.
std::vector<std::filesystem::path>
package_directories(const std::filesystem::path& root,
                    const std::string&           package);

} // namespace ag
