#include "preset_deck.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

static int failures = 0;

static void expect(bool cond, const char *msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL %s\n", msg);
        failures += 1;
    }
}

int main() {
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "lumibake-preset-deck-test";
    fs::remove_all(root);
    fs::create_directories(root / "nested");
    {
        std::ofstream(root / "b.milk") << "b";
        std::ofstream(root / "nested" / "a.milk") << "a";
        std::ofstream(root / "skip.txt") << "no";
    }

    std::vector<std::string> files = listMilkdropPresets(root.string());
    expect(files.size() == 2, "finds nested milk files only");
    expect(files.size() == 2 && files[0] < files[1], "sorts paths");
    bool sawA = false;
    bool sawB = false;
    for (const auto &path : files) {
        if (path.find("a.milk") != std::string::npos) sawA = true;
        if (path.find("b.milk") != std::string::npos) sawB = true;
    }
    expect(sawA && sawB, "keeps nested and top-level milk");
    expect(presetDisplayName((root / "a.milk").string()) == "a", "strips milk suffix for HUD");
    expect(listMilkdropPresets((fs::temp_directory_path() / "lumibake-missing-presets").string()).empty(),
           "missing dir is empty");

    fs::remove_all(root);
    if (failures) {
        std::fprintf(stderr, "%d preset deck tests failed\n", failures);
        return 1;
    }
    std::puts("preset deck tests ok");
    return 0;
}
