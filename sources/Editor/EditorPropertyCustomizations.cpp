// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "EditorPropertyCustomizations.h"

#include "Editor/EditorIntegration.h"
#include "Editor/GuiComponents/Button.h"
#include "Editor/GuiComponents/CheckBox.h"
#include "Editor/GuiComponents/EnumInputs.h"
#include "Editor/GuiComponents/Image.h"
#include "Editor/GuiComponents/Input.h"
#include "Editor/GuiComponents/PropertyCustomization.h"
#include "Editor/GuiComponents/PropertyGrid.h"
#include "Editor/IconsFontAwesome.h"
#include "Editor/ToastNotifications.h"
#include "Editor/Windows/Scenes/SceneTreeWindow.h"
#include "NxFundamental/TextureAtlas/TextureAtlas.h"
#include "NxFundamental/Transformable.h"
#include "NxFundamental/Utils/Stringifier.h"
#include "NxSubsystems/AssetsManager/AssetsManager.h"
#include "NxSubsystems/Graphics/GraphicsComponents.h"
#include "NxWorld/Animations/FrameByFrame/FrameByFrameAnimator.h"
#include "NxWorld/Entities/Camera/Camera.h"
#include "NxWorld/Framework/GameInstance.h"
#include "NxWorld/Framework/GameInstanceAccess.h"
#include "NxWorld/Framework/World.h"
#include "NxWorld/Scene/LightningProps.h"
#include "NxWorld/Scene/Scene.h"
#include "NxWorld/Scene/SceneManager.h"
#include "NxWorld/Scene/SceneObjects/Rectangle/Rectangle.h"
#include "NxWorld/Scene/SceneObjects/Rectangle/RectangleAnimated.h"
#include "NxWorld/Scene/SceneObjects/Spectator/Spectator.h"

#include <algorithm>
#include <format>
#include <string>
#include <tuple>
#include <vector>

namespace NX
{
    namespace
    {
        using Gui::ChoiceRequest;
        using Gui::CustomRowContext;
        using Gui::PropertyEditorContext;
        using SceneObj::Rectangle;
        using SceneObj::RectangleAnimated;

        constexpr std::string_view ComponentData = "Component data";
        constexpr std::string_view Rendering = "Rendering";

        /// The callback lives as long as the widget that owns the delegate.
        template<class DelegatePtr, class F>
        void Listen(DelegatePtr& delegate, F&& callback)
        {
            std::ignore = delegate->subscribeAndGetID(std::forward<F>(callback));
        }

        [[nodiscard]] Core::StringAtom NameAndType(const BaseComponent& component)
        {
            return Core::StringAtom(std::format("{} ({})",
                                                component.getComponentName().toStdStringView(),
                                                component.getComponentType().toStdStringView()));
        }

        // ===================== Components =====================

        /// Two objects of a scene can't have the same name; an asset has nothing to clash with.
        void RenameSceneObject(BaseComponent& component, const Core::StringAtom& name)
        {
            if (auto* scene = GetGameScene())
            {
                scene->tryRenameSceneObject(&component, name);
            }
        }

        void CustomizeComponents(Gui::PropertyCustomizations& customizations, PanelKind kind)
        {
            customizations.For<AbstractComponent>().section("General");
            customizations.For<BaseComponent>()
                .section("General")
                .computed<Core::StringAtom>("parent", "Parent",
                                            [](BaseComponent& component)
                                            {
                                                return component.hasParent()
                                                           ? NameAndType(*component.getParent())
                                                           : Core::StringAtom(
                                                                 Stringify::gcDefaultNoneString);
                                            },
                                            { .category = ComponentData })
                .computed<std::size_t>(
                    "childrenCount", "Children count", [](BaseComponent& component)
                    { return component.getChildrenCount(); }, { .category = ComponentData })
                .computed<bool>("isInitialized", "Is initialized",
                                [](BaseComponent& component) { return component.isInitialized(); },
                                { .category = ComponentData })
                .order({ "parent", "childrenCount", "_children", "isInitialized" });

            if (kind == PanelKind::SceneObject)
            {
                customizations.For<BaseComponent>()
                    .hide("_name")
                    .property<Core::StringAtom>(
                        "name", "Name", [](BaseComponent& component)
                        { return component.getComponentName(); }, &RenameSceneObject)
                    .order({ "name", "parent", "childrenCount", "_children", "isInitialized" });
            }

            customizations.For<Transformable>().section("Transform");
            customizations.For<RawBackend::IDrawable>().section(Rendering);
        }

