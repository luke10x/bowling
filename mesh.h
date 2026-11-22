#pragma once

#include <iostream>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "framework/boot.h"
#include "framework/gl_util.h"

#include "assets/api/mesh_data.h"
#include "texture.h"

struct InstanceData
{
    glm::quat instRot; // This might be required to be alligned on its own (I am not sure about that)
    glm::vec3 textureScale;
    glm::vec3 positionOffset;
    glm::vec3 scaleOffset;
    glm::vec2 atlasStart;
    // Pin batching reuses the old padding as RGB tint plus blend amount.
    // Other meshes leave these at zero and keep using the uniform tint.
    float tintR;
    float tintG;
    float tintB;
    float tintMix;
    float _pad5;
};

// useInstanceColorTint() reads these four floats as one vec4 attribute.
static_assert(offsetof(InstanceData, tintMix) ==
              offsetof(InstanceData, tintR) + 3 * sizeof(float));

struct AssetMesh
{
    MeshData meshData;

    GLuint meshVAO = 0;
    GLuint meshVBO = 0;
    GLuint meshEBO = 0;
    GLuint instanceVBO = 0;
    int indexCount = 0;
    size_t instanceCapacity = 0;

    std::vector<InstanceData> instanceData;

    void releaseGpu();
    void sendMeshDataToGpu(MeshData *meshData);

    void sendInstanceDataToGpu();
    void useInstanceColorTint();
};

// A second draw stream for an AssetMesh: geometry stays shared, while the
// instance attributes live in their own VAO/VBO. The source mesh's identity
// instance remains available for ordinary single-mesh draws.
struct MeshInstanceBatch
{
    GLuint vao = 0;
    GLuint instanceVBO = 0;
    GLuint sourceVBO = 0;
    GLuint sourceEBO = 0;
    size_t capacity = 0;
    GLsizei count = 0;

    void releaseGpu();
    void upload(const AssetMesh &source, const std::vector<InstanceData> &instances);
};

void MeshInstanceBatch::releaseGpu()
{
    if (vao != 0)
        glDeleteVertexArrays(1, &vao);
    if (instanceVBO != 0)
        glDeleteBuffers(1, &instanceVBO);
    vao = instanceVBO = sourceVBO = sourceEBO = 0;
    capacity = 0;
    count = 0;
}

void MeshInstanceBatch::upload(const AssetMesh &source, const std::vector<InstanceData> &instances)
{
    count = static_cast<GLsizei>(instances.size());
    if (count == 0 || source.meshVBO == 0 || source.meshEBO == 0)
        return;

    // Rebuild only when the source geometry was recreated. VAOs retain their
    // vertex and index buffer bindings, so each batch can keep its own VBO.
    if (vao == 0 || sourceVBO != source.meshVBO || sourceEBO != source.meshEBO)
    {
        releaseGpu();
        sourceVBO = source.meshVBO;
        sourceEBO = source.meshEBO;
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, sourceVBO);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sourceEBO);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, position));
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, color));
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, texCoords));
        glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, normal));
        glVertexAttribIPointer(4, 4, GL_INT, sizeof(Vertex), (void *)offsetof(Vertex, bones));
        glVertexAttribPointer(5, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, weights));
        for (GLuint attribute = 0; attribute < 6; ++attribute)
            glEnableVertexAttribArray(attribute);

        glGenBuffers(1, &instanceVBO);
        glBindBuffer(GL_ARRAY_BUFFER, instanceVBO);
        glVertexAttribPointer(6, 3, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void *)offsetof(InstanceData, positionOffset));
        glVertexAttribPointer(7, 3, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void *)offsetof(InstanceData, scaleOffset));
        glVertexAttribPointer(8, 2, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void *)offsetof(InstanceData, atlasStart));
        glVertexAttribPointer(9, 4, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void *)offsetof(InstanceData, instRot));
        glVertexAttribPointer(10, 3, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void *)offsetof(InstanceData, textureScale));
        for (GLuint attribute = 6; attribute <= 10; ++attribute)
        {
            glEnableVertexAttribArray(attribute);
            glVertexAttribDivisor(attribute, 1);
        }
        glBindVertexArray(0);
    }

    glBindBuffer(GL_ARRAY_BUFFER, instanceVBO);
    if (instances.size() > capacity)
    {
        capacity = instances.size();
        glBufferData(GL_ARRAY_BUFFER, capacity * sizeof(InstanceData), instances.data(), GL_DYNAMIC_DRAW);
    }
    else
    {
        glBufferSubData(GL_ARRAY_BUFFER, 0, instances.size() * sizeof(InstanceData), instances.data());
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    count = static_cast<GLsizei>(instances.size());
}

