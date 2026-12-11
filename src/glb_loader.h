#ifndef GLB_LOADER_H
#define GLB_LOADER_H

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "json.hpp"
#include "stb_image.h"

#include <fstream>
#include <iostream>
#include <vector>
#include <string>
#include <cstdint>
#include <cstring>

using json = nlohmann::json;

struct GLBVertex {
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 texCoord;
};

struct GLBMesh {
    unsigned int vao = 0;
    unsigned int vbo = 0;
    unsigned int ebo = 0;
    GLsizei indexCount = 0;
    unsigned int albedoTex = 0; // 0 if no texture is bound
    glm::vec4 baseColorFactor = glm::vec4(1.0f);
    glm::mat4 modelMatrix = glm::mat4(1.0f);

    void draw() const {
        if (albedoTex != 0) {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, albedoTex);
        }
        glBindVertexArray(vao);
        glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
        glBindVertexArray(0);
    }
};

class GLBModel {
public:
    std::vector<GLBMesh> meshes;
    // Every vertex position with its node transform applied.
    // Used to centre/scale the model and find the wingtips.
    std::vector<glm::vec3> allPositions;

    bool load(const std::string& filepath) {
        std::ifstream file(filepath, std::ios::binary | std::ios::ate);
        if (!file.is_open()) {
            std::cerr << "[GLBLoader] Failed to open: " << filepath << "\n";
            return false;
        }

        size_t fileSize = static_cast<size_t>(file.tellg());
        file.seekg(0, std::ios::beg);
        std::vector<uint8_t> fileData(fileSize);
        file.read(reinterpret_cast<char*>(fileData.data()), fileSize);
        file.close();

        if (fileSize < 12) return false;

        // 1. Validate 12-byte GLB Header
        uint32_t magic   = readUint32(fileData, 0);
        uint32_t version = readUint32(fileData, 4);
        // uint32_t length = readUint32(fileData, 8);

        if (magic != 0x46546C67 || version != 2) { // "glTF" in little-endian
            std::cerr << "[GLBLoader] Invalid GLB magic or unsupported version\n";
            return false;
        }

        // 2. Parse Chunks (Chunk 0 = JSON, Chunk 1 = BIN)
        size_t offset = 12;
        json gltf;
        const uint8_t* binData = nullptr;
        size_t binSize = 0;

        while (offset + 8 <= fileSize) {
            uint32_t chunkLength = readUint32(fileData, offset);
            uint32_t chunkType   = readUint32(fileData, offset + 4);
            offset += 8;

            if (offset + chunkLength > fileSize) break;

            if (chunkType == 0x4E4F534A) { // "JSON"
                std::string jsonStr(reinterpret_cast<const char*>(fileData.data() + offset), chunkLength);
                gltf = json::parse(jsonStr);
            } else if (chunkType == 0x004E4942) { // "BIN\0"
                binData = fileData.data() + offset;
                binSize = chunkLength;
            }
            offset += chunkLength;
        }

        if (gltf.is_null() || binData == nullptr) {
            std::cerr << "[GLBLoader] Missing JSON or BIN chunk\n";
            return false;
        }

        // 3. Load embedded textures from BIN buffer
        std::vector<unsigned int> textures = loadTextures(gltf, binData);

        // 4. Traverse Scene Node Hierarchy
        int sceneIdx = gltf.value("scene", 0);
        if (gltf.contains("scenes") && !gltf["scenes"].empty()) {
            const auto& scene = gltf["scenes"][sceneIdx];
            if (scene.contains("nodes")) {
                for (int nodeIdx : scene["nodes"]) {
                    processNode(gltf, binData, textures, nodeIdx, glm::mat4(1.0f));
                }
            }
        }

        return true;
    }

    void draw() const {
        for (const auto& mesh : meshes) {
            mesh.draw();
        }
    }

    void cleanup() {
        for (auto& m : meshes) {
            if (m.vao) glDeleteVertexArrays(1, &m.vao);
            if (m.vbo) glDeleteBuffers(1, &m.vbo);
            if (m.ebo) glDeleteBuffers(1, &m.ebo);
            if (m.albedoTex) glDeleteTextures(1, &m.albedoTex);
        }
        meshes.clear();
        allPositions.clear();
    }

private:
    static uint32_t readUint32(const std::vector<uint8_t>& buf, size_t offset) {
        uint32_t val;
        std::memcpy(&val, buf.data() + offset, sizeof(uint32_t));
        return val;
    }

