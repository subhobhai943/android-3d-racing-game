#ifndef GLTF_LOADER_H
#define GLTF_LOADER_H

#include <cstddef>
#include <string>
#include <vector>
#include "Mesh.h"

namespace RacingEngine {

struct glTFImageData {
    std::vector<unsigned char> bytes; // Embedded image bytes (PNG/JPEG)
    std::string uri;                  // External relative URI if not embedded
    std::string mimeType;
};

struct glTFMeshPrimitive {
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
    float baseColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    int baseColorImageIndex = -1;
    bool doubleSided = false;
    bool alphaBlend = false;
    std::string nodeName;
};

struct glTFModel {
    std::vector<glTFMeshPrimitive> primitives;
    std::vector<glTFImageData> images;
    Vector3 minBounds = {0.0f, 0.0f, 0.0f};
    Vector3 maxBounds = {0.0f, 0.0f, 0.0f};
    bool valid = false;
};

class glTFLoader {
public:
    static glTFModel parse(const unsigned char* data, size_t size);
};

} // namespace RacingEngine

#endif // GLTF_LOADER_H
