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

#include "NxWorld/Animations/FrameByFrame/FrameByFrameAnimation.h"

#include <array>
#include <functional>

namespace NX::Animation
{
    class FrameByFrameAnimator;
}

namespace NX
{
    class FrameByFrameAnimationEditor
    {
    public:
        struct PreviewState
        {
            std::size_t frame = 0;
            float timer = 0.f;
        };

        using SaveCallback = std::function<void()>;

        void create(NX::Animation::FrameByFrameAnimator* animator);
        void edit(NX::Animation::FrameByFrameAnimator* animator, const StringAtom& name);
        void draw(float dt, const SaveCallback& onSave);

        /// Plays the animation on and returns the frame to show; nullptr if it has no frames.
        [[nodiscard]] static const NX::Animation::Frame* advancePreview(
            const NX::Animation::FrameByFrameAnimation& animation, float dt, PreviewState& state);
        static void drawPreview(const NX::Animation::FrameByFrameAnimation& animation, float dt,
                                glm::vec2 size, PreviewState& state);

    private:
        void copyDraftToBuffers();
        void applyBuffersToDraft();
        [[nodiscard]] std::vector<StringAtom> drawAtlasSelector();
        void drawBaseRegionSelector(const std::vector<StringAtom>& regionNames);
        void drawEditorContent(float dt, const std::vector<StringAtom>& regionNames);
        void drawFrames();
        void drawNamedFrames(const std::vector<StringAtom>& regionNames);
        void drawSpriteSheet();
        void drawFooter(const std::vector<StringAtom>& regionNames, const SaveCallback& onSave);
        void save(const SaveCallback& onSave);
        [[nodiscard]] bool hasMissingUvBase(const std::vector<StringAtom>& regionNames) const;
        [[nodiscard]] bool hasNameConflict() const;

    private:
        NX::Animation::FrameByFrameAnimator* _animator = nullptr;
        NX::Animation::FrameByFrameAnimation _draft;
        StringAtom _editedName;
        bool _isOpen = false;
        bool _isCreating = false;

        std::array<char, 128> _name{};
        std::array<char, 256> _atlas{};
        std::array<char, 256> _texture{};
        std::array<char, 256> _frameTexture{};
        float _fps = 10.f;
        bool _loop = true;
        int _sheetColumns = 1;
        int _sheetRows = 1;
        int _sheetSelectedRow = 1;
        PreviewState _preview;
    };
} // namespace NX