    // Helper to read raw bytes from an accessor into a tightly-packed vector
    template <typename T>
    std::vector<T> readAccessor(const json& gltf, const uint8_t* binData, int accessorIdx) {
        const auto& accessor   = gltf["accessors"][accessorIdx];
        const auto& bufferView = gltf["bufferViews"][accessor["bufferView"].get<int>()];

        size_t count      = accessor["count"].get<size_t>();
        size_t byteOffset = bufferView.value("byteOffset", 0) + accessor.value("byteOffset", 0);
        size_t byteStride = bufferView.value("byteStride", sizeof(T));

        std::vector<T> result(count);
        for (size_t i = 0; i < count; ++i) {
            std::memcpy(&result[i], binData + byteOffset + i * byteStride, sizeof(T));
        }
        return result;
    }

    std::vector<unsigned int> loadTextures(const json& gltf, const uint8_t* binData) {
        std::vector<unsigned int> glTextures;
        if (!gltf.contains("textures")) return glTextures;

        stbi_set_flip_vertically_on_load(false); // glTF UVs already have (0,0) at top-left

        for (const auto& tex : gltf["textures"]) {
            unsigned int texID = 0;
            if (tex.contains("source")) {
                int imgIdx = tex["source"].get<int>();
                const auto& image = gltf["images"][imgIdx];

                if (image.contains("bufferView")) {
                    int bvIdx = image["bufferView"].get<int>();
                    const auto& bv = gltf["bufferViews"][bvIdx];
                    size_t offset = bv.value("byteOffset", 0);
                    size_t length = bv["byteLength"].get<size_t>();

                    int w, h, channels;
                    unsigned char* pixels = stbi_load_from_memory(
                        binData + offset, static_cast<int>(length), &w, &h, &channels, 4
                    );

                    if (pixels) {
                        glGenTextures(1, &texID);
                        glBindTexture(GL_TEXTURE_2D, texID);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

                        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
                        glGenerateMipmap(GL_TEXTURE_2D);
                        stbi_image_free(pixels);
                    }
                }
            }
            glTextures.push_back(texID);
        }
        return glTextures;
    }

    glm::mat4 getNodeTransform(const json& node) {
        if (node.contains("matrix")) {
            glm::mat4 mat(1.0f);
            for (int i = 0; i < 16; ++i) {
                glm::value_ptr(mat)[i] = node["matrix"][i].get<float>();
            }
            return mat;
        }

        glm::vec3 t(0.0f);
        glm::quat r(1.0f, 0.0f, 0.0f, 0.0f); // w, x, y, z
        glm::vec3 s(1.0f);

        if (node.contains("translation")) {
            t = glm::vec3(node["translation"][0], node["translation"][1], node["translation"][2]);
        }
        if (node.contains("rotation")) {
            // glTF stores quaternions as [x, y, z, w]
            r = glm::quat(node["rotation"][3], node["rotation"][0], node["rotation"][1], node["rotation"][2]);
        }
        if (node.contains("scale")) {
            s = glm::vec3(node["scale"][0], node["scale"][1], node["scale"][2]);
        }

        return glm::translate(glm::mat4(1.0f), t) * glm::mat4_cast(r) * glm::scale(glm::mat4(1.0f), s);
    }

    void processNode(const json& gltf, const uint8_t* binData,
                     const std::vector<unsigned int>& textures,
                     int nodeIdx, const glm::mat4& parentTransform) {
        const auto& node = gltf["nodes"][nodeIdx];
        glm::mat4 worldTransform = parentTransform * getNodeTransform(node);

        if (node.contains("mesh")) {
            int meshIdx = node["mesh"].get<int>();
            processMesh(gltf, binData, textures, meshIdx, worldTransform);
        }

        if (node.contains("children")) {
            for (int childIdx : node["children"]) {
                processNode(gltf, binData, textures, childIdx, worldTransform);
            }
        }
    }

