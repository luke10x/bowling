#pragma once

#include "framework/gl_header.h"
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <vector>

#include "framework/gl_util.h"

struct WaterVertex
{
    glm::vec3 position;
    glm::vec2 uv;
};

struct Water
{
    static const char *WATER_VERTEX_SHADER;
    static const char *WATER_FRAGMENT_SHADER;

    GLuint waterVAO = 0;
    GLuint waterVBO = 0;
    GLuint waterEBO = 0;
    GLuint waterShaderId = 0;
    GLint modelToWorldLoc = -1;
    GLint worldToViewLoc = -1;
    GLint projectionLoc = -1;
    GLint cameraPosLoc = -1;
    GLint timeLoc = -1;
    GLint waterLineYLoc = -1;
    GLsizei indexCount = 0;
    float time = 0.0f;

    std::vector<WaterVertex> vertices;
    std::vector<uint32_t> indices;

    static constexpr int kGridX = 48;
    static constexpr int kGridZ = 128;
    static constexpr float kHalfWidthMeters = 120.0f;
    static constexpr float kNearZ = -50.0f;
    static constexpr float kFarZ = 440.0f;
    void initWater()
    {
        this->time = 0.0f;
        this->loadWaterShader();
        this->buildPlaneMesh();
    }

    void loadWaterShader()
    {
        this->waterShaderId = vtx::createShaderProgram(WATER_VERTEX_SHADER, WATER_FRAGMENT_SHADER);
        this->modelToWorldLoc = glGetUniformLocation(this->waterShaderId, "u_modelToWorld");
        this->worldToViewLoc = glGetUniformLocation(this->waterShaderId, "u_worldToView");
        this->projectionLoc = glGetUniformLocation(this->waterShaderId, "u_projection");
        this->cameraPosLoc = glGetUniformLocation(this->waterShaderId, "u_cameraPos");
        this->timeLoc = glGetUniformLocation(this->waterShaderId, "u_time");
        this->waterLineYLoc = glGetUniformLocation(this->waterShaderId, "u_waterLineY");
    }

