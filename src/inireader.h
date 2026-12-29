#pragma once

#include <algorithm>
#include <cctype>
#include <string>
#include <type_traits>
#include "ini.h"

class ConfigReader {
 private:
  mINI::INIStructure ini;

 public:
  explicit ConfigReader(const std::string& filename) {
    mINI::INIFile file(filename);
    file.read(ini);
  }

  // Check if a [section] exists
  bool hasSection(const std::string& section) const {
    return ini.has(section);
  }

  // Check if a key exists inside a specific [section]
  bool hasKey(const std::string& section, const std::string& key) const {
    if (!ini.has(section)) {
      return false;
    }
    return ini.get(section).has(key);
  }

  template <typename T>
    T get(const std::string& section, const std::string& key, T fallback) const {
    std::string val = ini.get(section).get(key);
    if (val.empty()) {
      return fallback;
    }

    if constexpr (std::is_same_v<T, std::string>) {
	return val;
      } 
    else if constexpr (std::is_same_v<T, bool>) {
	std::transform(val.begin(), val.end(), val.begin(),
		       [](unsigned char c) { return std::tolower(c); });
	if (val == "true" || val == "1" || val == "yes") return true;
	if (val == "false" || val == "0" || val == "no") return false;
	return fallback;
      } 
    else if constexpr (std::is_integral_v<T>) {
	try {
	  return static_cast<T>(std::stoll(val));
	} catch (...) {
	  return fallback;
	}
      } 
    else if constexpr (std::is_floating_point_v<T>) {
	try {
	  return static_cast<T>(std::stod(val));
	} catch (...) {
	  return fallback;
	}
      }

    return fallback;
  }
};
