#include "Track.h"
#include "AssetLoader.h"
#include "Shader.h"
#include "TextureLoader.h"
#include "glTFLoader.h"
#include <android/log.h>
#include <cmath>
#include <limits>
#include <map>

#define LOG_TAG "Track"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

namespace RacingEngine {

namespace {

static void addQuad(std::vector<Vertex>& vertices,
                    std::vector<unsigned int>& indices,
                    const Vector3& p0, const Vector3& p1,
                    const Vector3& p2, const Vector3& p3,
                    const Vector3& normal,
                    float u0, float v0, float u1, float v1) {
    unsigned int base = static_cast<unsigned int>(vertices.size());
    vertices.push_back({{p0.x, p0.y, p0.z}, {normal.x, normal.y, normal.z}, {u0, v0}});
    vertices.push_back({{p1.x, p1.y, p1.z}, {normal.x, normal.y, normal.z}, {u1, v0}});
    vertices.push_back({{p2.x, p2.y, p2.z}, {normal.x, normal.y, normal.z}, {u1, v1}});
    vertices.push_back({{p3.x, p3.y, p3.z}, {normal.x, normal.y, normal.z}, {u0, v1}});
    indices.push_back(base + 0);
    indices.push_back(base + 1);
    indices.push_back(base + 2);
    indices.push_back(base + 0);
    indices.push_back(base + 2);
    indices.push_back(base + 3);
}

static std::string getDirectory(const std::string& path) {
    size_t slash = path.find_last_of('/');
    return (slash == std::string::npos) ? "" : path.substr(0, slash + 1);
}

} // namespace

Track::Track()
    : trackMesh(nullptr),
      barrierMesh(nullptr),
      groundMesh(nullptr),
      finishLineMesh(nullptr),
      asphaltTex(0),
      barrierTex(0),
      grassTex(0),
      finishLineTex(0),
      totalLaps(3),
      trackWidth(14.0f) {}

Track::~Track() {
    destroy();
}

void Track::generateDefaultTrack() {
    destroy();
    points.clear();
    checkpointSegments.clear();
    scenery.clear();

    const int numPoints = 64;
    const float radiusX = 95.0f;
    const float radiusZ = 60.0f;
    const float twoPi = 6.2831853f;

    points.reserve(numPoints);
    for (int i = 0; i < numPoints; ++i) {
        float theta = (static_cast<float>(i) / numPoints) * twoPi;
        TrackPoint tp;
        tp.center = Vector3(std::cos(theta) * radiusX, 0.0f, std::sin(theta) * radiusZ);

        // Derivative of ellipse
        Vector3 deriv(-std::sin(theta) * radiusX, 0.0f, std::cos(theta) * radiusZ);
        tp.tangent = deriv.normalized();
        tp.right = Vector3::cross(tp.tangent, Vector3(0.0f, 1.0f, 0.0f)).normalized();
        tp.width = trackWidth;
        points.push_back(tp);
    }

    // 4 checkpoints evenly spaced around the circuit
    checkpointSegments = {0, 16, 32, 48};

    createTrackGeometry();
    createBarriers();
    createGroundAndFinishLine();
    createSceneryPlacements();

    LOGI("Generated smooth oval track with %zu segments", points.size());
}

void Track::loadAssets() {
    asphaltTex = loadTextureAsset("textures/tracks/asphalt.png", false);
    barrierTex = loadTextureAsset("textures/tracks/barrier.png", false);
    grassTex = loadTextureAsset("textures/tracks/grass.jpg", false);
    finishLineTex = loadTextureAsset("textures/tracks/finish_line.png", false);

    loadPropModel("models/tracks/finish_arch.glb", finishArchModel);
    loadPropModel("models/tracks/tree_cluster.glb", treeClusterModel);
    loadPropModel("models/tracks/tents.glb", tentsModel);
}

GLuint Track::loadTextureAsset(const std::string& path, bool clamp) {
    auto bytes = AssetLoader::loadTexture(path);
    if (bytes.empty()) return 0;
    return TextureLoader::loadFromData(bytes.data(), bytes.size(), clamp);
}

void Track::loadPropModel(const std::string& glbPath, Model& outModel) {
    outModel.destroy();
    ModelData data = AssetLoader::loadModel(glbPath);
    if (data.size == 0) return;

    glTFModel gltf = glTFLoader::parse(data.data.data(), data.size);
    if (!gltf.valid) return;

    std::string dir = getDirectory(glbPath);
    std::map<int, GLuint> imageTextures;

    for (size_t i = 0; i < gltf.images.size(); ++i) {
        const auto& img = gltf.images[i];
        GLuint texId = 0;
        if (!img.bytes.empty()) {
            texId = TextureLoader::loadFromData(img.bytes.data(), img.bytes.size(), false);
        } else if (!img.uri.empty()) {
            auto extBytes = AssetLoader::loadTexture(dir + img.uri);
            if (!extBytes.empty()) {
                texId = TextureLoader::loadFromData(extBytes.data(), extBytes.size(), false);
            }
        }
        if (texId != 0) {
            imageTextures[static_cast<int>(i)] = texId;
            outModel.addOwnedTexture(texId);
        }
    }

    for (const auto& prim : gltf.primitives) {
        Mesh* mesh = new Mesh();
        mesh->upload(prim.vertices, prim.indices);
        MeshMaterial mat;
        mat.baseColor[0] = prim.baseColor[0];
        mat.baseColor[1] = prim.baseColor[1];
        mat.baseColor[2] = prim.baseColor[2];
        mat.baseColor[3] = prim.baseColor[3];
        mat.doubleSided = prim.doubleSided;
        mat.alphaBlend = prim.alphaBlend;
        auto it = imageTextures.find(prim.baseColorImageIndex);
        if (it != imageTextures.end()) {
            mat.textureId = it->second;
            // When textured, let texture carry color cleanly
            mat.baseColor[0] = 1.0f;
            mat.baseColor[1] = 1.0f;
            mat.baseColor[2] = 1.0f;
        }
        outModel.addMesh(mesh, mat);
    }
    LOGI("Loaded track prop %s (%zu primitives)", glbPath.c_str(), gltf.primitives.size());
}

void Track::createTrackGeometry() {
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;

    const size_t n = points.size();
    float accumV = 0.0f;
    for (size_t i = 0; i < n; ++i) {
        const auto& a = points[i];
        const auto& b = points[(i + 1) % n];
        float hw = a.width * 0.5f;

        Vector3 aL = a.center - a.right * hw;
        Vector3 aR = a.center + a.right * hw;
        Vector3 bL = b.center - b.right * hw;
        Vector3 bR = b.center + b.right * hw;

        float segLen = (b.center - a.center).length();
        float nextV = accumV + segLen / 12.0f;

        // CCW winding from above: (aL, aR, bR, bL) -> normal = right x tangent = (0,-1,0)??
        // Wait: (aR - aL) = +right, (bR - aL) = +right + tangent.
        // right x tangent = (tangent x up) x tangent = +up!
        addQuad(vertices, indices, aL, aR, bR, bL, Vector3(0, 1, 0), 0.0f, accumV, 1.0f, nextV);
        accumV = nextV;
    }

    trackMesh = new Mesh();
    trackMesh->upload(vertices, indices);
}

void Track::createBarriers() {
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;

    const float wallHeight = 1.35f;
    const float wallThick = 0.65f;
    const size_t n = points.size();

    for (size_t i = 0; i < n; ++i) {
        const auto& a = points[i];
        const auto& b = points[(i + 1) % n];
        float hw = a.width * 0.5f;
        float segLen = (b.center - a.center).length();
        float uMax = segLen / 6.0f;

        for (int side = -1; side <= 1; side += 2) {
            float s = static_cast<float>(side);
            Vector3 aIn = a.center + a.right * (s * hw);
            Vector3 bIn = b.center + b.right * (s * hw);
            Vector3 aOut = a.center + a.right * (s * (hw + wallThick));
            Vector3 bOut = b.center + b.right * (s * (hw + wallThick));
            Vector3 h(0.0f, wallHeight, 0.0f);

            // Inner wall facing the track
            Vector3 nIn = -a.right * s;
            if (side > 0) {
                addQuad(vertices, indices, aIn, aIn + h, bIn + h, bIn, nIn, 0.0f, 1.0f, uMax, 0.0f);
                addQuad(vertices, indices, bOut, bOut + h, aOut + h, aOut, -nIn, 0.0f, 1.0f, uMax, 0.0f);
                addQuad(vertices, indices, aIn + h, aOut + h, bOut + h, bIn + h, Vector3(0, 1, 0), 0.0f, 0.0f, uMax, 0.25f);
            } else {
                addQuad(vertices, indices, bIn, bIn + h, aIn + h, aIn, nIn, 0.0f, 1.0f, uMax, 0.0f);
                addQuad(vertices, indices, aOut, aOut + h, bOut + h, bOut, -nIn, 0.0f, 1.0f, uMax, 0.0f);
                addQuad(vertices, indices, aOut + h, aIn + h, bIn + h, bOut + h, Vector3(0, 1, 0), 0.0f, 0.0f, uMax, 0.25f);
            }
        }
    }

    barrierMesh = new Mesh();
    barrierMesh->upload(vertices, indices);
}

void Track::createGroundAndFinishLine() {
    // Large grass terrain plane slightly below road surface
    std::vector<Vertex> gVerts;
    std::vector<unsigned int> gIdx;
    float s = 320.0f;
    float uv = 28.0f;
    addQuad(gVerts, gIdx,
            Vector3(-s, -0.06f,  s),
            Vector3( s, -0.06f,  s),
            Vector3( s, -0.06f, -s),
            Vector3(-s, -0.06f, -s),
            Vector3(0, 1, 0), 0.0f, uv, uv, 0.0f);
    groundMesh = new Mesh();
    groundMesh->upload(gVerts, gIdx);

    // Checkered start/finish line strip at segment 0
    if (!points.empty()) {
        const auto& start = points[0];
        float hw = start.width * 0.5f - 0.5f;
        float hl = 1.6f;
        Vector3 p0 = start.center - start.right * hw - start.tangent * hl + Vector3(0, 0.02f, 0);
        Vector3 p1 = start.center + start.right * hw - start.tangent * hl + Vector3(0, 0.02f, 0);
        Vector3 p2 = start.center + start.right * hw + start.tangent * hl + Vector3(0, 0.02f, 0);
        Vector3 p3 = start.center - start.right * hw + start.tangent * hl + Vector3(0, 0.02f, 0);

        std::vector<Vertex> fVerts;
        std::vector<unsigned int> fIdx;
        addQuad(fVerts, fIdx, p0, p1, p2, p3, Vector3(0, 1, 0), 0.0f, 1.0f, 1.0f, 0.0f);
        finishLineMesh = new Mesh();
        finishLineMesh->upload(fVerts, fIdx);
    }
}

void Track::createSceneryPlacements() {
    if (points.empty()) return;

    // 1. Finish arch directly over start line
    {
        const auto& st = points[0];
        float yaw = std::atan2(st.tangent.x, st.tangent.z);
        SceneryPlacement sp;
        sp.propType = 0;
        sp.transform = Matrix4::translate(st.center) *
                       Matrix4::rotateY(yaw) *
                       Matrix4::scale(1.55f, 1.55f, 1.55f);
        scenery.push_back(sp);
    }

    // 2. Tree clusters ringing the outside and infield
    const int numPoints = static_cast<int>(points.size());
    for (int i = 2; i < numPoints; i += 4) {
        const auto& tp = points[i];
        float yaw = std::atan2(tp.tangent.x, tp.tangent.z);
        // Outside trees
        Vector3 outPos = tp.center + tp.right * (tp.width * 0.5f + 16.0f + (i % 8) * 1.2f);
        SceneryPlacement spOut;
        spOut.propType = 1;
        spOut.transform = Matrix4::translate(outPos) *
                          Matrix4::rotateY(yaw + static_cast<float>(i) * 0.7f) *
                          Matrix4::scale(2.4f, 2.4f, 2.4f);
        scenery.push_back(spOut);

        // Infield trees (skip near start tents)
        if (i > 8 && i < numPoints - 8 && (i % 8 == 2)) {
            Vector3 inPos = tp.center - tp.right * (tp.width * 0.5f + 18.0f);
            SceneryPlacement spIn;
            spIn.propType = 1;
            spIn.transform = Matrix4::translate(inPos) *
                             Matrix4::rotateY(yaw + 1.5f) *
                             Matrix4::scale(2.2f, 2.2f, 2.2f);
            scenery.push_back(spIn);
        }
    }

    // 3. Paddock tents near start/finish straight
    for (int idx : {4, 60}) {
        const auto& tp = points[idx];
        float yaw = std::atan2(tp.tangent.x, tp.tangent.z);
        Vector3 pos = tp.center - tp.right * (tp.width * 0.5f + 12.0f);
        SceneryPlacement sp;
        sp.propType = 2;
        sp.transform = Matrix4::translate(pos) *
                       Matrix4::rotateY(yaw) *
                       Matrix4::scale(1.8f, 1.8f, 1.8f);
        scenery.push_back(sp);
    }
}

void Track::draw(const Shader& shader) const {
    Matrix4 identity;
    shader.setMat4("uModelMatrix", identity.data());
    shader.setFloat("uAlpha", 1.0f);
    glDisable(GL_BLEND);

    // Grass terrain
    if (groundMesh) {
        glEnable(GL_CULL_FACE);
        if (grassTex != 0) {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, grassTex);
            shader.setInt("uTexture", 0);
            shader.setInt("uUseTexture", 1);
            shader.setVec3("uObjectColor", 1.0f, 1.0f, 1.0f);
        } else {
            shader.setInt("uUseTexture", 0);
            shader.setVec3("uObjectColor", 0.22f, 0.52f, 0.20f);
        }
        groundMesh->draw();
    }

