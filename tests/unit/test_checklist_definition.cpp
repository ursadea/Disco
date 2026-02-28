#include <gtest/gtest.h>
#include "sequencing/ChecklistDefinition.h"

#include <filesystem>
#include <fstream>

using namespace disco;

TEST(ChecklistDefinitionTest, LoadsValidFormatAFile) {
    namespace fs = std::filesystem;
    const fs::path p = fs::temp_directory_path() / "checklist_valid_test.json";

    std::ofstream f(p.string(), std::ios::trunc);
    f << R"({
        "id": "unit_checklist",
        "name": "Unit Checklist",
        "aircraft": "F-4E-45MC",
        "preamble": "Unit checklist preamble.",
        "items": [
            {"id":"i1","challenge":"Battery","response":"ON"},
            {"id":"i2","challenge":"Narrative step","response":""}
        ]
    })";
    f.close();

    ChecklistDefinition def;
    ASSERT_TRUE(ChecklistDefinition::LoadFromFile(p.string(), def));
    EXPECT_EQ(def.id, "unit_checklist");
    EXPECT_EQ(def.name, "Unit Checklist");
    ASSERT_EQ(def.items.size(), 2u);
    EXPECT_EQ(def.items[0].challenge, "Battery");
    EXPECT_EQ(def.items[0].response, "ON");
    EXPECT_EQ(def.items[1].response, "");

    std::error_code ec;
    fs::remove(p, ec);
}

TEST(ChecklistDefinitionTest, RejectsMissingRequiredKeys) {
    namespace fs = std::filesystem;
    const fs::path p = fs::temp_directory_path() / "checklist_invalid_test.json";

    std::ofstream f(p.string(), std::ios::trunc);
    f << R"({
        "id": "broken",
        "aircraft": "F-4E-45MC"
    })";
    f.close();

    ChecklistDefinition def;
    EXPECT_FALSE(ChecklistDefinition::LoadFromFile(p.string(), def));

    std::error_code ec;
    fs::remove(p, ec);
}
