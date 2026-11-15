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

#include "Editor/ForwardDeclarations.h"
#include "Editor/GuiComponents/PropertyGrid.h"
#include "Editor/GuiComponents/VerticalLayout.h"
#include "Editors/NxEditorBaseEditor.h"
#include "NxFundamental/Assets/ECSAsset.h"
#include "NxWorld/Framework/Input/InputController.h"

namespace NX
{
    using NX::BaseComponent;
    using NX::NXECSAsset;

    CLASS();
    class ECSEditorMimeAdapter : public NX::BaseComponent
    {
        ECS_DECL(ECSEditorMimeAdapter, NX::BaseComponent);

    public:
        void applyAssetRawData(const nlohmann::json& json);
        void draw(float dt);
        void drawPreview(float dt);
        [[nodiscard]] virtual bool canWorkWith(BaseComponent* component) const = 0;
        [[nodiscard]] bool isDirectWorkingMatchWith(const BaseComponent* component) const;

        [[nodiscard]] virtual StringAtom getProcessedAssetType() const = 0;

    protected:
        virtual void onDraw(float dt) = 0;
        /// Draws into the preview pane of the window. Most components have nothing to show there.
        virtual void onDrawPreview(float dt) {}
        virtual void onApplyAssetData(const nlohmann::json& json) = 0;

        void makeParentDirty();
        [[nodiscard]] BaseComponent* getTargetComponent();
        [[nodiscard]] const BaseComponent* getTargetComponent() const;
        [[nodiscard]] NXECSAsset getTargetAsset();

    protected:
        DelegateSubscriberPoolGuard _subscriptionPool;
    };

    CLASS();
    class NxECSBasedEditorEWC : public NxEditorBaseEditorEWC
    {
        ECS_DECL_NO_CNSTR(NxECSBasedEditorEWC, NX::NxEditorBaseEditorEWC);

    public:
        explicit NxECSBasedEditorEWC(const StringAtom& name = ""_atom);

        [[nodiscard]] BaseComponent* getTargetComponent() noexcept;
        [[nodiscard]] const BaseComponent* getTargetComponent() const noexcept;

        [[nodiscard]] NXECSAsset getTargetAsset();
        [[nodiscard]] const NXECSAsset getTargetAsset() const;

        [[nodiscard]] bool hasTarget() const noexcept { return _targetComponent && _targetAsset; }

    protected:
        void onInitialize() override;
        void onOpen() override;
        void onDrawProperties() override;
        void onDrawPreview() override;
        void onDrawTree() override;
        void onDiscardChanges() override;
        void onTreeContextMenuBehavior() override;
        void onSave() override;
        void updateGuiBasedOnAsset() override;
        void onUpdate() override;

        bool onOpenFromPath(const std::filesystem::path& path) override;
        void onClose() override;

        void drawTreeNode(BaseComponent* comp, int& id);
        void disableAllAdapters();

        void reset();
        void setup();

        void removeCurrentComponent(BaseComponent* component);

        /// Opens the pop-up that picks a new component for `parent`.
        void pickNewComponentFor(BaseComponent::Ptr parent);

    protected:
        /// Shortcuts of this window; enabled only while the window is focused.
        InputController::Ptr _inputController;

        Gui::VerticalLayout _headerLayout;
        Gui::LabelRow<Gui::TextInput>* _logicalPath = nullptr;
        Gui::LabelRow<Gui::TextInput>* _assetType = nullptr;

        /// Every FIELD() of the selected component, generated; edits mark the asset dirty.
        Gui::PropertyGrid::Ptr _propertyGrid;

        NXECSAsset _targetAsset;
        BaseComponent::Ptr _targetComponent = nullptr;
    };

} // namespace NX

#include "NxECSBasedEditor.generated.h" // added by the code generator. Better don't move it.
