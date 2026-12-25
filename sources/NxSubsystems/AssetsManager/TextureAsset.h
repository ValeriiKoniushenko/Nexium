// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

// Module: Nexium::Subsystem::AssetsManager

#pragma once

#include "NxFundamental/Assets/BaseAsset.h"
#include "NxFundamental/ECS/BaseComponent.h"
#include "NxFundamental/ResourceManagement/JsonAdapter.h"
#include "RawBackend/Graphics/Texture.h"

namespace NX
{

    CLASS();
    class TextureAsset : public BaseAsset
    {
        R_FRIEND_DECL(TextureAsset, NX::BaseAsset);

    public:
        inline static const char* fileExtension = ".nxtex";

        static std::string InheritImageToTexture(const std::filesystem::path& imagePath,
                                                 const std::filesystem::path& basePath);

    public:
        explicit TextureAsset(const Core::StringAtom& logicPath)
            : BaseAsset(logicPath)
        {
        }

        ~TextureAsset() override = default;
        TextureAsset(const TextureAsset&) = delete;
        TextureAsset(TextureAsset&&) noexcept = delete;
        TextureAsset& operator=(const TextureAsset&) = delete;
        TextureAsset& operator=(TextureAsset&&) noexcept = delete;

        [[nodiscard]] const RawBackend::GL::Texture& getData() const noexcept { return _data; }
        [[nodiscard]] RawBackend::GL::Texture& getData() noexcept { return _data; }

        [[nodiscard]] const char* getPrefix() const override { return "Texture"; }

        void setFilePath(const std::filesystem::path& value);
        [[nodiscard]] const std::filesystem::path& getLogicalFilePath() const noexcept;

        [[nodiscard]] std::filesystem::path getAbsolutePath() const;

        void setFlipVertically(bool value) noexcept { _isFlipVertically = value; }
        [[nodiscard]] bool isFlipVertically() const noexcept { return _isFlipVertically; }

        /// Whether the loaded image is flipped: setFlipVertically() applies only to the next load.
        [[nodiscard]] bool isDataFlipped() const noexcept { return _isDataFlipped; }

        [[nodiscard]] RawBackend::Image::Channel getChannels() const noexcept { return _channels; }
        [[nodiscard]] Core::ISize2 getSize() const noexcept { return _size; }

    protected:
        void onLoadRequest() override;
        void onUnloadRequest() override;

    protected:
        RawBackend::GL::Texture _data;

        // properties

        FIELD();
        std::filesystem::path _path;

        RawBackend::Image::Channel _channels = RawBackend::Image::Channel::None;
        Core::ISize2 _size;
        bool _isDataFlipped = false;

        FIELD();
        bool _isFlipVertically = false;
    };

    using NXTexture = AssetRef<TextureAsset>;
} // namespace NX

#include "TextureAsset.generated.h" // added by the code generator. Better don't move it.
