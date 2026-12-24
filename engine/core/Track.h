#ifndef TRACK_H
#define TRACK_H

#include <string>
#include <vector>
#include "Matrix4.h"
#include "Mesh.h"
#include "Vector3.h"

namespace RacingEngine {

struct TrackPoint {
    Vector3 center;
    Vector3 tangent; // Unit forward direction along track
    Vector3 right;   // Unit right direction (tangent x up)
    float width;
};

struct CollisionHit {
    bool hit = false;
    Vector3 pushback = {0.0f, 0.0f, 0.0f};
    Vector3 normal = {0.0f, 0.0f, 0.0f};
};

struct SceneryPlacement {
    Matrix4 transform;
    int propType = 0; // 0 = finish arch, 1 = tree cluster, 2 = tents
};

class Track {
public:
    Track();
    ~Track();

    void generateDefaultTrack();
    void loadAssets();
    void draw(const class Shader& shader) const;
    void destroy();

    CollisionHit resolveCollision(const Vector3& position, float radius) const;
    bool isOnTrack(const Vector3& position) const;
    int getClosestSegmentIndex(const Vector3& position) const;
    int getCheckpointIndex(const Vector3& position) const;
    int getCheckpointCount() const { return static_cast<int>(checkpointSegments.size()); }

    Vector3 getStartPosition() const;
    float getStartRotation() const;
    int getTotalLaps() const { return totalLaps; }

private:
    std::vector<TrackPoint> points;
    std::vector<int> checkpointSegments;
    std::vector<SceneryPlacement> scenery;

    Mesh* trackMesh;
    Mesh* barrierMesh;
    Mesh* groundMesh;
    Mesh* finishLineMesh;

    GLuint asphaltTex;
    GLuint barrierTex;
    GLuint grassTex;
    GLuint finishLineTex;

    Model finishArchModel;
    Model treeClusterModel;
    Model tentsModel;

    int totalLaps;
    float trackWidth;

    void createTrackGeometry();
    void createBarriers();
    void createGroundAndFinishLine();
    void createSceneryPlacements();
    void loadPropModel(const std::string& glbPath, Model& outModel);
    GLuint loadTextureAsset(const std::string& path, bool clamp = false);
};

} // namespace RacingEngine

#endif // TRACK_H
