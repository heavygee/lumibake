#include "preset_deck.h"

#include <algorithm>
#include <filesystem>

std::vector<std::string> listMilkdropPresets(const std::string &root) {
    namespace fs = std::filesystem;
    std::vector<std::string> out;
    std::error_code ec;
    if (!fs::exists(root, ec) || !fs::is_directory(root, ec)) return out;
    for (fs::recursive_directory_iterator it(root, ec), end; it != end; it.increment(ec)) {
        if (ec) break;
        if (!it->is_regular_file(ec)) continue;
        if (it->path().extension() == ".milk") out.push_back(it->path().string());
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::string presetDisplayName(const std::string &path) {
    std::string name = std::filesystem::path(path).filename().string();
    const std::string suffix = ".milk";
    if (name.size() >= suffix.size() && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0) {
        name.resize(name.size() - suffix.size());
    }
    return name;
}