        // ===================== Cameras =====================

        void CustomizeCameras(Gui::PropertyCustomizations& customizations)
        {
            customizations.For<BaseCamera>().section("Camera");
            customizations.For<OrthographicCamera>().section("Camera");
            customizations.For<PerspectiveCamera>()
                .section("Camera")
                .computed<Core::FSize2>("outputSize", "Output size",
                                        [](PerspectiveCamera& camera)
                                        {
                                            // The render size needs a running game.
                                            return gGameInstance ? camera.getOutputFrameSize()
                                                                 : Core::FSize2(0.f);
                                        })
                .order({ "_fov", "_aspect", "outputSize" });
        }

        // ===================== Rectangles =====================

        [[nodiscard]] const TextureAtlas* FindAtlas(const Core::StringAtom& name)
        {
            const auto* assets = GetAssetsManager();
            return assets ? assets->findAtlas(name) : nullptr;
        }

        /// Keeps the texture when the new atlas has one of that name.
        void ReplaceMissingTexture(Rectangle& rectangle)
        {
            const auto* atlas = FindAtlas(rectangle.getAtlasName());
            const auto textures
                = atlas ? atlas->getRectsAsVector() : std::vector<Core::StringAtom>{};
            if (!textures.empty() && !std::ranges::contains(textures, rectangle.getTextureName()))
            {
                rectangle.setTexture(textures.front());
            }
        }

        /// A played animation sets the atlas and the texture on every tick.
        [[nodiscard]] bool IsTextureChosenByHand(const Rectangle& rectangle)
        {
            const auto* animated = dynamic_cast<const RectangleAnimated*>(&rectangle);
            return !animated || !animated->getPlayedAnimation();
        }

        void BuildPreviewRow(CustomRowContext& context)
        {
            auto* image = context.row.addChildComponent<Gui::Image>();
            context.row.setPull(
                [image, owner = context.owner]
                {
                    image->resetTexture();
                    const auto* rectangle = static_cast<const Rectangle*>(owner());
                    if (!rectangle)
                    {
                        return;
                    }
                    constexpr float previewSize = 96.f;
                    image->setSize(Gui::Image::FitSize(
                        glm::vec2(previewSize), glm::abs(rectangle->getDrawRectSize().toGlm())));
                    if (const auto* atlas = FindAtlas(rectangle->getAtlasName()))
                    {
                        image->setAtlasTexture(*atlas, rectangle->getTextureName(),
                                               rectangle->getTextureUVOffset(),
                                               rectangle->getTextureUVSize());
                    }
                });
        }

        [[nodiscard]] const Animation::FrameByFrameAnimator* AnimatorOf(
            const RectangleAnimated& rectangle)
        {
            return rectangle.findFirstChildOf<Animation::FrameByFrameAnimator>();
        }

        [[nodiscard]] Animation::FrameByFrameAnimator* AnimatorOf(RectangleAnimated& rectangle)
        {
            return rectangle.findFirstChildOf<Animation::FrameByFrameAnimator>();
        }

        [[nodiscard]] bool HasAnimations(const RectangleAnimated& rectangle)
        {
            const auto* animator = AnimatorOf(rectangle);
            return animator && !animator->getAnimations().empty();
        }

        [[nodiscard]] bool IsAnimated(const RectangleAnimated& rectangle)
        {
            return HasAnimations(rectangle) && rectangle.isAnimationEnabled();
        }

        /// The asset stores which animation is active, a scene object only what it overrides.
        void StartAssetAnimation(RectangleAnimated& rectangle, const Core::StringAtom& name)
        {
            if (auto* animator = AnimatorOf(rectangle))
            {
                animator->startAnimation(name);
            }
        }

