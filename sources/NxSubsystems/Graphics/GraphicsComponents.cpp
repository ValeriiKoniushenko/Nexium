// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "GraphicsComponents.h"

namespace NX
{
    R_FRIEND_IMPL(BaseTextureGraphicsData);
    R_FRIEND_IMPL(InterleavedGraphicsData);
    R_FRIEND_IMPL(SeparTextureGraphicsData);

    // ╔════════════════════════════════════════════════════════╗
    // ║                                                        ║
    // ║     ╔╗ ┌─┐┌─┐┌─┐╔═╗┬─┐┌─┐┌─┐┬ ┬┬┌─┐┌─┐╔╦╗┌─┐┌┬┐┌─┐     ║
    // ║     ╠╩╗├─┤└─┐├┤ ║ ╦├┬┘├─┤├─┘├─┤││  └─┐ ║║├─┤ │ ├─┤     ║
    // ║     ╚═╝┴ ┴└─┘└─┘╚═╝┴└─┴ ┴┴  ┴ ┴┴└─┘└─┘═╩╝┴ ┴ ┴ ┴ ┴     ║
    // ║                                                        ║
    // ╚════════════════════════════════════════════════════════╝
    nlohmann::json BaseGraphicsData::serialize() const
    {
        return R<BaseGraphicsData>::Serialize<RJsonResourceStream>(*this).getData();
    }

    void BaseGraphicsData::deserialize(RResourceStream<RJsonResourceStream>& stream)
    {
        R<BaseGraphicsData>::Deserialize(stream, *this);
    }

    void BaseGraphicsData::clear()
    {
        privateClear();
    }

    void BaseGraphicsData::privateClear()
    {
        if (_ebo != 0)
        {
            glDeleteBuffers(1, &_ebo);
            _ebo = 0;
        }
        if (_vbo != 0)
        {
            glDeleteBuffers(1, &_vbo);
            _vbo = 0;
        }
        if (_vao != 0)
        {
            glDeleteVertexArrays(1, &_vao);
            _vao = 0;
        }
        _shader = nullptr;
        _explicitVertexCount.reset();
        _vertexBytes = 0;
        _vertexStride = 0;
        _indexCount = 0;
    }

    Core::StringAtom BaseGraphicsData::getCacheHash() const
    {
        return "BaseGraphicsData"_atom;
    }

    BaseGraphicsData::~BaseGraphicsData()
    {
        privateClear();
    }

    BaseGraphicsData::BaseGraphicsData(BaseGraphicsData&& other) noexcept
        : _shader(other._shader),
          _drawModifiers(std::move(other._drawModifiers)),
          _explicitVertexCount(other._explicitVertexCount),
          _vertexBytes(other._vertexBytes),
          _vertexStride(other._vertexStride),
          _indexCount(other._indexCount),
          _vbo(other._vbo),
          _ebo(other._ebo),
          _vao(other._vao)

    {
        other._shader = nullptr;
        other._explicitVertexCount.reset();
        other._vertexBytes = 0;
        other._vertexStride = 0;
        other._indexCount = 0;
        other._vbo = 0;
        other._ebo = 0;
        other._vao = 0;
    }

    BaseGraphicsData& BaseGraphicsData::operator=(BaseGraphicsData&& other) noexcept
    {
        if (this == &other) [[unlikely]]
        {
            return *this;
        }

        BaseGraphicsData tmp(std::move(other));
        swap(*this, tmp);
        return *this;
    }

    void BaseGraphicsData::generate()
    {
        if (_vao == 0)
        {
            glGenVertexArrays(1, &_vao);
        }
        if (_vbo == 0)
        {
            glGenBuffers(1, &_vbo);
        }
        if (_ebo == 0)
        {
            glGenBuffers(1, &_ebo);
        }
    }