void AssetMesh::releaseGpu()
{
    if (this->instanceVBO != 0)
    {
        glDeleteBuffers(1, &this->instanceVBO);
        this->instanceVBO = 0;
    }
    if (this->meshEBO != 0)
    {
        glDeleteBuffers(1, &this->meshEBO);
        this->meshEBO = 0;
    }
    if (this->meshVBO != 0)
    {
        glDeleteBuffers(1, &this->meshVBO);
        this->meshVBO = 0;
    }
    if (this->meshVAO != 0)
    {
        glDeleteVertexArrays(1, &this->meshVAO);
        this->meshVAO = 0;
    }
    this->instanceData.clear();
    this->indexCount = 0;
    this->instanceCapacity = 0;
}

void AssetMesh::sendMeshDataToGpu(MeshData *meshData)
{
    this->releaseGpu();
    this->meshData = *meshData;

    // We use instance rendering, by default is one instance so these will be used
    // (unless the instance data overriden later)
    for (int i = 0; i < 1; i++)
    {
        this->instanceData.push_back({
            glm::quat(1.0f, 0.0f, 0.0f, 0.0f), // instRot
            glm::vec3(1.0f),                   // texture scale
            glm::vec3(0.0f),                   // position offest
            glm::vec3(1.0f),                   // scale offset
            glm::vec2(0.0f),                   //  atlas region
        });
    }
    // this->meshData = /*  copy the param values here and make sure the ownership of underlying texture passed*/
    // need to remember this
    this->indexCount = meshData->indexCount;
    // Even this but maybe TODO think of how can I avoid it

    // Ok, asset imported now just create OpenGL buffers
    // Create VAO
    glGenVertexArrays(1, &this->meshVAO);
    glBindVertexArray(this->meshVAO);

    // Create VBO with vertices
    glGenBuffers(1, &this->meshVBO);
    glBindBuffer(GL_ARRAY_BUFFER, this->meshVBO);
    glBufferData(
        GL_ARRAY_BUFFER,
        meshData->vertexCount * sizeof(Vertex), // all vertices in bytes
        meshData->vertices, GL_STATIC_DRAW);

    // Create EBO with indexes
    glGenBuffers(1, &this->meshEBO);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, this->meshEBO);
    glBufferData(
        GL_ELEMENT_ARRAY_BUFFER, // This is used for EBO
        meshData->indexCount * sizeof(unsigned int), meshData->indices,
        GL_STATIC_DRAW);

    // Links VBO attributes such as coordinates and colors to VAO
    glBindBuffer(GL_ARRAY_BUFFER, this->meshVBO);

    // clang-format off
    // These are the basic
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*) offsetof(Vertex, position));
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*) offsetof(Vertex, color));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*) offsetof(Vertex, texCoords));
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*) offsetof(Vertex, normal));

    // Required for animations
    glVertexAttribIPointer(4, 4, GL_INT,            sizeof(Vertex), (void*) offsetof(Vertex, bones));
    glVertexAttribPointer(5, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*) offsetof(Vertex, weights));
    // clang-format on

    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glEnableVertexAttribArray(3);
    glEnableVertexAttribArray(4);
    glEnableVertexAttribArray(5);

    // Upload instance data:
    glGenBuffers(1, &this->instanceVBO);
    glBindBuffer(GL_ARRAY_BUFFER, this->instanceVBO);
    this->instanceCapacity = std::max<size_t>(100, instanceData.size());
    glBufferData(
        GL_ARRAY_BUFFER,
        this->instanceCapacity * sizeof(InstanceData),
        nullptr,
        GL_DYNAMIC_DRAW
    );
    // Capacity is larger than the live vector. Passing instanceData.data() to
    // glBufferData above makes GL read past the vector on some Android drivers.
    glBufferSubData(GL_ARRAY_BUFFER, 0,
                    instanceData.size() * sizeof(InstanceData), instanceData.data());

    // Position Offset Attribute (layout = 6, updates per instance)
    glEnableVertexAttribArray(6);
    glVertexAttribPointer(6, 3, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void *)offsetof(InstanceData, positionOffset));
    glVertexAttribDivisor(6, 1);

    // Scale Offset Attribute (layout = 7, updates per instance)
    glEnableVertexAttribArray(7);
    glVertexAttribPointer(7, 3, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void *)offsetof(InstanceData, scaleOffset));
    glVertexAttribDivisor(7, 1);

    // Atlas Start Attribute (layout = 8, updates per instance)
    glEnableVertexAttribArray(8);
    glVertexAttribPointer(8, 2, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void *)offsetof(InstanceData, atlasStart));
    glVertexAttribDivisor(8, 1);

    // These are out of order Istorically
    // Atlas Start Attribute (layout = 9, updates per instance)
    glEnableVertexAttribArray(9);
    glVertexAttribPointer(9, 4, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void *)offsetof(InstanceData, instRot));
    glVertexAttribDivisor(9, 1);

    // TODO this is not matching InstanceData order
    glEnableVertexAttribArray(10);
    glVertexAttribPointer(10, 3, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void *)offsetof(InstanceData, textureScale));
    glVertexAttribDivisor(10, 1);

    // Unbind all to prevent accidentally modifying them
    glBindVertexArray(0);                     // VAO
    glBindBuffer(GL_ARRAY_BUFFER, 0);         // VBO
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); // EBO

    // std::string tag = std::string("MeshLoadAsset p=") + path + " m=" + meshName;
    std::string tag = ("Not enough data to set tag");
    // Sorry i had to change this because it used to be in a function that
    // has these params but now i refactored and split the function
    // shit happens
    checkOpenGLError(tag.c_str());
}