    void buildPlaneMesh()
    {
        this->vertices.clear();
        this->indices.clear();
        this->vertices.reserve((kGridX + 1) * (kGridZ + 1));
        this->indices.reserve(kGridX * kGridZ * 6);

        for (int z = 0; z <= kGridZ; ++z)
        {
            const float zT = float(z) / float(kGridZ);
            const float worldZ = glm::mix(kNearZ, kFarZ, zT);
            for (int x = 0; x <= kGridX; ++x)
            {
                const float xT = float(x) / float(kGridX);
                const float worldX = glm::mix(-kHalfWidthMeters, kHalfWidthMeters, xT);
                this->vertices.push_back({
                    glm::vec3(worldX, 0.0f, worldZ),
                    glm::vec2(xT, zT)
                });
            }
        }

        const int stride = kGridX + 1;
        for (int z = 0; z < kGridZ; ++z)
        {
            for (int x = 0; x < kGridX; ++x)
            {
                const uint32_t i0 = uint32_t(z * stride + x);
                const uint32_t i1 = i0 + 1;
                const uint32_t i2 = uint32_t((z + 1) * stride + x);
                const uint32_t i3 = i2 + 1;
                this->indices.push_back(i0);
                this->indices.push_back(i2);
                this->indices.push_back(i1);
                this->indices.push_back(i1);
                this->indices.push_back(i2);
                this->indices.push_back(i3);
            }
        }

        this->indexCount = GLsizei(this->indices.size());

        if (this->waterEBO != 0)
        {
            glDeleteBuffers(1, &this->waterEBO);
            this->waterEBO = 0;
        }
        if (this->waterVBO != 0)
        {
            glDeleteBuffers(1, &this->waterVBO);
            this->waterVBO = 0;
        }
        if (this->waterVAO != 0)
        {
            glDeleteVertexArrays(1, &this->waterVAO);
            this->waterVAO = 0;
        }

        glGenVertexArrays(1, &this->waterVAO);
        glGenBuffers(1, &this->waterVBO);
        glGenBuffers(1, &this->waterEBO);

        glBindVertexArray(this->waterVAO);
        glBindBuffer(GL_ARRAY_BUFFER, this->waterVBO);
        glBufferData(
            GL_ARRAY_BUFFER,
            GLsizeiptr(this->vertices.size() * sizeof(WaterVertex)),
            this->vertices.data(),
            GL_STATIC_DRAW
        );

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, this->waterEBO);
        glBufferData(
            GL_ELEMENT_ARRAY_BUFFER,
            GLsizeiptr(this->indices.size() * sizeof(uint32_t)),
            this->indices.data(),
            GL_STATIC_DRAW
        );

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(WaterVertex), (void *)offsetof(WaterVertex, position));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(WaterVertex), (void *)offsetof(WaterVertex, uv));

        glBindVertexArray(0);
        checkOpenGLError("water plane init");
    }

    void renderWater(
        float deltaTime,
        const glm::mat4 cameraMatrix,
        const glm::mat4 projectionMatrix,
        float,
        float waterLineY)
    {
        this->time += deltaTime * 0.01f;

        const glm::mat4 viewMatrix = glm::inverse(cameraMatrix);
        const glm::vec3 cameraPos = glm::vec3(cameraMatrix[3]);
        glUseProgram(this->waterShaderId);
        glUniformMatrix4fv(this->modelToWorldLoc, 1, GL_FALSE, glm::value_ptr(glm::mat4(1.0f)));
        glUniformMatrix4fv(this->worldToViewLoc, 1, GL_FALSE, glm::value_ptr(viewMatrix));
        glUniformMatrix4fv(this->projectionLoc, 1, GL_FALSE, glm::value_ptr(projectionMatrix));
        glUniform3fv(this->cameraPosLoc, 1, glm::value_ptr(cameraPos));
        glUniform1f(this->timeLoc, this->time);
        glUniform1f(this->waterLineYLoc, waterLineY);

        glBindVertexArray(this->waterVAO);
        glDrawElements(GL_TRIANGLES, this->indexCount, GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }

    void renderExternalMesh(GLuint vao, GLsizei count, const glm::mat4 &modelMatrix,
                            const glm::mat4 &cameraMatrix, const glm::mat4 &projectionMatrix, float waterLineY)
    {
        this->time += 0.00016f;
        const glm::mat4 viewMatrix = glm::inverse(cameraMatrix);
        const glm::vec3 cameraPos = glm::vec3(cameraMatrix[3]);
        glUseProgram(this->waterShaderId);
        glUniformMatrix4fv(this->modelToWorldLoc, 1, GL_FALSE, glm::value_ptr(modelMatrix));
        glUniformMatrix4fv(this->worldToViewLoc, 1, GL_FALSE, glm::value_ptr(viewMatrix));
        glUniformMatrix4fv(this->projectionLoc, 1, GL_FALSE, glm::value_ptr(projectionMatrix));
        glUniform3fv(this->cameraPosLoc, 1, glm::value_ptr(cameraPos));
        glUniform1f(this->timeLoc, this->time);
        glUniform1f(this->waterLineYLoc, waterLineY);
        glBindVertexArray(vao); glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_INT, 0); glBindVertexArray(0);
    }
};