        void OverrideAnimation(RectangleAnimated& rectangle, const Core::StringAtom& name)
        {
            const auto* animator = AnimatorOf(rectangle);
            if (const auto* animation = animator ? animator->getAnimation(name) : nullptr)
            {
                rectangle.setAnimationOverride(name, animation->getFPS());
            }
        }

        void CustomizeRectangles(Gui::PropertyCustomizations& customizations,
                                 Gui::PropertyChoices& choices, PanelKind kind)
        {
            const bool isSceneObject = kind == PanelKind::SceneObject;

            customizations.For<Rectangle>()
                .section("Texture")
                .order({ "_atlasName", "_textureNameInAtlas" })
                .afterEdit("_atlasName", &ReplaceMissingTexture)
                .enabledIf("_atlasName", &IsTextureChosenByHand)
                .enabledIf("_textureNameInAtlas", &IsTextureChosenByHand);

            // "Animate" reads as off while there is nothing to animate.
            customizations.For<RectangleAnimated>()
                .section("Animation")
                .hide("_animationEnabled")
                .property<bool>(
                    "animate", "Animate",
                    [](RectangleAnimated& rectangle) { return IsAnimated(rectangle); },
                    [](RectangleAnimated& rectangle, const bool& value)
                    { rectangle.setAnimationEnabled(value); })
                .property<Core::StringAtom>(
                    "animation", "Animation",
                    [](RectangleAnimated& rectangle)
                    {
                        const auto* animator = AnimatorOf(rectangle);
                        return animator ? animator->getActiveAnimationName() : Core::StringAtom{};
                    },
                    isSceneObject ? &OverrideAnimation : &StartAssetAnimation,
                    { .meta = { { "Editor", "AssetRef" }, { "AssetType", "RectangleAnimation" } } })
                .enabledIf("animate", &HasAnimations)
                .enabledIf("animation", &IsAnimated);

            if (isSceneObject)
            {
                // An asset has both elsewhere: the preview pane and the animation editor.
                customizations.For<Rectangle>().customRow("preview", "Preview", &BuildPreviewRow);
                customizations.For<RectangleAnimated>()
                    .property<float>(
                        "animationFps", "Animation FPS",
                        [](RectangleAnimated& rectangle)
                        {
                            const auto* animator = AnimatorOf(rectangle);
                            const auto* animation
                                = animator ? animator->getActiveAnimation() : nullptr;
                            return animation ? animation->getFPS() : 0.f;
                        },
                        [](RectangleAnimated& rectangle, const float& fps)
                        {
                            const auto* animator = AnimatorOf(rectangle);
                            if (animator && animator->getActiveAnimation())
                            {
                                rectangle.setAnimationOverride(animator->getActiveAnimationName(),
                                                               fps);
                            }
                        },
                        { .min = 0.01, .max = 1000.0, .step = 0.25 })
                    .enabledIf("animationFps",
                               [](const RectangleAnimated& rectangle)
                               {
                                   return IsAnimated(rectangle)
                                          && AnimatorOf(rectangle)->getActiveAnimation();
                               });
            }

            // The animation editor section of the asset editor manages the animations.
            customizations.For<Animation::FrameByFrameAnimator>()
                .hide("_animations")
                .readOnly("_currentAnimationName");

            choices.add("RectangleAnimation"_atom,
                        [](const ChoiceRequest& request) -> std::vector<Core::StringAtom>
                        {
                            const auto* rectangle
                                = static_cast<const RectangleAnimated*>(request.owner);
                            const auto* animator = rectangle ? AnimatorOf(*rectangle) : nullptr;
                            return animator ? animator->getAnimationsAsVector()
                                            : std::vector<Core::StringAtom>{};
                        });
        }

        // ===================== Graphics data =====================