    void BaseGraphicsData::setVertexSubBuffer(std::size_t offset, const std::vector<float>& data)
    {
        if (Verify(_vbo != 0 && _vao != 0)) [[likely]]
        {
            bindVAO();
            bindVBO();
            glBufferSubData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(offset),
                            static_cast<GLsizeiptr>(sizeof(float) * data.size()), data.data());
        }
    }

    void BaseGraphicsData::setVertexBuffer(const std::vector<float>& data, GLenum usage)
    {
        if (Verify(_vbo != 0 && _vao != 0)) [[likely]]
        {
            bindVAO();
            bindVBO();
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(sizeof(float) * data.size()),
                         data.data(), usage);
            _vertexBytes = sizeof(float) * data.size();
            _explicitVertexCount.reset();
        }
    }

    void BaseGraphicsData::reserveVertexBuffer(std::size_t bytes,
                                               GLenum usage /*  = GL_STATIC_DRAW */)
    {
        if (Verify(_vbo != 0 && _vao != 0)) [[likely]]
        {
            bindVAO();
            bindVBO();
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(bytes), nullptr, usage);
            _vertexBytes = 0;
            _explicitVertexCount.reset();
        }
    }

    void BaseGraphicsData::setIndexBuffer(const std::vector<GLuint>& data, GLenum usage)
    {
        if (Verify(_ebo != 0 && _vao != 0)) [[likely]]
        {
            bindVAO();
            bindEBO();
            glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                         static_cast<GLsizeiptr>(sizeof(GLuint) * data.size()), data.data(), usage);
            _indexCount = static_cast<GLsizei>(data.size());
        }
    }

    GLsizei BaseGraphicsData::getVertexCount() const noexcept
    {
        if (_explicitVertexCount)
        {
            return *_explicitVertexCount;
        }

        return _vertexStride > 0
                   ? static_cast<GLsizei>(_vertexBytes / static_cast<std::size_t>(_vertexStride))
                   : 0;
    }

    void BaseGraphicsData::setShader(ShaderProgram* sp, bool ignoreVertexAttribSetup /* = false*/)
    {
        _shader = sp;

        Assert(_vao != 0);
        if (!ignoreVertexAttribSetup && _vao != 0)
        {
            bindAllBuffers();
            _shader->callSetEvent(ShaderProgram::Event::OnSetVertexBuffer);
            // Only the shader knows its vertex layout, and every layout has a position at 0.
            glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_STRIDE, &_vertexStride);
        }
    }

    void BaseGraphicsData::directDraw(GLenum drawMode, GLenum bindTextureType, GLenum textureIndex)
    {
        if (!isValid()) [[unlikely]]
        {
            Assert("Can't draw graphic component. It wasn't configured.");
            return;
        }

        for (auto [val, mod] : _drawModifiers)
        {
            if (mod == Modifier::Enable)
            {
                glEnable(static_cast<GLenum>(val));
            }
            else if (mod == Modifier::Disable)
            {
                glDisable(static_cast<GLenum>(val));
            }
        }

        getShader()->use();
        bindAllBuffers();

        onBindBuffers(bindTextureType, textureIndex);

        if (_indexCount > 0)
        {
            glDrawElements(drawMode, _indexCount, GL_UNSIGNED_INT, nullptr);
        }
        else
        {
            glDrawArrays(drawMode, 0, getVertexCount());
        }

        for (auto [val, mod] : _drawModifiers)
        {
            if (mod == Modifier::Disable)
            {
                glEnable(static_cast<GLenum>(val));
            }
            else if (mod == Modifier::Enable)
            {
                glDisable(static_cast<GLenum>(val));
            }
        }
    }

    void BaseGraphicsData::setDrawModifiers(std::vector<ModifierParam>&& values)
    {
#if defined(NEXIUM_DEBUG)
        std::map<GLenum, int> map;

        for (auto& [value, modifier] : values)
        {
            map[static_cast<GLenum>(value)]++;
            Assert(map[static_cast<GLenum>(value)] == 1, "The same modifier was added twice.");
        }
#endif

        _drawModifiers = std::move(values);
    }

    void BaseGraphicsData::setDrawModifiers(const std::vector<ModifierParam>& values)
    {
#if defined(NEXIUM_DEBUG)
        std::map<GLenum, int> map;

        for (const auto& [value, modifier] : values)
        {
            map[static_cast<GLenum>(value)]++;
            Assert(map[static_cast<GLenum>(value)] == 1, "The same modifier was added twice.");
        }
#endif

        _drawModifiers = values;
    }

    void BaseGraphicsData::addDrawModifiers(ModifiedValue value, Modifier mod)
    {
        if (getDrawModifier(value) != Modifier::None)
        {
            return;
        }

        _drawModifiers.emplace_back(value, mod);
    }

    BaseGraphicsData::Modifier BaseGraphicsData::getDrawModifier(ModifiedValue value)
    {
        const auto it = std::ranges::find_if(_drawModifiers,
                                             [value](auto pair) { return pair.value == value; });

        if (it != _drawModifiers.end())
        {
            return it->modifier;
        }

        return Modifier::None;
    }

    // ╔══════════════════════════════════════════════════════════════════════════════╗
    // ║                                                                              ║
    // ║     ╔╗ ┌─┐┌─┐┌─┐╔╦╗┌─┐─┐ ┬┌┬┐┬ ┬┬─┐┌─┐╔═╗┬─┐┌─┐┌─┐┬ ┬┬┌─┐┌─┐╔╦╗┌─┐┌┬┐┌─┐     ║
    // ║     ╠╩╗├─┤└─┐├┤  ║ ├┤ ┌┴┬┘ │ │ │├┬┘├┤ ║ ╦├┬┘├─┤├─┘├─┤││  └─┐ ║║├─┤ │ ├─┤     ║
    // ║     ╚═╝┴ ┴└─┘└─┘ ╩ └─┘┴ └─ ┴ └─┘┴└─└─┘╚═╝┴└─┴ ┴┴  ┴ ┴┴└─┘└─┘═╩╝┴ ┴ ┴ ┴ ┴     ║
    // ║                                                                              ║
    // ╚══════════════════════════════════════════════════════════════════════════════╝

    BaseTextureGraphicsData::~BaseTextureGraphicsData()
    {
        privateClear();
    }

    BaseTextureGraphicsData::BaseTextureGraphicsData(BaseTextureGraphicsData&& other) noexcept
        : BaseGraphicsData(std::move(static_cast<BaseGraphicsData&>(other))),
          _texture(other._texture)
    {
        other._texture = 0;
    }

    BaseTextureGraphicsData& BaseTextureGraphicsData::operator=(
        BaseTextureGraphicsData&& other) noexcept
    {
        if (this == &other) [[unlikely]]
        {
            return *this;
        }

        BaseTextureGraphicsData tmp(std::move(other));
        swap(*this, tmp);
        return *this;
    }

    void BaseTextureGraphicsData::generate()
    {
        BaseGraphicsData::generate();
        if (_texture == 0)
        {
            glGenTextures(1, &_texture);
        }
    }

    Core::StringAtom BaseTextureGraphicsData::getCacheHash() const
    {
        return "BaseTextureGraphicsData"_atom;
    }

    void BaseTextureGraphicsData::setTexture2D(const unsigned char* data, uint32_t width,
                                               uint32_t height, int channelsCount)
    {
        if (Verify(data && getEboId() != 0 && getVaoId() != 0 && _texture != 0)) [[likely]]
        {
            if (!Verify(channelsCount >= 3 && channelsCount <= 4, "Impossible count of channels"))
            {
                return;
            }

            bindVAO();
            bindTexture();

            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

            const GLint format = (channelsCount == 4) ? GL_RGBA : GL_RGB;
            const GLint internalFormat = (channelsCount == 4) ? GL_RGBA8 : GL_RGB8;

            glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, static_cast<GLsizei>(width),
                         static_cast<GLsizei>(height), 0, format, GL_UNSIGNED_BYTE, data);
            glGenerateMipmap(GL_TEXTURE_2D);

            glBindTexture(GL_TEXTURE_2D, 0);
        }
    }

    void BaseTextureGraphicsData::clear()
    {
        BaseGraphicsData::clear();
        privateClear();
    }
    void BaseTextureGraphicsData::onBindBuffers(GLenum bindTextureType, GLenum textureIndex)
    {
        // glActiveTexture(GL_TEXTURE0 + textureIndex);
        // bindTexture();
    }

    void BaseTextureGraphicsData::privateClear()
    {
        if (_texture != 0)
        {
            glDeleteTextures(1, &_texture);
            _texture = 0;
        }
    }

    // ╔════════════════════════════════════════════════════════════════════════════╗
    // ║                                                                            ║
    // ║     ╦┌┐┌┌┬┐┌─┐┬─┐┬  ┌─┐┌─┐┬  ┬┌─┐┌┬┐╔═╗┬─┐┌─┐┌─┐┬ ┬┬┌─┐┌─┐╔╦╗┌─┐┌┬┐┌─┐     ║
    // ║     ║│││ │ ├┤ ├┬┘│  ├┤ ├─┤└┐┌┘├┤  ││║ ╦├┬┘├─┤├─┘├─┤││  └─┐ ║║├─┤ │ ├─┤     ║
    // ║     ╩┘└┘ ┴ └─┘┴└─┴─┘└─┘┴ ┴ └┘ └─┘─┴┘╚═╝┴└─┴ ┴┴  ┴ ┴┴└─┘└─┘═╩╝┴ ┴ ┴ ┴ ┴     ║
    // ║                                                                            ║
    // ╚════════════════════════════════════════════════════════════════════════════╝
    Core::StringAtom InterleavedGraphicsData::getCacheHash() const
    {
        return "InterleavedGraphicsData"_atom;
    }

    // ╔═════════════════════════════════════════════════════════════════════════════════╗
    // ║                                                                                 ║
    // ║     ╔═╗┌─┐┌─┐┌─┐┬─┐╔╦╗┌─┐─┐ ┬┌┬┐┬ ┬┬─┐┌─┐╔═╗┬─┐┌─┐┌─┐┬ ┬┬┌─┐┌─┐╔╦╗┌─┐┌┬┐┌─┐     ║
    // ║     ╚═╗├┤ ├─┘├─┤├┬┘ ║ ├┤ ┌┴┬┘ │ │ │├┬┘├┤ ║ ╦├┬┘├─┤├─┘├─┤││  └─┐ ║║├─┤ │ ├─┤     ║
    // ║     ╚═╝└─┘┴  ┴ ┴┴└─ ╩ └─┘┴ └─ ┴ └─┘┴└─└─┘╚═╝┴└─┴ ┴┴  ┴ ┴┴└─┘└─┘═╩╝┴ ┴ ┴ ┴ ┴     ║
    // ║                                                                                 ║
    // ╚═════════════════════════════════════════════════════════════════════════════════╝
    SeparTextureGraphicsData::~SeparTextureGraphicsData()
    {
        privateClear();
    }

    SeparTextureGraphicsData::SeparTextureGraphicsData(SeparTextureGraphicsData&& other) noexcept
        : BaseTextureGraphicsData(std::move(static_cast<BaseTextureGraphicsData&>(other))),
          _textureVbo(other._textureVbo)
    {
        other._textureVbo = 0;
    }

    SeparTextureGraphicsData& SeparTextureGraphicsData::operator=(
        SeparTextureGraphicsData&& other) noexcept
    {
        if (this == &other) [[unlikely]]
        {
            return *this;
        }

        SeparTextureGraphicsData tmp(std::move(other));
        swap(*this, tmp);
        return *this;
    }

    void SeparTextureGraphicsData::generate()
    {
        BaseTextureGraphicsData::generate();
        if (_textureVbo == 0)
        {
            glGenBuffers(1, &_textureVbo);
        }
    }

    void SeparTextureGraphicsData::clear()
    {
        BaseTextureGraphicsData::clear();
        privateClear();
    }

    bool SeparTextureGraphicsData::isValid() const noexcept
    {
        return BaseTextureGraphicsData::isValid() && _textureVbo != 0;
    }

    void SeparTextureGraphicsData::setTextureVertexBuffer(const std::vector<float>& data,
                                                          GLenum usage)
    {
        if (Verify(_textureVbo != 0 && getVaoId() != 0)) [[likely]]
        {
            bindVAO();
            bindTextureVBO();
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(sizeof(float) * data.size()),
                         data.data(), usage);
        }
    }

    Core::StringAtom SeparTextureGraphicsData::getCacheHash() const
    {
        return "SeparTextureGraphicsData"_atom;
    }

    void SeparTextureGraphicsData::privateClear()
    {
        if (_textureVbo != 0)
        {
            glDeleteBuffers(1, &_textureVbo);
            _textureVbo = 0;
        }
    }

    // ╔════════════════════════════╗
    // ║                            ║
    // ║     ╔═╗┬  ┌─┐┌┐ ┌─┐┬       ║
    // ║     ║ ╦│  │ │├┴┐├─┤│       ║
    // ║     ╚═╝┴─┘└─┘└─┘┴ ┴┴─┘     ║
    // ║                            ║
    // ╚════════════════════════════╝
    void to_json(nlohmann::json& j, const NX::BaseGraphicsData::ModifierParam& v)
    {
        j["modifier"] = R<BaseGraphicsData::Modifier>::ToString(v.modifier);
        j["value"] = R<BaseGraphicsData::ModifiedValue>::ToString(v.value);
    }

    void from_json(const nlohmann::json& j, NX::BaseGraphicsData::ModifierParam& v)
    {
        v.modifier = R<BaseGraphicsData::Modifier>::FromString(j["modifier"].get<std::string>())
                         .value_or(BaseGraphicsData::Modifier::None);
        v.value = R<BaseGraphicsData::ModifiedValue>::FromString(j["value"].get<std::string>())
                      .value_or(BaseGraphicsData::ModifiedValue::None);
    }

} // namespace NX