    // Asphalt road
    if (trackMesh) {
        glEnable(GL_CULL_FACE);
        if (asphaltTex != 0) {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, asphaltTex);
            shader.setInt("uTexture", 0);
            shader.setInt("uUseTexture", 1);
            shader.setVec3("uObjectColor", 1.0f, 1.0f, 1.0f);
        } else {
            shader.setInt("uUseTexture", 0);
            shader.setVec3("uObjectColor", 0.28f, 0.28f, 0.30f);
        }
        trackMesh->draw();
    }

    // Finish line checkered strip
    if (finishLineMesh) {
        glEnable(GL_CULL_FACE);
        if (finishLineTex != 0) {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, finishLineTex);
            shader.setInt("uTexture", 0);
            shader.setInt("uUseTexture", 1);
            shader.setVec3("uObjectColor", 1.0f, 1.0f, 1.0f);
        } else {
            shader.setInt("uUseTexture", 0);
            shader.setVec3("uObjectColor", 0.95f, 0.95f, 0.95f);
        }
        finishLineMesh->draw();
    }

    // Barriers (double-sided safe)
    if (barrierMesh) {
        glDisable(GL_CULL_FACE);
        if (barrierTex != 0) {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, barrierTex);
            shader.setInt("uTexture", 0);
            shader.setInt("uUseTexture", 1);
            shader.setVec3("uObjectColor", 1.0f, 1.0f, 1.0f);
        } else {
            shader.setInt("uUseTexture", 0);
            shader.setVec3("uObjectColor", 0.85f, 0.18f, 0.14f);
        }
        barrierMesh->draw();
        glEnable(GL_CULL_FACE);
    }

    // Scenery 3D GLB props
    for (const auto& sp : scenery) {
        if (sp.propType == 0 && !finishArchModel.empty()) {
            finishArchModel.drawWithTransform(shader, sp.transform);
        } else if (sp.propType == 1 && !treeClusterModel.empty()) {
            treeClusterModel.drawWithTransform(shader, sp.transform);
        } else if (sp.propType == 2 && !tentsModel.empty()) {
            tentsModel.drawWithTransform(shader, sp.transform);
        }
    }
}