        void ModifierParamEditor(PropertyEditorContext& context)
        {
            using Param = BaseGraphicsData::ModifierParam;
            using RawBackend::GL::ModifiedValue;
            auto* enable = context.row.addChildComponent<Gui::CheckBox>();
            auto* value = context.row.addChildComponent<Gui::EnumCombo>();
            value->setFlex(Gui::Flex::FlexWidth);
            value->setOptions(Gui::EnumOptionsOf<ModifiedValue>());

            Listen(enable->onChange,
                   [binding = context.binding](bool isEnabled)
                   {
                       if (const Param* current = binding.get<Param>())
                       {
                           Param next = *current;
                           next.enable = isEnabled;
                           binding.set(next);
                       }
                   });
            Listen(value->onSelect,
                   [binding = context.binding](std::uint64_t bits)
                   {
                       if (const Param* current = binding.get<Param>())
                       {
                           Param next = *current;
                           next.value = static_cast<ModifiedValue>(bits);
                           binding.set(next);
                       }
                   });
            context.row.setPull(
                [enable, value, binding = context.binding]
                {
                    if (const Param* current = binding.get<Param>())
                    {
                        enable->setValue(current->enable);
                        value->setValue(Gui::EnumBits(current->value));
                    }
                });
        }

        void CustomizeGraphics(Gui::PropertyCustomizations& customizations,
                               Gui::PropertyEditors& editors)
        {
            editors.add<BaseGraphicsData::ModifierParam>("Modifier"_atom, &ModifierParamEditor);

            customizations.For<BaseGraphicsData>()
                .section("Graphics")
                .label("_drawModifiers", "Graphic modifier")
                .computed<Core::StringAtom>("shader", "Shader name",
                                            [](BaseGraphicsData& graphics)
                                            {
                                                auto* shader = graphics.getShader();
                                                return shader ? shader->getName()
                                                              : Core::StringAtom(
                                                                    Stringify::gcDefaultNoneString);
                                            })
                .computed<GLuint>("vbo", "VBO ID",
                                  [](BaseGraphicsData& graphics) { return graphics.getVboId(); })
                .computed<GLuint>("vao", "VAO ID",
                                  [](BaseGraphicsData& graphics) { return graphics.getVaoId(); })
                .computed<GLuint>("ebo", "EBO ID",
                                  [](BaseGraphicsData& graphics) { return graphics.getEboId(); })
                .computed<std::uint32_t>("triangles", "Triangles", [](BaseGraphicsData& graphics)
                                         { return graphics.getTriangleCount(); })
                .order({ "triangles", "shader", "vbo", "vao", "ebo" });
            // InterleavedGraphicsData reflects BaseGraphicsData as its direct base, so the texture
            // row is registered for both texture-holding classes.
            customizations.For<BaseTextureGraphicsData>()
                .section("Graphics")
                .computed<GLuint>("texture", "Texture ID", [](BaseTextureGraphicsData& graphics)
                                  { return graphics.getTextureId(); });
            customizations.For<InterleavedGraphicsData>()
                .section("Graphics")
                .computed<GLuint>("texture", "Texture ID", [](InterleavedGraphicsData& graphics)
                                  { return graphics.getTextureId(); });
        }

        // ===================== World =====================

        constexpr float RowButtonWidth = 30.f;

        [[nodiscard]] SceneObject* CurrentSpectator()
        {
            const auto* scene = GetGameScene();
            return scene ? scene->getSpectator() : nullptr;
        }

        void ShowInSceneTree(const SceneObject* object)
        {
            auto* sceneTree = object ? GetEditor()->getWindow<SceneTreeWindowEWC>() : nullptr;
            if (sceneTree)
            {
                sceneTree->highlightSpecificObject(object);
            }
        }

        [[nodiscard]] Gui::TextInput* AddNameField(Gui::PropertyRow& row)
        {
            auto* name = row.addChildComponent<Gui::TextInput>();
            name->setReadOnly(true);
            name->setFlex(Gui::Flex::FlexWidth);
            return name;
        }

        [[nodiscard]] Gui::Button* AddRowButton(Gui::PropertyRow& row, const char* icon)
        {
            auto* button = row.addChildComponent<Gui::Button>(icon);
            button->setWidth(RowButtonWidth);
            return button;
        }

        void ShowName(Gui::TextInput& field, const SceneObject* object)
        {
            std::string text = object ? object->getComponentName().toStdString() : "";
            if (field.getInputtedData() != text)
            {
                field.setInputtedData(std::move(text));
            }
        }

        // Both rows belong to the current scene, not to the world that owns the section.

