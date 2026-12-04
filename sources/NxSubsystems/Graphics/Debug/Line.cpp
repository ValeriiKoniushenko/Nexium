// Nexium
// Copyright 2018-2026 Valerii Koniushenko
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0

#include "Line.h"

#include "NxSubsystems/Graphics/GraphicsComponents.h"
#include "NxSubsystems/Graphics/ShaderManager.h"
#include "NxSubsystems/Graphics/ShaderProgram.h"

using namespace NX;
using namespace Core;

namespace
{
    BaseGraphicsData GenerateDefaultLineBaseGraphicsData()
    {
        using namespace Core;

        BaseGraphicsData data;
        data.generate();

        auto* lineShader = GetShaderManager().getShaderProgram("line"_atom);
        if (!lineShader)
        {
            LOG_ASSERT_ERROR_ONCE_P(gGlobalLog, "Can't get shader program 'line'.");
            return {};
        }
        data.setShader(lineShader);

        data.reserveVertexBuffer(sizeof(float) * 3 * 2, GL_STREAM_DRAW);
        data.setVertexCount(2);

        return data;
    }
} // namespace

namespace NX::Debug
{
    void Line::Draw(ShaderProgram* shader, const glm::mat4& projViewMatric, const glm::vec3& start,
                    const glm::vec3& end, float thickness, const NormColor4& color)
    {
        if (!shader) [[likely]]
        {
            LOG_ASSERT_ERROR_ONCE_P(gGlobalLog, "Can't draw a line. Shader is empty.");
            return;
        }

        static BaseGraphicsData gcd = GenerateDefaultLineBaseGraphicsData();

        if (gcd.getShader() != shader)
        {
            gcd.setShader(shader);
        }

        shader->use();
        shader->setUniform("uProjAndView"_atom, projViewMatric);
        shader->setUniform("uColor"_atom, color);

        gcd.setVertexSubBuffer(0, { start.x, start.y, start.z, end.x, end.y, end.z });

        glLineWidth(thickness);
        gcd.directDraw(GL_LINES);
    }

    void Line::Draw(ShaderProgram* shader, const glm::mat4& projViewMatric, glm::vec2 start,
                    glm::vec2 end, float thickness, const NormColor4& color)
    {
        Draw(shader, projViewMatric, glm::vec3(start, 0.f), glm::vec3(end, 0.f), thickness, color);
    }

} // namespace NX::Debug