    void processMesh(const json& gltf, const uint8_t* binData,
                     const std::vector<unsigned int>& textures,
                     int meshIdx, const glm::mat4& transform) {
        const auto& meshJson = gltf["meshes"][meshIdx];

        for (const auto& primitive : meshJson["primitives"]) {
            const auto& attrs = primitive["attributes"];
            if (!attrs.contains("POSITION")) continue;

            std::vector<glm::vec3> positions = readAccessor<glm::vec3>(gltf, binData, attrs["POSITION"].get<int>());
            for (const glm::vec3& p : positions) {
                allPositions.push_back(glm::vec3(transform * glm::vec4(p, 1.0f)));
            }
            std::vector<glm::vec3> normals(positions.size(), glm::vec3(0.0f, 1.0f, 0.0f));
            std::vector<glm::vec2> texCoords(positions.size(), glm::vec2(0.0f));

            if (attrs.contains("NORMAL")) {
                normals = readAccessor<glm::vec3>(gltf, binData, attrs["NORMAL"].get<int>());
            }
            if (attrs.contains("TEXCOORD_0")) {
                texCoords = readAccessor<glm::vec2>(gltf, binData, attrs["TEXCOORD_0"].get<int>());
            }

            std::vector<GLBVertex> vertices(positions.size());
            for (size_t i = 0; i < positions.size(); ++i) {
                vertices[i] = { positions[i], normals[i], texCoords[i] };
            }

            // Read Indices (supports UNSIGNED_BYTE, UNSIGNED_SHORT, UNSIGNED_INT)
            std::vector<uint32_t> indices;
            if (primitive.contains("indices")) {
                int idxAccessor = primitive["indices"].get<int>();
                int compType = gltf["accessors"][idxAccessor]["componentType"].get<int>();

                if (compType == 5123) { // GL_UNSIGNED_SHORT
                    auto shortIdx = readAccessor<uint16_t>(gltf, binData, idxAccessor);
                    indices.assign(shortIdx.begin(), shortIdx.end());
                } else if (compType == 5125) { // GL_UNSIGNED_INT
                    indices = readAccessor<uint32_t>(gltf, binData, idxAccessor);
                } else if (compType == 5121) { // GL_UNSIGNED_BYTE
                    auto byteIdx = readAccessor<uint8_t>(gltf, binData, idxAccessor);
                    indices.assign(byteIdx.begin(), byteIdx.end());
                }
            } else {
                // Non-indexed mesh fallback
                indices.resize(vertices.size());
                for (uint32_t i = 0; i < vertices.size(); ++i) indices[i] = i;
            }

            // Upload buffers to OpenGL
            GLBMesh glMesh;
            glMesh.indexCount = static_cast<GLsizei>(indices.size());
            glMesh.modelMatrix = transform;

            glGenVertexArrays(1, &glMesh.vao);
            glGenBuffers(1, &glMesh.vbo);
            glGenBuffers(1, &glMesh.ebo);

            glBindVertexArray(glMesh.vao);

            glBindBuffer(GL_ARRAY_BUFFER, glMesh.vbo);
            glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(GLBVertex), vertices.data(), GL_STATIC_DRAW);

            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, glMesh.ebo);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(uint32_t), indices.data(), GL_STATIC_DRAW);

            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(GLBVertex), (void*)offsetof(GLBVertex, position));
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(GLBVertex), (void*)offsetof(GLBVertex, normal));
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(GLBVertex), (void*)offsetof(GLBVertex, texCoord));
            glEnableVertexAttribArray(2);

            glBindVertexArray(0);

            // Extract Base Color Material & Texture
            if (primitive.contains("material")) {
                int matIdx = primitive["material"].get<int>();
                const auto& mat = gltf["materials"][matIdx];
                if (mat.contains("pbrMetallicRoughness")) {
                    const auto& pbr = mat["pbrMetallicRoughness"];
                    if (pbr.contains("baseColorFactor")) {
                        const auto& c = pbr["baseColorFactor"];
                        glMesh.baseColorFactor = glm::vec4(c[0], c[1], c[2], c[3]);
                    }
                    if (pbr.contains("baseColorTexture")) {
                        int texIdx = pbr["baseColorTexture"]["index"].get<int>();
                        if (texIdx < static_cast<int>(textures.size())) {
                            glMesh.albedoTex = textures[texIdx];
                        }
                    }
                }
            }

            meshes.push_back(glMesh);
        }
    }
};

#endif