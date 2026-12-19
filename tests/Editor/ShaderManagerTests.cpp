// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Editor/EditorIntegration.h"
#include "Editor/GuiComponents/Button.h"
#include "Editor/GuiComponents/Combo.h"
#include "Editor/GuiComponents/Input.h"
#include "Editor/Windows/Editors/TextEditor.h"
#include "Editor/Windows/ShaderManager.h"
#include "EditorWindowFixture.h"
#include "NxRuntime/Runtime.h"

#include "gtest/gtest.h"
#include <memory>
#include <string>
#include <vector>

namespace
{
    /// The shader manager filled by hand: the tests have no compiled shaders.
    class TestShaderManager : public NX::ShaderManagerEWC
    {
    public:
        void fill()
        {
            createGui();
            _totalShaders->setInputtedData(12);
            _failedShaders->setInputtedData(3);
            _validExtensions->setInputtedData(".frag .vert");
            _comboView->setData({ "grid"_atom });
            _shaderName->setInputtedData("line");
            _vertPath->setInputtedData("line.vert");
            _fragPath->setInputtedData("line.frag");
        }

        void draw()
        {
            _headLayout.tick(0.f);
            _selectedShaderLayout.tick(0.f);
        }

        /// The fields next to the labels, from top to bottom, without the "Root shader dir" one.
        [[nodiscard]] std::vector<const NX::Gui::Widget*> fields() const
        {
            return {
                _totalShaders, _failedShaders, _validExtensions, _comboView,
                _shaderName,   _vertPath,      _fragPath,
            };
        }

        /// The middle of the last widget in the row of `field`.
        [[nodiscard]] static glm::vec2 rowEnd(const NX::Gui::Widget& field)
        {
            const auto& last = field.getParent()->getChildren().back();
            const auto bounds = last->unsafeCastTo<NX::Gui::Widget>()->getGlobalBounds();
            return (bounds.topLeft + bounds.bottomRight) / 2.f;
        }

        [[nodiscard]] glm::vec2 editVertexButton() const { return rowEnd(*_vertPath); }
        [[nodiscard]] glm::vec2 editFragmentButton() const { return rowEnd(*_fragPath); }
    };

    class RecordingTextEditor : public NX::TextEditorEWC
    {
    public:
        using TextEditorEWC::TextEditorEWC;

        void putArguments(const Core::StringAtom& path) override
        {
            opened.push_back(path.toStdString());
        }

        std::vector<std::string> opened;
    };

    class ShaderManagerTests : public EditorTestUtils::EditorWindowTest
    {
    protected:
        void SetUp() override
        {
            EditorWindowTest::SetUp();
            _runtime = std::make_unique<NX::Runtime>(*gGameInstance);
            _integration = std::make_unique<NX::EditorIntegration>(*_runtime);
            _textEditor = new RecordingTextEditor("ShaderManagerTests"_atom); // owned by the editor
            _integration->getEditor().registerNewWindow(
                Core::IntrusivePtr<NX::BaseEWC>(_textEditor));
            _window = std::make_unique<TestShaderManager>();
            _window->fill();
            frame();
        }

        void TearDown() override
        {
            _window.reset();
            _integration.reset();
            _runtime.reset();
            EditorWindowTest::TearDown();
        }

        void frame()
        {
            nextFrame();
            ImGui::SetNextWindowPos(glm::vec2(0));
            ImGui::SetNextWindowSize(glm::vec2(500, 500));
            ImGui::Begin("Shader manager");
            ImGui::LogToBuffer();
            _window->draw();
            _text = ImGui::GetCurrentContext()->LogBuffer.c_str();
            ImGui::LogFinish();
            // The bounds of a widget depend on the current window.
            _edges.clear();
            for (const auto* field : _window->fields())
            {
                _edges.push_back(field->getGlobalBounds());
            }
            _editVertex = _window->editVertexButton();
            _editFragment = _window->editFragmentButton();
            ImGui::End();
        }

        void click(glm::vec2 position)
        {
            auto& io = ImGui::GetIO();
            io.AddMousePosEvent(position.x, position.y);
            frame();
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
            frame();
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
            frame();
        }

        std::unique_ptr<NX::Runtime> _runtime;
        std::unique_ptr<NX::EditorIntegration> _integration;
        std::unique_ptr<TestShaderManager> _window;
        RecordingTextEditor* _textEditor = nullptr;
        std::string _text;
        std::vector<NX::Gui::Widget::Bounds> _edges;
        glm::vec2 _editVertex{};
        glm::vec2 _editFragment{};
    };

    TEST_F(ShaderManagerTests, EveryValueIsShownNextToItsLabel)
    {
        for (const char* row : {
                 "Total shaders { 12 }",
                 "With errors { 3 }",
                 "Valid extensions { .frag .vert }",
                 "Root shader dir {",
                 "Shader { grid }",
                 "Shader name { line }",
                 "Path to .vert { line.vert } [ Edit ]",
                 "Path to .frag { line.frag } [ Edit ]",
             })
        {
            EXPECT_TRUE(_text.contains(row)) << row << "\nin:\n" << _text;
        }
    }

    TEST_F(ShaderManagerTests, TheFieldsAreAligned)
    {
        const auto& first = _edges.front();
        for (std::size_t i = 1; i < _edges.size(); ++i)
        {
            SCOPED_TRACE(i);
            EXPECT_EQ(_edges[i].topLeft.x, first.topLeft.x);
            EXPECT_GT(_edges[i].topLeft.y, _edges[i - 1].topLeft.y);
        }
        // All rows end at the window's padding; the last two end with a button.
        const float right = 500.f - ImGui::GetStyle().WindowPadding.x;
        for (std::size_t i = 0; i + 2 < _edges.size(); ++i)
        {
            SCOPED_TRACE(i);
            EXPECT_FLOAT_EQ(_edges[i].bottomRight.x, right);
        }
    }

    TEST_F(ShaderManagerTests, EditOpensTheFileOfItsRow)
    {
        click(_editVertex);
        EXPECT_EQ(_textEditor->opened, std::vector<std::string>{ "line.vert" });

        click(_editFragment);
        EXPECT_EQ(_textEditor->opened, (std::vector<std::string>{ "line.vert", "line.frag" }));
    }
} // namespace
