// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#pragma once

#include "ImGui/imgui.h"
#include "ImGui/imgui_internal.h"
#include "Platform/Graphics/Graphics.h"

#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace EditorTestUtils
{
    /// Replaces the OpenGL functions that TextureAtlas and Texture call, so an atlas can be packed
    /// and an image loaded without a GL context. Must outlive the atlases and textures.
    class FakeAtlasTexture
    {
    public:
        static constexpr GLuint id = 4321;

        FakeAtlasTexture() = default;
        FakeAtlasTexture(const FakeAtlasTexture&) = delete;
        FakeAtlasTexture& operator=(const FakeAtlasTexture&) = delete;
        FakeAtlasTexture(FakeAtlasTexture&&) = delete;
        FakeAtlasTexture& operator=(FakeAtlasTexture&&) = delete;

        ~FakeAtlasTexture()
        {
            glad_glGenTextures = _genTextures;
            glad_glDeleteTextures = _deleteTextures;
            glad_glBindTexture = _bindTexture;
            glad_glTexImage2D = _texImage2D;
            glad_glTexSubImage2D = _texSubImage2D;
            glad_glTexParameteri = _texParameteri;
            glad_glGenerateMipmap = _generateMipmap;
        }

    private:
        static void APIENTRY genTextures(GLsizei /*count*/, GLuint* ids) { *ids = id; }
        static void APIENTRY deleteTextures(GLsizei /*count*/, const GLuint* /*ids*/) {}
        static void APIENTRY bindTexture(GLenum /*target*/, GLuint /*texture*/) {}
        static void APIENTRY texImage2D(GLenum /*target*/, GLint /*level*/, GLint /*internal*/,
                                        GLsizei /*width*/, GLsizei /*height*/, GLint /*border*/,
                                        GLenum /*format*/, GLenum /*type*/, const void* /*pixels*/)
        {
        }
        static void APIENTRY texSubImage2D(GLenum /*target*/, GLint /*level*/, GLint /*x*/,
                                           GLint /*y*/, GLsizei /*width*/, GLsizei /*height*/,
                                           GLenum /*format*/, GLenum /*type*/,
                                           const void* /*pixels*/)
        {
        }
        static void APIENTRY texParameteri(GLenum /*target*/, GLenum /*name*/, GLint /*value*/) {}
        static void APIENTRY generateMipmap(GLenum /*target*/) {}

        PFNGLGENTEXTURESPROC _genTextures = std::exchange(glad_glGenTextures, &genTextures);
        PFNGLDELETETEXTURESPROC _deleteTextures
            = std::exchange(glad_glDeleteTextures, &deleteTextures);
        PFNGLBINDTEXTUREPROC _bindTexture = std::exchange(glad_glBindTexture, &bindTexture);
        PFNGLTEXIMAGE2DPROC _texImage2D = std::exchange(glad_glTexImage2D, &texImage2D);
        PFNGLTEXSUBIMAGE2DPROC _texSubImage2D = std::exchange(glad_glTexSubImage2D, &texSubImage2D);
        PFNGLTEXPARAMETERIPROC _texParameteri = std::exchange(glad_glTexParameteri, &texParameteri);
        PFNGLGENERATEMIPMAPPROC _generateMipmap
            = std::exchange(glad_glGenerateMipmap, &generateMipmap);
    };

    /// Writes an RGB image. It is a PPM file: the loader goes by the content, not by the extension.
    inline void WriteImage(const std::filesystem::path& path, int width, int height)
    {
        std::ofstream(path, std::ios::binary)
            << "P6\n"
            << width << ' ' << height << "\n255\n"
            << std::string(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3,
                           'x');
    }

    /// Fills a folder with one-pixel images for TextureAtlas::generateTextureAtlas().
    inline void WriteImages(const std::filesystem::path& folder,
                            std::initializer_list<std::string_view> names)
    {
        std::filesystem::create_directories(folder);
        for (const auto& name : names)
        {
            WriteImage(folder / name, 1, 1);
        }
    }

    struct DrawnImage
    {
        glm::vec2 position;
        glm::vec2 size;
        glm::vec2 uvTopLeft;
        glm::vec2 uvBottomRight;
    };

    /// The images with this texture that the windows of the current frame draw.
    [[nodiscard]] inline std::vector<DrawnImage> GetDrawnImages(ImTextureID texture)
    {
        std::vector<DrawnImage> images;
        for (const auto* window : ImGui::GetCurrentContext()->Windows)
        {
            if (!window->Active)
            {
                continue;
            }
            const auto& list = *window->DrawList;
            for (const auto& command : list.CmdBuffer)
            {
                if (command.TexRef.GetTexID() != texture)
                {
                    continue;
                }
                const auto vertex = [&list, &command](unsigned int index) -> const ImDrawVert&
                {
                    const auto i = list.IdxBuffer[static_cast<int>(command.IdxOffset + index)];
                    return list.VtxBuffer[static_cast<int>(command.VtxOffset + i)];
                };
                // Two triangles per image; the first one goes from its top-left corner over the
                // top-right to the bottom-right one.
                for (unsigned int i = 0; i < command.ElemCount; i += 6)
                {
                    const auto& topLeft = vertex(i);
                    const auto& bottomRight = vertex(i + 2);
                    images.push_back({ .position = topLeft.pos,
                                       .size = bottomRight.pos - topLeft.pos,
                                       .uvTopLeft = topLeft.uv,
                                       .uvBottomRight = bottomRight.uv });
                }
            }
        }
        return images;
    }
} // namespace EditorTestUtils