void Track::destroy() {
    if (trackMesh) { trackMesh->destroy(); delete trackMesh; trackMesh = nullptr; }
    if (barrierMesh) { barrierMesh->destroy(); delete barrierMesh; barrierMesh = nullptr; }
    if (groundMesh) { groundMesh->destroy(); delete groundMesh; groundMesh = nullptr; }
    if (finishLineMesh) { finishLineMesh->destroy(); delete finishLineMesh; finishLineMesh = nullptr; }

    TextureLoader::deleteTexture(asphaltTex); asphaltTex = 0;
    TextureLoader::deleteTexture(barrierTex); barrierTex = 0;
    TextureLoader::deleteTexture(grassTex); grassTex = 0;
    TextureLoader::deleteTexture(finishLineTex); finishLineTex = 0;

    finishArchModel.destroy();
    treeClusterModel.destroy();
    tentsModel.destroy();
}

int Track::getClosestSegmentIndex(const Vector3& position) const {
    if (points.empty()) return -1;
    int bestIdx = 0;
    float bestDistSq = std::numeric_limits<float>::max();
    for (size_t i = 0; i < points.size(); ++i) {
        float dx = position.x - points[i].center.x;
        float dz = position.z - points[i].center.z;
        float dSq = dx * dx + dz * dz;
        if (dSq < bestDistSq) {
            bestDistSq = dSq;
            bestIdx = static_cast<int>(i);
        }
    }
    return bestIdx;
}

