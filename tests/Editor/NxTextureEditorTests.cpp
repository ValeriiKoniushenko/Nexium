// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/GuiComponents/CheckBox.h"
#include "Editor/GuiComponents/Input.h"
#include "Editor/GuiComponents/LabelRow.h"
#include "Editor/GuiComponents/VecInput.h"
#include "Editor/Windows/Editors/NxTextureEditor.h"
#include "EditorWindowFixture.h"
#include "NxSubsystems/AssetsManager/AssetsManager.h"
#include "NxWorld/Framework/GameInstanceAccess.h"

#include "gtest/gtest.h"

namespace
{
    /// A texture without a file or a GL name behind it.
    class FakeTexture : public NX::TextureAsset
    {
    public:
        FakeTexture()
            : TextureAsset("fake"_atom)
        {
        }

    protected:
        void onLoadRequest() override {}
        void onUnloadRequest() override {}
    };

    class TestTextureEditor : public NX::NxTextureEditorEWC
    {
    public:
        using NxTextureEditorEWC::_targetAsset;
        using NxTextureEditorEWC::NxTextureEditorEWC;

        bool closeWhileDrawing = false;

    protected:
        void onDrawPreview() override
        {
            NxTextureEditorEWC::onDrawPreview();
            if (closeWhileDrawing)
            {
                closeWindow();
            }
        }
    };

    /// ImGui only records the GL name of an image and binds it when the whole frame is rendered.
    class NxTextureEditorTests : public EditorTestUtils::EditorWindowTest
    {
    protected:
        void SetUp() override
        {
            EditorWindowTest::SetUp();
            // Its own name, so the window is not restored from the cache in data/.
            _window = new TestTextureEditor("NxTextureEditorTests"_atom);
            _window->openWindow();
            _window->_targetAsset = _texture;
        }

        void TearDown() override
        {
            _window.reset();
            EditorWindowTest::TearDown();
        }

        void drawWindow()
        {
            ImGui::SetNextWindowSize(glm::vec2(700, 400));
            tick(*_window);
        }

        // The first reference is the one that AssetsManager holds: it doesn't load the texture.
        NX::NXTexture _texture{ new FakeTexture };
        Core::IntrusivePtr<TestTextureEditor> _window;
    };

    TEST_F(NxTextureEditorTests, ClosingKeepsTheDrawnTextureLoadedUntilTheFrameIsRendered)
    {
        _window->closeWhileDrawing = true;
        drawWindow();

        ASSERT_FALSE(_window->_targetAsset.isValid());
        EXPECT_TRUE(_texture->isLoaded());

        NX::GetAssetsManager()->releaseRenderedTextures();
        EXPECT_FALSE(_texture->isLoaded());
    }

    TEST_F(NxTextureEditorTests, OpeningAnotherTextureKeepsTheDrawnOneLoadedUntilTheFrameIsRendered)
    {
        drawWindow();
        _window->_targetAsset = NX::NXTexture(new FakeTexture);
        EXPECT_TRUE(_texture->isLoaded());

        NX::GetAssetsManager()->releaseRenderedTextures();
        EXPECT_FALSE(_texture->isLoaded());
    }
} // namespace