void AssetMesh::sendInstanceDataToGpu()
{
    // Re-upload modified instance data
    if (!instanceData.empty())
    {
        glBindBuffer(GL_ARRAY_BUFFER, this->instanceVBO);
        if (instanceData.size() > this->instanceCapacity)
        {
            this->instanceCapacity = instanceData.size();
            glBufferData(
                GL_ARRAY_BUFFER,
                this->instanceCapacity * sizeof(InstanceData),
                instanceData.data(),
                GL_DYNAMIC_DRAW
            );
        }
        else
        {
            glBufferSubData(
                GL_ARRAY_BUFFER,
                0,
                instanceData.size() * sizeof(InstanceData),
                instanceData.data()
            );
        }
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }
}

void AssetMesh::useInstanceColorTint()
{
    // Only the dedicated pin batch VAO opts in. Its vertex-color slot now
    // advances once per instance and reads (tint RGB, blend amount) from the
    // same instance buffer as the transform. The regular pin VAO is untouched.
    glBindVertexArray(this->meshVAO);
    glBindBuffer(GL_ARRAY_BUFFER, this->instanceVBO);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(InstanceData),
                          (void *)offsetof(InstanceData, tintR));
    glVertexAttribDivisor(1, 1);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

struct ShaderProgram
{
    static const char *DEFAULT_VERTEX_SHADER;
    static const char *DEFAULT_FRAGMENT_SHADER;
    GLuint id;
    GLuint cachedRenderProgram = 0;
    GLint projectionLocation = -1;
    GLint modelLocation = -1;
    GLint viewLocation = -1;
    GLuint cachedMaterialProgram = 0;
    GLint textureScaleLocation = -1;
    GLint tileSizeLocation = -1;
    GLint atlasStartLocation = -1;
    GLint atlasScaleLocation = -1;
    GLint useAtlasRectLocation = -1;
    GLint tintColorLocation = -1;
    GLint tintMixLocation = -1;
    GLint alphaMultiplierLocation = -1;
    GLint instanceColorTintLocation = -1; // Selects instance color vs. legacy uniform tint.
    GLint flatLightingLocation = -1;

    void cacheMaterialUniforms();

    void initDefaultShaderProgram();

    void initShaderProgram(
        const char *vertexShaderText,
        const char *fragmentShaderText);

    // use raw data for perf
    void updateBoneTransformData(const std::vector<glm::mat4> &);
    void updateBoneTransformData(const glm::mat4 *transformMatrices, int count);

    void updateDiffuseTexture(Texture &texture);

    void updateTextureScaling(glm::vec3 textureScaling);
    void updateTileSize(glm::vec2 tileSize);
    void updateAtlasStartAndScale(glm::vec2 atlasStart, float atlasScale);
    void updateAtlasRect(glm::vec3 textureScaling, glm::vec2 atlasStart, glm::vec2 atlasSize);
    void updateTextureParamsInOneGo(
        glm::vec3 textureScaling, //rename to density TODO
        glm::vec2 tileSize,
        glm::vec2 atlasStart,
        float atlasScale
    );

