#include <gtest/gtest.h>
#include "sequencing/ChecklistLibrary.h"

#include <filesystem>
#include <fstream>

using namespace disco;

TEST(ChecklistLibraryTest, LoadsValidAndSkipsInvalidFiles) {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "checklist_library_test_dir";
    std::error_code ec;
    fs::create_directories(dir, ec);

    {
        std::ofstream f((dir / "valid.json").string(), std::ios::trunc);
        f << R"({
            "id": "valid_one",
            "name": "Valid One",
            "items": [{"id":"i1","challenge":"A","response":"B"}]
        })";
    }

    {
        std::ofstream f((dir / "invalid.json").string(), std::ios::trunc);
        f << R"({ "id": "invalid_only" })";
    }

    ChecklistLibrary lib;
    EXPECT_TRUE(lib.LoadDirectory(dir.string()));

    const ChecklistDefinition* def = lib.Find("valid_one");
    ASSERT_NE(def, nullptr);
    EXPECT_EQ(def->name, "Valid One");
    EXPECT_EQ(lib.Find("missing"), nullptr);

    fs::remove_all(dir, ec);
}
