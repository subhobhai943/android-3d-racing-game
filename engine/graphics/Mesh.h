#ifndef MESH_H
#define MESH_H

#include <GLES3/gl3.h>
#include <vector>
#include "Vector3.h"
#include "Matrix4.h"

namespace RacingEngine {

struct Vertex {
    float position[3];
    float normal[3];
    float texCoord[2];
};

struct MeshMaterial {
    float baseColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    GLuint textureId = 0;
    bool doubleSided = false;
    bool alphaBlend = false;
};

class Mesh {
public:
    Mesh();
    ~Mesh();

    void upload(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices);
    void draw() const;
    void destroy();

    bool isLoaded() const { return vao != 0 && indexCount > 0; }

private:
    GLuint vao;
    GLuint vbo;
    GLuint ebo;
    GLsizei indexCount;
};

class Model {
public:
    Model();
    ~Model();

    void addMesh(Mesh* mesh, unsigned int textureId = 0);
    void addMesh(Mesh* mesh, const MeshMaterial& material);
    void addOwnedTexture(GLuint textureId);

    void draw(const class Shader& shader) const;
    void drawWithTransform(const class Shader& shader, const Matrix4& transform) const;
    void drawWithColorOverride(const class Shader& shader, const Vector3& color) const;
    void destroy();

    void setPosition(const Vector3& pos) { position = pos; }
    void setRotation(float angleRad, const Vector3& axis) {
        rotationAngle = angleRad;
        rotationAxis = axis;
    }
    void setScale(const Vector3& s) { scale = s; }
    void setScale(float sx, float sy, float sz) { scale = Vector3(sx, sy, sz); }
    void setScale(float s) { scale = Vector3(s, s, s); }

    Matrix4 getModelMatrix() const;

    const Vector3& getPosition() const { return position; }
    bool empty() const { return meshes.empty(); }

private:
    struct MeshEntry {
        Mesh* mesh;
        MeshMaterial material;
    };

    std::vector<MeshEntry> meshes;
    std::vector<GLuint> ownedTextures;
    Vector3 position;
    Vector3 rotationAxis;
    float rotationAngle;
    Vector3 scale;
};

} // namespace RacingEngine

#endif // MESH_H
