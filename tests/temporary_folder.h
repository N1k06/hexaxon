#pragma once

#include <filesystem>
#include <random>
#include <string>

namespace hexaxon::test {

// An empty folder that disappears at the end of the test. The name is unique:
// tests may run at the same time.
struct TemporaryFolder {
    std::filesystem::path path;

    TemporaryFolder() {
        std::random_device random;
        path = std::filesystem::temp_directory_path() /
               ("hexaxon_test_" + std::to_string(random()) + "_" + std::to_string(random()));
        std::filesystem::create_directory(path);
    }
    ~TemporaryFolder() { std::filesystem::remove_all(path); }
    TemporaryFolder(const TemporaryFolder&) = delete;
    TemporaryFolder& operator=(const TemporaryFolder&) = delete;
};

}  // namespace hexaxon::test
