#include "Mesh.h"
#include "Shader.h"
#include <android/log.h>

#define LOG_TAG "Mesh"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace RacingEngine {

Mesh::Mesh() : vao(0), vbo(0), ebo(0), indexCount(0) {}

Mesh::~Mesh() {
    destroy();
}

void Mesh::upload(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices) {
    destroy();
    if (vertices.empty() || indices.empty()) return;

    indexCount = static_cast<GLsizei>(indices.size());

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);

    glBindVertexArray(vao);

    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    // Position
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, position));

    // Normal
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));

    // TexCoord
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, texCoord));

    glBindVertexArray(0);
}

void Mesh::draw() const {
    if (vao == 0 || indexCount <= 0) return;
    glBindVertexArray(vao);
    glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

void Mesh::destroy() {
    if (vao) { glDeleteVertexArrays(1, &vao); vao = 0; }
    if (vbo) { glDeleteBuffers(1, &vbo); vbo = 0; }
    if (ebo) { glDeleteBuffers(1, &ebo); ebo = 0; }
    indexCount = 0;
}

// Model implementation
Model::Model()
    : position(0, 0, 0), rotationAxis(0, 1, 0), rotationAngle(0.0f), scale(1, 1, 1) {}

Model::~Model() {
    destroy();
}

void Model::addMesh(Mesh* mesh, unsigned int textureId) {
    MeshMaterial mat;
    mat.textureId = textureId;
    addMesh(mesh, mat);
}

void Model::addMesh(Mesh* mesh, const MeshMaterial& material) {
    if (!mesh) return;
    meshes.push_back({mesh, material});
}

void Model::addOwnedTexture(GLuint textureId) {
    if (textureId != 0) {
        ownedTextures.push_back(textureId);
    }
}

void Model::draw(const Shader& shader) const {
    drawWithTransform(shader, getModelMatrix());
}

void Model::drawWithTransform(const Shader& shader, const Matrix4& transform) const {
    shader.setMat4("uModelMatrix", transform.data());

    // First draw opaque meshes, then transparent meshes
    for (int pass = 0; pass < 2; ++pass) {
        bool wantBlend = (pass == 1);
        for (const auto& entry : meshes) {
            if (!entry.mesh || entry.material.alphaBlend != wantBlend) continue;

            if (entry.material.doubleSided) {
                glDisable(GL_CULL_FACE);
            } else {
                glEnable(GL_CULL_FACE);
            }

            if (wantBlend) {
                glEnable(GL_BLEND);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            } else {
                glDisable(GL_BLEND);
            }

            shader.setVec3("uObjectColor",
                           entry.material.baseColor[0],
                           entry.material.baseColor[1],
                           entry.material.baseColor[2]);
            shader.setFloat("uAlpha", entry.material.baseColor[3]);

            if (entry.material.textureId != 0) {
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, entry.material.textureId);
                shader.setInt("uTexture", 0);
                shader.setInt("uUseTexture", 1);
            } else {
                shader.setInt("uUseTexture", 0);
            }

            entry.mesh->draw();
        }
    }

    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
}

void Model::drawWithColorOverride(const Shader& shader, const Vector3& color) const {
    Matrix4 modelMat = getModelMatrix();
    shader.setMat4("uModelMatrix", modelMat.data());
    shader.setInt("uUseTexture", 0);
    shader.setVec3("uObjectColor", color.x, color.y, color.z);
    shader.setFloat("uAlpha", 1.0f);

    for (const auto& entry : meshes) {
        if (entry.mesh) entry.mesh->draw();
    }
}

void Model::destroy() {
    for (auto& entry : meshes) {
        if (entry.mesh) {
            entry.mesh->destroy();
            delete entry.mesh;
            entry.mesh = nullptr;
        }
    }
    meshes.clear();

    for (GLuint texId : ownedTextures) {
        if (texId != 0) {
            glDeleteTextures(1, &texId);
        }
    }
    ownedTextures.clear();
}

Matrix4 Model::getModelMatrix() const {
    Matrix4 model = Matrix4::translate(position);
    if (rotationAngle != 0.0f) {
        model = model * Matrix4::rotate(rotationAngle, rotationAxis.x, rotationAxis.y, rotationAxis.z);
    }
    model = model * Matrix4::scale(scale.x, scale.y, scale.z);
    return model;
}

} // namespace RacingEngine