    void updateLightPos(glm::vec3 lightPos);
    void updateDepthMap(GLuint depthMap, glm::mat4 lightSpaceMatrix); // #4shadows
    void updateUseTextureAlpha(bool useTextureAlpha);
    void updateColorTintMix(glm::vec3 tintColor, float tintMix, float alphaMultiplier);
    void updateInstanceColorTint(bool enabled);
    void updateFlatLighting(float mix);
    void renderRealMesh(
        AssetMesh &realMesh,
        glm::mat4 modelMatrix,
        glm::mat4 cameraMatrix,
        glm::mat4 projectionMatrix,
        const MeshInstanceBatch *batch = nullptr);
};

const char *ShaderProgram::DEFAULT_VERTEX_SHADER =
    GLSL_VERSION
    R"(
	precision highp float;

    layout (location = 0) in vec3  a_pos;
    layout (location = 1) in vec4  a_color;
    layout (location = 2) in vec2  a_texCoords;
    layout (location = 3) in vec3  a_normal;
    layout (location = 4) in ivec4 a_joints;
    layout (location = 5) in vec4  a_weights;
    layout (location = 6) in vec3  a_positionOffset;
    layout (location = 7) in vec3  a_scaleOffset;
    layout (location = 8) in vec2  a_atlasStart;
    layout (location = 9) in vec4  a_instRot;
    layout (location =10) in vec3  a_textureScale;

    out vec3 v_crntPos;
    out vec4 v_color;
    out vec2 v_texCoords;
    out vec3 v_normal;
    out vec3 v_lightPos;
    out vec3 v_textureScale;
    out vec2 v_atlasStart;

    const int MAX_BONES = 47;

    // Converts world-space coordinates to view-space coordinates (camera space).
    // Applied to all objects in the scene to align with the camera's position and orientation.
    uniform mat4 u_worldToView;

    // Converts model-space coordinates to world-space coordinates.
    // This matrix transforms an object's local vertices into the global scene.
    // Applied to each model to position, scale, and rotate it within the world.
    uniform mat4 u_modelToWorld;

    // Projection matrix: transforms view-space coordinates to clip-space coordinates.
    // Determines how objects are projected onto the screen (perspective or orthographic).
    uniform mat4 u_projection;

    // Array of bone transformation matrices for skeletal animation.
    // Each matrix in u_bones adjusts the position and rotation 
    // of a specific bone in model space.
    // MAX_BONES sets the maximum number of bones per model.
    uniform mat4 u_bones[MAX_BONES];

    // #4shadows
    uniform mat4 u_lightSpaceMatrix;
    uniform vec3 u_lightPos;
    out vec4 FragPosLightSpace;

    /* Helper function to apply rotation quat */
    vec3 rotateVecByQuat(vec3 v, vec4 q) {
        // Quaternion multiplication: q * v * q^-1
        vec3 u = q.xyz;
        float s = q.w;

        return 2.0 * dot(u, v) * u
            + (s * s - dot(u, u)) * v
            + 2.0 * s * cross(u, v);
    }

    void main() {

        v_crntPos = a_pos;
        v_lightPos = u_lightPos;

        v_texCoords   = a_texCoords;
        v_color = a_color;
        v_textureScale = a_textureScale;
        v_atlasStart = a_atlasStart;

        mat4 boneTransform = mat4(1.0);
        if (a_joints[0] >= 0 && a_weights[0] > 0.0) {
            boneTransform = u_bones[a_joints[0]] * a_weights[0];
            if (a_joints[1] >= 0 && a_weights[1] > 0.0) {
                boneTransform += u_bones[a_joints[1]] * a_weights[1];
            }
            if (a_joints[2] >= 0 && a_weights[2] > 0.0) {
                boneTransform += u_bones[a_joints[2]] * a_weights[2];
            }
            if (a_joints[3] >= 0 && a_weights[3] > 0.0) {
                boneTransform += u_bones[a_joints[3]] * a_weights[3];
            }
        }
        vec4 localAnimatedPos       = boneTransform * vec4(a_pos, 1.0f);          // Apply bone transform
        vec3 scaledPosition         = localAnimatedPos.xyz * a_scaleOffset;       // Apply instance TRS on it
        vec3 rotatedPosition        = rotateVecByQuat(scaledPosition, a_instRot);
        vec3 localAnimatedScaledPos = rotatedPosition + a_positionOffset;
        vec4 animatedPos = u_modelToWorld * vec4(localAnimatedScaledPos, 1.0f);   // Finaly apply model MTX

        // for #4shadows out
        // vec4 worldPos = model * vec4(aPos, 1.0);
        FragPosLightSpace = u_lightSpaceMatrix * animatedPos;

        v_crntPos = animatedPos.xyz; // Actually this is correct
        gl_Position = u_projection * u_worldToView * animatedPos;

        // Recalculate normals 
        mat4 normalMatrix = mat4(u_modelToWorld);
        normalMatrix = transpose(inverse(normalMatrix));
        // Rotate normals by the same per-instance quaternion used for positions;
        // batched animated units otherwise keep the lighting direction of instance 0.
        vec3 instancedNormal = rotateVecByQuat((boneTransform * vec4(a_normal, 0.0f)).xyz, a_instRot);
        vec4 animatedNormal = normalMatrix * vec4(instancedNormal, 0.0f);
        v_normal = normalize(vec3(animatedNormal));
	}
	)";

