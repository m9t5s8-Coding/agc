#include "Library.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <string_view>
#include <utility>

namespace ag {
namespace {

std::string
trim(std::string_view text) {
  size_t first = 0;
  while (first < text.size() && std::isspace(static_cast<unsigned char>(text[first])))
    ++first;

  size_t last = text.size();
  while (last > first && std::isspace(static_cast<unsigned char>(text[last - 1])))
    --last;

  return std::string(text.substr(first, last - first));
}

std::vector<int>
parse_version(std::string_view text) {
  std::vector<int> parts;
  while (!text.empty()) {
    const auto separator = text.find('.');
    const auto part      = text.substr(0, separator);
    int        value     = 0;
    bool       valid     = !part.empty();
    for (const char character : part) {
      if (!std::isdigit(static_cast<unsigned char>(character))) {
        valid = false;
        break;
      }
      value = value * 10 + (character - '0');
    }
    if (!valid)
      return {};
    parts.push_back(value);
    if (separator == std::string_view::npos)
      break;
    text.remove_prefix(separator + 1);
  }
  return parts;
}

std::vector<std::filesystem::path>
split_environment_paths(const char* value) {
  std::vector<std::filesystem::path> paths;
  if (value == nullptr || *value == '\0')
    return paths;

#if defined(AGC_PLATFORM_WINDOWS)
  const char separator = ';';
#else
  const char separator = ':';
#endif

  std::string_view text(value);
  while (!text.empty()) {
    const auto  separator_index = text.find(separator);
    const auto  entry           = trim(text.substr(0, separator_index));
    if (!entry.empty())
      paths.emplace_back(entry);
    if (separator_index == std::string_view::npos)
      break;
    text.remove_prefix(separator_index + 1);
  }
  return paths;
}

struct VersionedDirectory {
  std::vector<int>          version;
  std::string               text;
  std::filesystem::path     path;
};

} // namespace

std::string
install_prefix() {
#if defined(AGC_INSTALL_PREFIX)
  return AGC_INSTALL_PREFIX;
#else
  return {};
#endif
}

std::filesystem::path
user_library_root() {
#if defined(AGC_PLATFORM_WINDOWS)
  if (const char* local = std::getenv("LOCALAPPDATA"))
    return std::filesystem::path(local) / "agc" / "modules";
  if (const char* profile = std::getenv("USERPROFILE"))
    return std::filesystem::path(profile) / "AppData" / "Local" / "agc" / "modules";
#else
  if (const char* data_home = std::getenv("XDG_DATA_HOME"))
    return std::filesystem::path(data_home) / "agc" / "modules";
  if (const char* home = std::getenv("HOME"))
    return std::filesystem::path(home) / ".local" / "share" / "agc" / "modules";
#endif
  return std::filesystem::current_path() / "agc_modules";
}

std::filesystem::path
system_library_root() {
#if defined(AGC_SYSTEM_MODULE_ROOT)
  return std::filesystem::path(AGC_SYSTEM_MODULE_ROOT);
#else
  return {};
#endif
}

std::vector<std::filesystem::path>
library_roots(bool include_environment) {
  std::vector<std::filesystem::path> roots;
  if (include_environment) {
    for (const auto& path : split_environment_paths(std::getenv("AGC_PATH")))
      roots.push_back(path);
    roots.push_back(user_library_root());
    roots.push_back(system_library_root());
  }

  std::vector<std::filesystem::path> unique;
  for (const auto& path : roots) {
    if (path.empty())
      continue;
    const auto normalized = path.lexically_normal();
    if (std::find(unique.begin(), unique.end(), normalized) == unique.end())
      unique.push_back(normalized);
  }
  return unique;
}

std::string
expand_prefix(const std::string& value) {
  const std::string token = "${PREFIX}";
  std::string       result = value;
  size_t            position = result.find(token);
  while (position != std::string::npos) {
    result.replace(position, token.size(), install_prefix());
    position = result.find(token, position + install_prefix().size());
  }
  return result;
}

bool
is_valid_package_name(const std::string& name) {
  if (name.empty())
    return false;
  for (const char character : name) {
    if (!std::isalnum(static_cast<unsigned char>(character)) && character != '_' &&
        character != '-')
      return false;
  }
  return true;
}

std::optional<LibraryManifest>
read_library_manifest(const std::filesystem::path& manifest_path) {
  std::ifstream input(manifest_path);
  if (!input.is_open())
    return std::nullopt;

  LibraryManifest manifest;
  bool            found_field = false;
  std::string     line;
  while (std::getline(input, line)) {
    const auto text = trim(line);
    if (text.empty() || text.front() == '#')
      continue;

    const auto separator = text.find_first_of(" \t");
    const auto key       = text.substr(0, separator);
    const auto value     = separator == std::string::npos
                               ? std::string{}
                               : trim(std::string_view(text).substr(separator));

    if (key == "package") {
      manifest.package = value;
    } else if (key == "version") {
      manifest.version = value;
    } else if (key == "namespace") {
      manifest.module_namespace = value;
    } else if (key == "source-root") {
      manifest.source_root = expand_prefix(value);
    } else if (key == "module") {
      const auto arrow = value.find("->");
      if (arrow != std::string::npos) {
        const auto name = trim(std::string_view(value).substr(0, arrow));
        const auto path = trim(std::string_view(value).substr(arrow + 2));
        if (!name.empty() && !path.empty())
          manifest.module_paths[name] = expand_prefix(path);
      }
    } else if (key == "link-path") {
      if (!value.empty())
        manifest.link_arguments.push_back("-L" + expand_prefix(value));
    } else if (key == "link") {
      if (!value.empty())
        manifest.link_arguments.push_back(expand_prefix(value));
    } else {
      continue;
    }
    found_field = true;
  }

  if (!found_field)
    return std::nullopt;
  return manifest;
}

std::vector<std::filesystem::path>
package_directories(const std::filesystem::path& root,
                    const std::string&           package) {
  std::vector<std::filesystem::path> result;
  if (package.empty())
    return result;

  const auto scan_root = root.empty() ? std::filesystem::path(".") : root;

  std::error_code error;
  const auto      active = scan_root / package;
  if (std::filesystem::is_directory(active, error) && !error)
    result.push_back(active);
  error.clear();

  std::vector<VersionedDirectory> versions;
  const std::string               prefix = package + "-";
  for (std::filesystem::directory_iterator iterator(scan_root, error), end;
       !error && iterator != end;
       iterator.increment(error)) {
    const auto& entry = *iterator;
    if (!entry.is_directory(error) || error) {
      error.clear();
      continue;
    }

    const auto name = entry.path().filename().string();
    if (name.size() <= prefix.size() || name.compare(0, prefix.size(), prefix) != 0)
      continue;

    const auto manifest = read_library_manifest(entry.path() / "agc.mod");
    if (!manifest || manifest->package != package || manifest->version.empty())
      continue;

    versions.push_back({parse_version(manifest->version), manifest->version, entry.path()});
  }

  std::sort(versions.begin(), versions.end(), [](const auto& left, const auto& right) {
    if (left.version != right.version)
      return left.version > right.version;
    return left.text > right.text;
  });
  for (const auto& version : versions)
    result.push_back(version.path);

  return result;
}

} // namespace ag