CollisionHit Track::resolveCollision(const Vector3& position, float radius) const {
    CollisionHit hit;
    int idx = getClosestSegmentIndex(position);
    if (idx < 0) return hit;

    const auto& tp = points[static_cast<size_t>(idx)];
    Vector3 diff = position - tp.center;
    float lateral = diff.x * tp.right.x + diff.z * tp.right.z;
    float limit = tp.width * 0.5f - radius;

    if (std::fabs(lateral) > limit) {
        hit.hit = true;
        float sign = (lateral >= 0.0f) ? 1.0f : -1.0f;
        float pen = std::fabs(lateral) - limit;
        hit.normal = -tp.right * sign;
        hit.pushback = hit.normal * pen;
    }
    return hit;
}

bool Track::isOnTrack(const Vector3& position) const {
    int idx = getClosestSegmentIndex(position);
    if (idx < 0) return false;
    const auto& tp = points[static_cast<size_t>(idx)];
    Vector3 diff = position - tp.center;
    float lateral = diff.x * tp.right.x + diff.z * tp.right.z;
    return std::fabs(lateral) <= tp.width * 0.5f;
}

int Track::getCheckpointIndex(const Vector3& position) const {
    int idx = getClosestSegmentIndex(position);
    if (idx < 0) return -1;
    for (size_t cp = 0; cp < checkpointSegments.size(); ++cp) {
        int diff = std::abs(idx - checkpointSegments[cp]);
        int n = static_cast<int>(points.size());
        diff = std::min(diff, n - diff);
        if (diff <= 3) {
            return static_cast<int>(cp);
        }
    }
    return -1;
}

Vector3 Track::getStartPosition() const {
    if (!points.empty()) {
        return points[0].center;
    }
    return Vector3(0.0f, 0.0f, 0.0f);
}

float Track::getStartRotation() const {
    if (!points.empty()) {
        return std::atan2(points[0].tangent.x, points[0].tangent.z);
    }
    return 0.0f;
}

} // namespace RacingEngine