const char *ShaderProgram::DEFAULT_FRAGMENT_SHADER =
    GLSL_VERSION
    R"(
	precision highp float;

    in vec3 v_crntPos;
    in vec4 v_color;
    in vec2 v_texCoords;
    in vec3 v_normal;
    in vec3 v_lightPos;
    in vec3 v_textureScale;
    in vec2 v_atlasStart;

	uniform sampler2D u_diffuseTexture;

    uniform vec3 u_textureScale;
    uniform vec2 u_tileSize;
    uniform vec2 u_atlasStart;
    uniform float u_atlasScale;
    uniform float u_useTextureAlpha;
    uniform float u_useAtlasRect;
    uniform vec3 u_tintColor;
    uniform float u_tintMix;
    uniform float u_alphaMultiplier;
    uniform float u_instanceColorTint; // Enabled only for the pin batch draw.
    uniform float u_flatLighting; // Flattens directional shading for selected 2D-facing sprites.

    out vec4 FragColor;

    // #4shadows
    in vec4 FragPosLightSpace;
    uniform sampler2D shadowMap;

    // This function is also #4shadows
    float ShadowCalculation(vec4 fragPosLightSpace)
    {
        // Perform perspective divide
        vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
        // Transform to [0,1] range
        projCoords = projCoords * 0.5 + 0.5;

        // Get closest depth from shadow map
        float closestDepth = texture(shadowMap, projCoords.xy).r;
        // Current fragment depth in light space
        float currentDepth = projCoords.z;

        // Apply bias to reduce shadow acne
        float bias = 0.005;
        float shadow = currentDepth - bias > closestDepth ? 1.0 : 0.0;

        return shadow;
    }

    void main() {
        vec2 texCoords = v_texCoords * u_atlasScale;

        vec3 lightPos = v_lightPos;

        // Matte normal-based lighting. Keep atlas colors readable without shiny highlights.
        float ambient = 0.34f;

        vec3 normal = normalize(v_normal);
        vec3 lightDirection = normalize(lightPos - v_crntPos);
        float ndotl = max(dot(normal, lightDirection), 0.0f);
        float diffuse = 0.66f * ndotl;

        /* 
        // diffuse lighting based on directional light 
        vec3 normal = normalize(v_normal);
        vec3 lightDirection = normalize(lightPos); // lightDirection should point towards the scene
        float diffuse = 0.6f * max(dot(normal, lightDirection), 0.0f);
        */

        // vec2 u_textureOffset = vec2(0.0, 0.0);

        vec2 atlasStart = v_atlasStart;
        if (atlasStart.x == 0.0 && u_atlasStart.x != 0.0) {
            atlasStart.x = u_atlasStart.x;
        }
        if (atlasStart.y == 0.0 && u_atlasStart.y != 0.0) {
            atlasStart.y = u_atlasStart.y;
        }
        // Determine the tile start using a formula.
        // IMPORTANT: texCoords may be negative for some authored meshes (e.g. lane),
        // and plain floor() would shift those into the previous tile, breaking atlas selection.
        // Use a mod-like mapping so negative coordinates wrap consistently.
        vec2 tileIndex = floor(texCoords / u_tileSize);
        tileIndex = mod(tileIndex, vec2(1.0) / u_tileSize);
        vec2 tileStart = atlasStart + tileIndex * u_tileSize;

        // Determine which components of v_textureScale to use based on the normal
        vec3 absNormal = abs(v_normal); // Absolute value of the normal

        vec2 textureScale;
        if (absNormal.x > absNormal.y && absNormal.x > absNormal.z) {
            // Surface is mostly facing X, ignore the x component of v_textureScale
            textureScale = vec2(v_textureScale.z, v_textureScale.y)
                         * vec2(u_textureScale.z, u_textureScale.y);
        } else if (absNormal.y > absNormal.x && absNormal.y > absNormal.z) {
            // Surface is mostly facing Y, ignore the y component of v_textureScale
            textureScale = vec2(v_textureScale.x, v_textureScale.z)
                         * vec2(u_textureScale.x, u_textureScale.z);

        } else {
            // Surface is mostly facing Z, ignore the z component of v_textureScale
            textureScale = vec2(v_textureScale.x, v_textureScale.y)
                         * vec2(u_textureScale.x, u_textureScale.y);
        }

        // Scale and repeat the texture coordinates
        vec2 scaledUVs = texCoords * textureScale;
        vec2 repeatedUVs = fract(scaledUVs);

        // Map the repeated UVs to the selected atlas area. Most meshes use the
        // legacy grid/tile path; hand-marked atlas fragments use atlas-rect mode.
        vec2 tileUVs = tileStart + repeatedUVs * u_tileSize;
        if (u_useAtlasRect > 0.5) {
            tileUVs = atlasStart + repeatedUVs * u_tileSize;
        }

        // Sample the texture using the tile UVs
        vec4 surfaceColor = texture(u_diffuseTexture, tileUVs).rgba;

        vec3 lightColor = vec3(1.0f, 1.0f, 1.0f);

        // #4shadows
        float shadow = ShadowCalculation(FragPosLightSpace);
        float lightAmount = ambient + diffuse;
        vec3 litRgb = surfaceColor.rgb * vec3(lightColor * lightAmount) * (1.0 - shadow * 0.2);
        litRgb = mix(litRgb, surfaceColor.rgb, clamp(u_flatLighting, 0.0, 1.0));
        // v_color is per-instance for the pin VAO and per-vertex elsewhere.
        // The uniform switch preserves every existing mesh's tint behavior.
        vec3 tintColor = u_instanceColorTint > 0.5 ? v_color.rgb : u_tintColor;
        float tintMix = u_instanceColorTint > 0.5 ? v_color.a : u_tintMix;
        litRgb = mix(litRgb, tintColor, clamp(tintMix, 0.0, 1.0));
        float outAlpha = mix(1.0, surfaceColor.a, clamp(u_useTextureAlpha, 0.0, 1.0));
        outAlpha *= max(0.0, u_alphaMultiplier);
        FragColor = vec4(litRgb, outAlpha);
        
    }
    )";

