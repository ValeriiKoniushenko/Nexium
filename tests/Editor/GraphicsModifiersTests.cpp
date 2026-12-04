// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/GuiComponents/HorizontalLayout.h"
#include "Editor/Windows/ObjectPropertiesWindow.h"
#include "ImGui/imgui.h"

#include "gtest/gtest.h"

namespace
{
    class GraphicsModifiersTests : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            IMGUI_CHECKVERSION();
            ImGui::CreateContext();
            ImGuiIO& io = ImGui::GetIO();
            io.DisplaySize = glm::vec2(800, 600);
            io.DeltaTime = 1.0f / 60.0f;
            io.IniFilename = nullptr;
            io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
            ImGui::NewFrame();
        }

        void TearDown() override
        {
            ImGui::EndFrame();
            ImGui::DestroyContext();
        }
    };
} // namespace

TEST_F(GraphicsModifiersTests, EditorRowKeepsTheModifier)
{
    // The row used to preselect the opposite modifier, so saving it flipped the value.
    for (const bool enable : { false, true })
    {
        NX::BaseGraphicsData::ModifierParam param{
            .value = RawBackend::GL::ModifiedValue::CullFace,
            .enable = enable,
        };

        const auto row = NX::_GraphicsModifiersArray_ArrayCellViewerFunc{}(param);
        const auto fetched = NX::_GraphicsModifiersArray_ViewFetchFunc{}(row.get());

        EXPECT_EQ(fetched.enable, enable);
        EXPECT_EQ(fetched.value, RawBackend::GL::ModifiedValue::CullFace);
    }
}