        void BuildCameraRow(CustomRowContext& context)
        {
            auto* name = AddNameField(context.row);
            auto* change = AddRowButton(context.row, ICON_FA_SUN_O);
            auto* show = AddRowButton(context.row, ICON_FA_EYE);
            auto* reset = AddRowButton(context.row, ICON_FA_UNDO);

            Listen(change->onClick,
                   [] { Editor::NotificationPopUp::Warning("Not implemented").show(); });
            Listen(show->onClick, [] { ShowInSceneTree(GetCurrentCamera()); });
            Listen(reset->onClick, [] { ResetCamera(); });

            context.row.setPull(
                [name, change, show, reset]
                {
                    const auto* camera = GetCurrentCamera();
                    change->disableWidget(!camera);
                    show->disableWidget(!camera);
                    reset->disableWidget(!camera);
                    ShowName(*name, camera);
                });
        }

        void BuildSpectatorRow(CustomRowContext& context)
        {
            auto* name = AddNameField(context.row);
            auto* show = AddRowButton(context.row, ICON_FA_EYE);
            Listen(show->onClick, [] { ShowInSceneTree(CurrentSpectator()); });

            context.row.setPull(
                [name, show]
                {
                    const auto* spectator = CurrentSpectator();
                    show->disableWidget(!spectator);
                    ShowName(*name, spectator);
                });
        }

        void CustomizeWorld(Gui::PropertyCustomizations& customizations)
        {
            customizations.For<World>()
                .section("Global")
                .customRow("camera", "Camera", &BuildCameraRow)
                .customRow("spectator", "Spectator", &BuildSpectatorRow)
                .order({ "camera", "spectator" });
            customizations.For<LightningProps>().section("Lightning");
        }

        // ===================== Asset choices =====================

        void AddAssetChoices(Gui::PropertyChoices& choices)
        {
            choices.add("Atlas"_atom,
                        [](const ChoiceRequest&) -> std::vector<Core::StringAtom>
                        {
                            const auto* assets = GetAssetsManager();
                            return assets ? assets->getAtlasesAsVector()
                                          : std::vector<Core::StringAtom>{};
                        });
            choices.add("AtlasFrame"_atom,
                        [](const ChoiceRequest& request) -> std::vector<Core::StringAtom>
                        {
                            const auto* atlas = FindAtlas(request.dependency);
                            return atlas ? atlas->getRectsAsVector()
                                         : std::vector<Core::StringAtom>{};
                        });
            choices.add("Scene"_atom,
                        [](const ChoiceRequest&) -> std::vector<Core::StringAtom>
                        {
                            std::vector<Core::StringAtom> names;
                            if (const auto* scenes = GetSceneManager())
                            {
                                for (const auto& scene : scenes->getScenes())
                                {
                                    names.push_back(scene->getSceneName());
                                }
                            }
                            return names;
                        });
        }
    } // namespace

    void RegisterEditorPropertyCustomizations(Gui::PropertyCustomizations& customizations,
                                              Gui::PropertyChoices& choices,
                                              Gui::PropertyEditors& editors, PanelKind kind)
    {
        CustomizeComponents(customizations, kind);
        CustomizeCameras(customizations);
        CustomizeRectangles(customizations, choices, kind);
        CustomizeGraphics(customizations, editors);
        CustomizeWorld(customizations);
        AddAssetChoices(choices);
    }

    const Gui::PropertyCustomizations& GetEditorPropertyCustomizations(PanelKind kind)
    {
        static const Gui::PropertyCustomizations sceneObjects = []
        {
            Gui::PropertyCustomizations customizations;
            RegisterEditorPropertyCustomizations(customizations, Gui::PropertyChoices::Global(),
                                                 Gui::PropertyEditors::Global(),
                                                 PanelKind::SceneObject);
            return customizations;
        }();
        static const bool registered = []
        {
            RegisterEditorPropertyCustomizations(Gui::PropertyCustomizations::Global(),
                                                 Gui::PropertyChoices::Global(),
                                                 Gui::PropertyEditors::Global(), PanelKind::Asset);
            return true;
        }();
        std::ignore = registered;
        return kind == PanelKind::SceneObject ? sceneObjects
                                              : Gui::PropertyCustomizations::Global();
    }
} // namespace NX