void ShaderProgram::initDefaultShaderProgram()
{
    this->id = vtx::createShaderProgram(
        ShaderProgram::DEFAULT_VERTEX_SHADER,
        ShaderProgram::DEFAULT_FRAGMENT_SHADER);
    cachedRenderProgram = 0;
    cachedMaterialProgram = 0;
    updateColorTintMix(glm::vec3(1.0f), 0.0f, 1.0f);
    // Keep legacy meshes on the uniform tint path until a batch opts in.
    updateInstanceColorTint(false);
}

void ShaderProgram::initShaderProgram(
    const char *vertexShaderText,
    const char *fragmentShaderText)
{
    this->id = vtx::createShaderProgram(
        vertexShaderText, fragmentShaderText);
    cachedRenderProgram = 0;
    cachedMaterialProgram = 0;
}

void ShaderProgram::cacheMaterialUniforms()
{
    if (cachedMaterialProgram == this->id) return;
    textureScaleLocation = glGetUniformLocation(this->id, "u_textureScale");
    tileSizeLocation = glGetUniformLocation(this->id, "u_tileSize");
    atlasStartLocation = glGetUniformLocation(this->id, "u_atlasStart");
    atlasScaleLocation = glGetUniformLocation(this->id, "u_atlasScale");
    useAtlasRectLocation = glGetUniformLocation(this->id, "u_useAtlasRect");
    tintColorLocation = glGetUniformLocation(this->id, "u_tintColor");
    tintMixLocation = glGetUniformLocation(this->id, "u_tintMix");
    alphaMultiplierLocation = glGetUniformLocation(this->id, "u_alphaMultiplier");
    instanceColorTintLocation = glGetUniformLocation(this->id, "u_instanceColorTint");
    flatLightingLocation = glGetUniformLocation(this->id, "u_flatLighting");
    cachedMaterialProgram = this->id;
}