const char *Water::WATER_VERTEX_SHADER = GLSL_VERSION R"(
    precision highp float;

    layout(location = 0) in vec3 a_pos;
    layout(location = 1) in vec2 a_uv;

    uniform mat4 u_worldToView;
    uniform mat4 u_projection;
    uniform mat4 u_modelToWorld;
    uniform float u_time;
    uniform float u_waterLineY;
    uniform vec3 u_cameraPos;

    out vec3 v_worldPos;
    out vec3 v_normal;
    out float v_ripple;
    out float v_fresnel;
    out float v_angleFactor;
    out float v_diffuse;
    out float v_specular;
    out float v_horizonFade;

    float hash12(vec2 p)
    {
        vec3 p3 = fract(vec3(p.xyx) * 0.1031);
        p3 += dot(p3, p3.yzx + 33.33);
        return fract((p3.x + p3.y) * p3.z);
    }

    float valueNoise(vec2 p, out vec2 gradient)
    {
        vec2 i = floor(p);
        vec2 rawF = fract(p);
        vec2 f = rawF * rawF * (3.0 - 2.0 * rawF);
        float a = hash12(i);
        float b = hash12(i + vec2(1.0, 0.0));
        float c = hash12(i + vec2(0.0, 1.0));
        float d = hash12(i + vec2(1.0, 1.0));
        gradient.x = mix(b - a, d - c, f.y) * 6.0 * rawF.x * (1.0 - rawF.x);
        gradient.y = mix(c - a, d - b, f.x) * 6.0 * rawF.y * (1.0 - rawF.y);
        return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
    }

    float waveHeight(vec2 xz, out vec2 gradient)
    {
        float phaseA = xz.x * 0.055 + u_time * 0.42 + xz.y * 0.008;
        float phaseB = xz.y * 0.075 - u_time * 0.34 + xz.x * 0.014;
        float phaseChop = (xz.x + xz.y) * 0.19 + u_time * 0.88;
        float swellA = sin(phaseA);
        float swellB = sin(phaseB);
        float chop = sin(phaseChop);
        vec2 noiseGradient;
        float noise = valueNoise(
            xz * 0.028 + vec2(u_time * 0.021, -u_time * 0.017), noiseGradient) - 0.5;
        gradient = vec2(
            cos(phaseA) * 0.42 * 0.055 + cos(phaseB) * 0.28 * 0.014 +
                cos(phaseChop) * 0.09 * 0.19 + noiseGradient.x * 0.028 * 0.26,
            cos(phaseA) * 0.42 * 0.008 + cos(phaseB) * 0.28 * 0.075 +
                cos(phaseChop) * 0.09 * 0.19 + noiseGradient.y * 0.028 * 0.26
        );
        return swellA * 0.42 + swellB * 0.28 + chop * 0.09 + noise * 0.26;
    }

    void main()
    {
        vec3 basePos = (u_modelToWorld * vec4(a_pos, 1.0)).xyz;
        vec2 xz = basePos.xz;
        float edgeT = clamp(abs(xz.x) / 26.0, 0.0, 1.0);
        float edgeSmooth = edgeT * edgeT * (3.0 - 2.0 * edgeT);
        float waveAmp = mix(0.60, 1.0, edgeSmooth);

        vec2 baseGradient;
        float baseHeight = waveHeight(xz, baseGradient);
        float h = baseHeight * waveAmp;
        float edgeGradient = edgeT > 0.0 && edgeT < 1.0
            ? 0.4 * 6.0 * edgeT * (1.0 - edgeT) / 26.0 * sign(xz.x)
            : 0.0;
        vec2 heightGradient = baseGradient * waveAmp + vec2(baseHeight * edgeGradient, 0.0);
        vec2 rippleNoiseGradient;
        v_ripple = valueNoise(
            xz * 0.05 + vec2(u_time * 0.03, -u_time * 0.02), rippleNoiseGradient);

        vec3 worldPos = vec3(xz.x, u_waterLineY + basePos.y + h, xz.y);
        vec3 normal = normalize(vec3(-heightGradient.x, 1.0, -heightGradient.y));
        vec3 viewDir = normalize(u_cameraPos - worldPos);
        vec3 lightDir = normalize(vec3(-0.25, 0.85, 0.38));
        float fresnelDot = clamp(dot(normal, viewDir), 0.0, 1.0);
        float viewDot = fresnelDot;
        v_fresnel = pow(1.0 - fresnelDot, 2.8);
        float angleBase = clamp(abs(viewDot - 0.707) * 1.414, 0.0, 1.0);
        v_angleFactor = pow(angleBase, 0.06125);
        v_diffuse = clamp(dot(normal, lightDir), 0.0, 1.0);
        v_specular = pow(max(dot(reflect(-lightDir, normal), viewDir), 0.0), 28.0);
        v_horizonFade = smoothstep(140.0, 360.0, worldPos.z);

        v_worldPos = worldPos;
        v_normal = normal;
        gl_Position = u_projection * u_worldToView * vec4(worldPos, 1.0);
    }
)";

const char *Water::WATER_FRAGMENT_SHADER = GLSL_VERSION R"(
    precision highp float;

    in vec3 v_worldPos;
    in vec3 v_normal;
    in float v_ripple;
    in float v_fresnel;
    in float v_angleFactor;
    in float v_diffuse;
    in float v_specular;
    in float v_horizonFade;

    out vec4 FragColor;

    void main()
    {
        // ----- Water color (opaque base) -----
        vec3 deep = vec3(0.02, 0.12, 0.25);
        vec3 mid  = vec3(0.05, 0.24, 0.42);
        vec3 sky  = vec3(0.42, 0.72, 0.96);

        vec3 water = mix(deep, mid, 0.38 + 0.22 * v_diffuse);
        // Reflection also dips slightly at 45° (keeps it consistent)
        water = mix(water, sky, v_fresnel * 0.58 * (0.3 + 0.7 * v_angleFactor));
        water += vec3(0.18, 0.24, 0.30) * v_specular;

        water += vec3(0.03, 0.06, 0.08) * (v_ripple - 0.5);

        // ----- Alpha: transparent only in a narrow band around 45° -----
        float minAlpha = 0.1;        // how clear at 45° (0.0 = fully invisible)
        float alpha = mix(minAlpha, 1.0, v_angleFactor);

        // (Optional) less transparency in the distance
        alpha = mix(alpha, 1.0, v_horizonFade * 0.3);

        alpha = clamp(alpha, 0.0, 1.0);
        FragColor = vec4(water, alpha);
    }
)";
