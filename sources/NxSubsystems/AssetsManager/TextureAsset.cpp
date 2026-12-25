// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "TextureAsset.h"

#include "Foundation/Configs.h"
#include "NxSubsystems/AssetsManager/AssetsManager.h"
#include "NxWorld/Framework/GameInstanceAccess.h"

using namespace RawBackend;
using namespace Foundation;

namespace NX
{
    R_FRIEND_IMPL(TextureAsset);

    std::string TextureAsset::InheritImageToTexture(const std::filesystem::path& imagePath,
                                                    const std::filesystem::path& basePath)
    {
        if (!IsImageFileExtension(imagePath))
        {
            const char* errorMessage
                = "TextureAsset::InheritImageToTexture: Can't inherit the image to texture. The "
                  "path is not an image.";
            gGlobalLog.errorLog(errorMessage);
            return errorMessage;
        }

        auto filePath = imagePath;
        if (filePath.is_absolute())
        {
            // Links are not followed, so an image behind a linked data/ keeps its project path.
            filePath = filePath.lexically_normal().lexically_relative(basePath);
        }

        TextureAsset temp(BaseAsset::CreateLogicAssetPath(filePath, fileExtension));
        temp.setFilePath(filePath);
        temp.setFlipVertically(false);

        const auto spawnPath = basePath / temp.getLogicPath().c_str();

        if (std::filesystem::exists(spawnPath))
        {
            auto errorMessage
                = "TextureAsset::InheritImageToTexture: The file already exists, and spawn will be "
                  "ignored: "
                  + spawnPath.generic_string();
            gGlobalLog.errorLog(errorMessage);
            return errorMessage;
        }

        std::ofstream file(spawnPath);
        if (!file.is_open()) [[unlikely]]
        {
            auto errorMessage
                = "TextureAsset::InheritImageToTexture: Impossible to create or open a file: "
                  + spawnPath.generic_string();
            gGlobalLog.errorLog(errorMessage);
            return errorMessage;
        }

        try
        {
            // TODO: this format is required by the asset system: you should put the asset's data
            // into 'assetData'
            nlohmann::json json;
            json["assetData"] = R<TextureAsset>::Serialize(temp).getData();

            const auto jsonString = json.dump(4);
            file.write(jsonString.c_str(), static_cast<std::streamsize>(jsonString.size()));
            file.close();

            if (auto* am = GetAssetsManager())
            {
                am->refreshFilesSystem();
            }
        }
        catch (const std::exception& e)
        {
            auto errorMessage
                = "TextureAsset::InheritImageToTexture: Impossible to serialize the texture asset: "
                  + std::string(e.what());
            gGlobalLog.errorLog(errorMessage);
            return errorMessage;
        }

        return {};
    }

    void TextureAsset::setFilePath(const std::filesystem::path& value)
    {
        Assert(value.is_relative(), "Path should be relative");
        _path = value;
    }

    const std::filesystem::path& TextureAsset::getLogicalFilePath() const noexcept
    {
        return _path;
    }

    std::filesystem::path TextureAsset::getAbsolutePath() const
    {
        return Config::Path::projectAbsPath / getLogicalFilePath();
    }

    void TextureAsset::onLoadRequest()
    {
        _data.release();

        if (_path.empty()) [[unlikely]]
        {
            errorLog("Can't load the texture. The path is empty.");
            return;
        }

        Image img;
        if (!img.loadFromFile(Config::Path::projectAbsPath / _path, _isFlipVertically))
        {
            return;
        }

        _size = img.getSize();
        _channels = img.getChannel();
        _isDataFlipped = _isFlipVertically;

        _data.loadFromImage(img);
    }

    void TextureAsset::onUnloadRequest()
    {
        _data.release();
    }

} // namespace NX