void ShaderProgram::updateBoneTransformData(const std::vector<glm::mat4> &transformMatrices)
{
    updateBoneTransformData(transformMatrices.data(), (int)transformMatrices.size());
}

void ShaderProgram::updateBoneTransformData(const glm::mat4 *transformMatrices, int count)
{
    glUseProgram(this->id);
    if (count <= 0)
        return;
    if (!transformMatrices)
        return;
    // Shader declares `u_bones[MAX_BONES]` with `MAX_BONES = 47`, so counts up to 47 are valid.
    if (count > 47)
    {
        std::cerr << "Too many bones in file for mesh" << count <<  std::endl;
        // vtx::exitVortex(1);
        abort();
    }
    // TODO if index exceedds max bones then exit
    // glUseProgram(this->id);
    glUniformMatrix4fv(
        // WebGL/GLES: array uniforms should be addressed as "name[0]" to get the base location.
        glGetUniformLocation(this->id, "u_bones[0]"),  // Loc
        count,                                      // count
        GL_FALSE,                                    // transpose
        glm::value_ptr(transformMatrices[0]) // put only one value in specific index
    );
}

void ShaderProgram::updateDiffuseTexture(Texture &diffuseTexture)
{
    glUseProgram(this->id);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, diffuseTexture.id);

    glUniform1i(
        glGetUniformLocation(
            this->id, "u_diffuseTexture"),
        0);
    checkOpenGLError();
}

void ShaderProgram::updateUseTextureAlpha(bool useTextureAlpha)
{
    glUseProgram(this->id);
    glUniform1f(
        glGetUniformLocation(this->id, "u_useTextureAlpha"),
        useTextureAlpha ? 1.0f : 0.0f
    );
}

void ShaderProgram::updateColorTintMix(glm::vec3 tintColor, float tintMix, float alphaMultiplier)
{
    glUseProgram(this->id);
    cacheMaterialUniforms();
    glUniform3f(
        tintColorLocation,
        tintColor.x,
        tintColor.y,
        tintColor.z
    );
    glUniform1f(tintMixLocation, tintMix);
    glUniform1f(alphaMultiplierLocation, alphaMultiplier);
}

void ShaderProgram::updateInstanceColorTint(bool enabled)
{
    // Pin rendering enables this for one draw, then restores the normal path.
    glUseProgram(this->id);
    cacheMaterialUniforms();
    glUniform1f(instanceColorTintLocation, enabled ? 1.0f : 0.0f);
}

void ShaderProgram::updateFlatLighting(float mix)
{
    glUseProgram(this->id);
    cacheMaterialUniforms();
    glUniform1f(flatLightingLocation, glm::clamp(mix, 0.0f, 1.0f));
}

/**
 * These are for textures that contains mutltiple assets like the ones for clats
 * Remember that tileSize still is global ratio of the tile
 */
void ShaderProgram::updateTextureScaling(glm::vec3 textureScaling)
{
    glUseProgram(this->id);
    glUniform3f(
        glGetUniformLocation(this->id, "u_textureScale"),
        textureScaling.x,
        textureScaling.y,
        textureScaling.z);
    glUniform1f(
        glGetUniformLocation(this->id, "u_useAtlasRect"),
        0.0f);
    checkOpenGLError();
}

void ShaderProgram::updateTileSize(glm::vec2 tileSize)
{
    glUseProgram(this->id);
    glUniform2f(
        glGetUniformLocation(this->id, "u_tileSize"),
        tileSize.x,
        tileSize.y);
    glUniform1f(
        glGetUniformLocation(this->id, "u_useAtlasRect"),
        0.0f);
    checkOpenGLError();
}

void ShaderProgram::updateAtlasStartAndScale(glm::vec2 atlasStart, float atlasScale)
{
    glUseProgram(this->id);

    glUniform2f(
        glGetUniformLocation(this->id, "u_atlasStart"),
        atlasStart.x, atlasStart.y);
    checkOpenGLError();
    glUniform1f(
        glGetUniformLocation(this->id, "u_atlasScale"),
        atlasScale);
    glUniform1f(
        glGetUniformLocation(this->id, "u_useAtlasRect"),
        0.0f);
    checkOpenGLError();
}

