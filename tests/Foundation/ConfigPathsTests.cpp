// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Foundation/Configs.h"
#include "nlohmann/json.hpp"

#include "gtest/gtest.h"
#include <filesystem>
#include <fstream>
#include <string>

namespace
{
    namespace fs = std::filesystem;
    namespace Path = Foundation::Config::Path;

    TEST(ConfigPathsTests, EngineFilesExist)
    {
        EXPECT_TRUE(fs::is_regular_file(Path::editorFont)) << Path::editorFont;
        EXPECT_TRUE(fs::is_regular_file(Path::fontAwesome)) << Path::fontAwesome;
        EXPECT_TRUE(fs::is_regular_file(Path::icons / "logo_192.png")) << Path::icons;
        EXPECT_TRUE(fs::is_directory(Path::shaders)) << Path::shaders;
        EXPECT_TRUE(fs::is_directory(Path::images / "atlas")) << Path::images;
    }

    // Texture and font descriptors keep the path of their source file, so moving that file
    // breaks them without any compile error.
    TEST(ConfigPathsTests, AssetDescriptorsPointToExistingFiles)
    {
        for (const auto& entry : fs::recursive_directory_iterator(Path::assets))
        {
            const auto extension = entry.path().extension();
            if (extension != ".nxtex" && extension != ".nxfface")
            {
                continue;
            }

            std::ifstream file(entry.path());
            const auto source
                = nlohmann::json::parse(file).at("assetData").at("_path").get<std::string>();
            EXPECT_TRUE(fs::is_regular_file(Path::projectAbsPath / source))
                << entry.path() << " -> " << source;
        }
    }
} // namespace
