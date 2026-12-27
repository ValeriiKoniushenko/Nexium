// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

// Module: Nexium::Editor

#pragma once

#include "BaseWindow.h"
#include "Editor/ForwardDeclarations.h"
#include "Editor/GuiComponents/CollapsingSection.h"
#include "Editor/GuiComponents/HorizontalLayout.h"
#include "Editor/GuiComponents/VerticalLayout.h"
#include "NxSubsystems/Graphics/GraphicsComponents.h"

namespace NX
{
    class AbstractComponent;
    class BaseCamera;
    class BaseComponent;
    class PerspectiveCamera;
    class StaticMesh;
    class StaticMeshBundle;
    class Transformable;

    namespace SceneObj
    {
        class RectangleAnimated;
        class Rectangle;
    } // namespace SceneObj

    struct _GraphicsModifiersArray_ArrayCellViewerFunc
    {
        Gui::HorizontalLayout::Ptr operator()(NX::BaseGraphicsData::ModifierParam& data) const;
    };

    struct _GraphicsModifiersArray_ViewFetchFunc
    {
        NX::BaseGraphicsData::ModifierParam operator()(Gui::HorizontalLayout* layout) const;
    };

    using GraphicsModifiersArray = Gui::BaseArray<NX::BaseGraphicsData::ModifierParam,
                                                  _GraphicsModifiersArray_ArrayCellViewerFunc,
                                                  _GraphicsModifiersArray_ViewFetchFunc>;

    CLASS();
    class ObjectPropertiesWindowEWC : public BaseFloatEWC
    {
        ECS_DECL_NO_CNSTR(ObjectPropertiesWindowEWC, NX::BaseFloatEWC);

    public:
        explicit ObjectPropertiesWindowEWC(const StringAtom& name = ""_atom);

        static constexpr float defaultLabelWidth = 100.0f;
        static constexpr float defaultLabelWidthBig = 150.0f;

    public:
        void setTargetObject(NX::AbstractComponent* actor);

        void resetTargetObject();

        [[nodiscard]] const char* getIcon() override;

    protected:
        void onInitialize() override;
        void onOpen() override;
        void onClose() override;

        void onDraw() override;

        void onUpdate() override;

        void createGui();

        void registerGuiEvents();

        void tryDrawBaseComponent(NX::BaseComponent* comp);

        void tryDrawTransformable(NX::Transformable* comp, NX::BaseComponent* base);

        void tryDrawStaticMeshBundle(NX::StaticMeshBundle* comp);

        void tryDrawBaseComponentExtra(NX::BaseComponent* comp);

        void tryDrawStaticMesh(NX::StaticMesh* static_mesh);

        void tryDrawInterleavedGraphicsData(NX::InterleavedGraphicsData* comp);

        void tryDrawBaseCamera(NX::BaseCamera* comp);

        void tryDrawRectangleComponent(NX::SceneObj::RectangleAnimated* comp);

        void tryDrawRectangleComponent(NX::SceneObj::Rectangle* comp);

    protected:
        // ============= GUI =============
        // General section:
        Gui::CollapsingSection _generalInfoLayout{ "General"_atom };
        Gui::TextInput* _objectName = nullptr;
        Gui::TextInput* _objectType = nullptr;
        Gui::CheckBox* _objectIsEnabled = nullptr;

        // StaticMeshBundle section:
        Gui::CollapsingSection _staticMeshBundleLayout{ "Static mesh bundle"_atom };
        Gui::IntInput* _renderMeshesCount = nullptr;
        Gui::IntInput* _renderBundlesCount = nullptr;
        Gui::IntInput* _activeTrianglesCount = nullptr;
        Gui::CheckBox* _ignoreMouseSelectBundle = nullptr;

        // BaseComponent-extra section:
        Gui::CollapsingSection _baseComponentExtraLayout{ "Component data"_atom };
        Gui::TextInput* _parentName = nullptr;
        Gui::IntInput* _childrenCount = nullptr;
        Gui::StringArray* _childrenList = nullptr;

        void setChildListData(NX::AbstractComponent* comp);

        Gui::CheckBox* _isInited = nullptr;
        Gui::CheckBox* _disabledTicks = nullptr;

        // GraphicsComponent section:
        Gui::CollapsingSection _graphicsComponentLayout{ "Graphics"_atom };
        Gui::IntInput* _graphicsTriangles = nullptr;
        Gui::TextInput* _graphicsShader = nullptr;
        Gui::IntInput* _graphicsVBO = nullptr;
        Gui::IntInput* _graphicsVAO = nullptr;
        Gui::IntInput* _graphicsEBO = nullptr;
        Gui::IntInput* _graphicsTexture = nullptr;
        GraphicsModifiersArray* _graphicsModifiers = nullptr;

        void setGraphicsModifiers(NX::AbstractComponent* comp);

        // PerspectiveCamera section:
        Gui::VerticalLayout _perspectiveCameraLayout;
        Gui::FloatInput* _cameraFov = nullptr;
        Gui::Float2Input* _cameraFrame = nullptr;
        Gui::Float2Input* _cameraOutput = nullptr;

        // OrthoCamera section:
        Gui::VerticalLayout _orthoCameraLayout;
        Gui::Float2Input* _orthoCameraLeftTop = nullptr;
        Gui::Float2Input* _orthoCameraRightBottom = nullptr;

        // BaseCamera section:
        Gui::CollapsingSection _baseCameraLayout{ "Camera"_atom };
        Gui::FloatInput* _cameraFar = nullptr;
        Gui::FloatInput* _cameraNear = nullptr;

        // StaticMesh section:
        Gui::CollapsingSection _staticMeshLayout{ "Static mesh"_atom };
        Gui::TextInput* _outlineShader = nullptr;

        // Transformable section:
        Gui::CollapsingSection _transformableLayout{ "Transform"_atom };
        Gui::Float3Input* _transformPosition = nullptr;
        Gui::Float3Input* _transformRotation = nullptr;
        Gui::Float3Input* _transformScale = nullptr;
        Gui::Float3Input* _transformOrigin = nullptr;

        // SceneObj::Rectangle section:
        Gui::CollapsingSection _baseRectLayout{ "Rectangle"_atom };
        Gui::CheckBox* _rectBlending = nullptr;
        Gui::ComboView* _rectComboAtlas = nullptr;
        Gui::ComboView* _rectComboRect = nullptr;
        Gui::Image* _rectPreview = nullptr;

        // SceneObj::RectangleAnimated section:
        Gui::CollapsingSection _rectLayout{ "Animation"_atom };
        Gui::CheckBox* _activateAnimation = nullptr;
        Gui::HorizontalLayout* _rectAnimationRow = nullptr;
        Gui::ComboView* _rectComboAnimation = nullptr;
        Gui::HorizontalLayout* _rectAnimationFPSRow = nullptr;
        Gui::FloatInput* _rectAnimationFPS = nullptr;

        NX::AbstractComponent* _target = nullptr;
    };
} // namespace NX

#include "ObjectPropertiesWindow.generated.h" // added by the code generator. Better don't move it.