void ShaderProgram::updateAtlasRect(glm::vec3 textureScaling, glm::vec2 atlasStart, glm::vec2 atlasSize)
{
    glUseProgram(this->id);

    glUniform3f(
        glGetUniformLocation(this->id, "u_textureScale"),
        textureScaling.x,
        textureScaling.y,
        textureScaling.z);
    glUniform2f(
        glGetUniformLocation(this->id, "u_tileSize"),
        atlasSize.x,
        atlasSize.y);
    glUniform2f(
        glGetUniformLocation(this->id, "u_atlasStart"),
        atlasStart.x,
        atlasStart.y);
    glUniform1f(
        glGetUniformLocation(this->id, "u_atlasScale"),
        1.0f);
    glUniform1f(
        glGetUniformLocation(this->id, "u_useAtlasRect"),
        1.0f);

    checkOpenGLError();
}
void ShaderProgram::updateTextureParamsInOneGo(
    glm::vec3 textureScaling, //rename to density TODO
    glm::vec2 tileSize,
    glm::vec2 atlasStart,
    float atlasScale
) {
    glUseProgram(this->id);
    cacheMaterialUniforms();

    glUniform3f(
        textureScaleLocation,
        textureScaling.x,
        textureScaling.y,
        textureScaling.z);
    glUniform2f(
        tileSizeLocation,
        tileSize.x,
        tileSize.y);
    glUniform2f(
        atlasStartLocation,
        atlasStart.x, atlasStart.y);
    glUniform1f(
        atlasScaleLocation,
        atlasScale);
    glUniform1f(
        useAtlasRectLocation,
        0.0f);

#if defined(VTX_GL_CHECK_HOT_PATH)
    checkOpenGLError();
#endif
}

// NOTE: this goes hand-in-hand with the lightSpaceMatrix bellow
void ShaderProgram::updateLightPos(glm::vec3 lightPos)
{
    // Does not seems to be called....
    glUseProgram(this->id);
    glUniform3f(
        glGetUniformLocation(this->id, "u_lightPos"),
        lightPos.x,
        lightPos.y,
        lightPos.z);
    checkOpenGLError();
}

/**
 * Set the viewport back to the screen dimensions and render the scene as usual,
 * but pass the lightSpaceMatrix and the depth map texture as uniforms to your main shader.
 * #4shadows
 */
void ShaderProgram::updateDepthMap(GLuint depthMap, glm::mat4 lightSpaceMatrix)
{
    // Does not seems to be called....
    glUseProgram(this->id);
    glUniformMatrix4fv(glGetUniformLocation(this->id, "u_lightSpaceMatrix"), 1, GL_FALSE, glm::value_ptr(lightSpaceMatrix));
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, depthMap);
    glUniform1i(glGetUniformLocation(this->id, "shadowMap"), 1);
    checkOpenGLError();
}

void ShaderProgram::renderRealMesh(
    AssetMesh &assetMesh,
    glm::mat4 modelMatrix,
    glm::mat4 cameraMatrix,
    glm::mat4 projectionMatrix,
    const MeshInstanceBatch *batch)
{
    glUseProgram(this->id);
    if (cachedRenderProgram != this->id)
    {
        projectionLocation = glGetUniformLocation(this->id, "u_projection");
        modelLocation = glGetUniformLocation(this->id, "u_modelToWorld");
        viewLocation = glGetUniformLocation(this->id, "u_worldToView");
        cachedRenderProgram = this->id;
    }

    glUniformMatrix4fv(
        projectionLocation,               // uniform location
        1,                               // number of matrices
        GL_FALSE,                        // transpose
        glm::value_ptr(projectionMatrix) // value
    );

    glUniformMatrix4fv(
        modelLocation, // uniform location
        1,                                                // number of matrices
        GL_FALSE,                                         // transpose
        glm::value_ptr(modelMatrix)                       // value
    );

    glUniformMatrix4fv(
        viewLocation, // uniform location
        1,                                               // number of matrices
        GL_FALSE,                                        // transpose
        glm::value_ptr(cameraMatrix)                     // value
    );

    glBindVertexArray(batch ? batch->vao : assetMesh.meshVAO);


    glDrawElementsInstanced(
        GL_TRIANGLES, // Mode
        assetMesh.indexCount,
        //  .indices.size(),  // Index count
        GL_UNSIGNED_INT,                    // Data type of indices array
        (void *)(0 * sizeof(unsigned int)), // Indices pointer
        batch ? batch->count : static_cast<GLsizei>(assetMesh.instanceData.size())
    );
    glBindVertexArray(0);
}
