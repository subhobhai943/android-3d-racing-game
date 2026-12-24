#include "Engine.h"
#include "AssetLoader.h"
#include "TextureLoader.h"
#include "glTFLoader.h"
#include <algorithm>
#include <android/log.h>
#include <cmath>
#include <map>

#define LOG_TAG "RacingEngine"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace RacingEngine {

namespace {

struct CarEntry {
    const char* name;
    const char* path;
    VehicleSpecs specs;
};

const CarEntry kCars[] = {
    {"Redemoinho 22", "models/cars/sports_car.glb",  {60.0f, 15.0f, 25.0f, 36.0f, 2.25f, 0.34f, 4.5f, 9.0f}},
    {"Basalto 16",    "models/cars/rally_coupe.glb", {56.0f, 14.0f, 23.0f, 34.0f, 2.30f, 0.35f, 4.5f, 9.2f}},
    {"Trovao 4T",     "models/cars/muscle_car.glb",  {53.0f, 14.0f, 21.0f, 30.0f, 2.00f, 0.36f, 4.5f, 8.0f}},
    {"Serrote 32",    "models/cars/offroad_car.glb", {49.0f, 13.0f, 19.0f, 28.0f, 1.95f, 0.38f, 4.8f, 7.8f}},
    {"Dengo 1.6",     "models/cars/classic_car.glb", {44.0f, 12.0f, 16.0f, 26.0f, 2.20f, 0.37f, 4.2f, 8.5f}},
};
const int kNumCars = static_cast<int>(sizeof(kCars) / sizeof(kCars[0]));

} // namespace

Engine::Engine()
    : screenWidth(0),
      screenHeight(0),
      assetManager(nullptr),
      isInitialized(false),
      gameTime(0.0f),
      gameState(GameState::MENU),
      selectedCarIndex(0),
      carLoadedFromGltf(false) {}

Engine::~Engine() {
    shutdown();
}

bool Engine::initialize(AAssetManager* assetMgr) {
    LOGI("Initializing Racing Engine...");

    assetManager = assetMgr;
    AssetLoader::initialize(assetMgr);

    if (!renderer.initialize()) {
        LOGE("Renderer initialization failed");
        return false;
    }

    // Generate track and load track textures + 3D scenery GLBs
    track.generateDefaultTrack();
    track.loadAssets();

    // Load real 3D car model
    loadCarModel(selectedCarIndex);

    // Position vehicle at start line
    resetRace();
    renderer.setClearColor(0.55f, 0.74f, 0.95f, 1.0f);

    gameState = GameState::MENU;
    isInitialized = true;
    LOGI("Engine initialized successfully");
    return true;
}

bool Engine::loadCarModel(int index) {
    index = ((index % kNumCars) + kNumCars) % kNumCars;
    selectedCarIndex = index;

    carModel.destroy();
    carLoadedFromGltf = false;

    const CarEntry& entry = kCars[index];
    vehicle.setSpecs(entry.specs);

    ModelData carData = AssetLoader::loadModel(entry.path);
    if (carData.size > 0) {
        glTFModel gltf = glTFLoader::parse(carData.data.data(), carData.size);
        if (gltf.valid) {
            std::map<int, GLuint> imageTextures;
            for (size_t i = 0; i < gltf.images.size(); ++i) {
                const auto& img = gltf.images[i];
                if (!img.bytes.empty()) {
                    GLuint texId = TextureLoader::loadFromData(img.bytes.data(), img.bytes.size(), false);
                    if (texId != 0) {
                        imageTextures[static_cast<int>(i)] = texId;
                        carModel.addOwnedTexture(texId);
                    }
                }
            }

            // Compute scale so car is ~4.6m long and sits cleanly on y = 0
            float sizeZ = gltf.maxBounds.z - gltf.minBounds.z;
            float targetScale = (sizeZ > 0.1f) ? (4.6f / sizeZ) : 1.0f;
            carModel.setScale(targetScale);

            for (const auto& prim : gltf.primitives) {
                // Shift vertices so lowest point (bottom of tires) sits at y = 0
                std::vector<Vertex> adjusted = prim.vertices;
                for (auto& v : adjusted) {
                    v.position[1] -= gltf.minBounds.y;
                }

                Mesh* mesh = new Mesh();
                mesh->upload(adjusted, prim.indices);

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
                    mat.baseColor[0] = 1.0f;
                    mat.baseColor[1] = 1.0f;
                    mat.baseColor[2] = 1.0f;
                }

                carModel.addMesh(mesh, mat);
            }

            carLoadedFromGltf = true;
            LOGI("Loaded real 3D car '%s' (%s) with %zu primitives, scale=%.2f",
                 entry.name, entry.path, gltf.primitives.size(), targetScale);
            return true;
        }
    }

    // Fallback box only if GLB missing
    LOGE("Falling back to cube mesh for %s", entry.path);
    Mesh* fallback = renderer.createCubeMesh(2.0f);
    MeshMaterial mat;
    mat.baseColor[0] = 0.85f;
    mat.baseColor[1] = 0.14f;
    mat.baseColor[2] = 0.12f;
    mat.baseColor[3] = 1.0f;
    carModel.addMesh(fallback, mat);
    carModel.setScale(1.0f, 0.5f, 2.0f);
    return false;
}

void Engine::nextCar() {
    if (!isInitialized) return;
    loadCarModel((selectedCarIndex + 1) % kNumCars);
    carModel.setPosition(vehicle.getPosition());
    carModel.setRotation(vehicle.getHeading(), Vector3(0, 1, 0));
}

std::string Engine::getSelectedCarName() const {
    return kCars[selectedCarIndex].name;
}

void Engine::resize(int width, int height) {
    screenWidth = width;
    screenHeight = height;
    renderer.resize(width, height);
    LOGI("Screen resized to: %dx%d", width, height);
}

void Engine::update(float deltaTime) {
    if (!isInitialized) return;

    if (deltaTime < 0.0f) deltaTime = 0.0f;
    if (deltaTime > 0.05f) deltaTime = 0.05f;

    gameTime += deltaTime;

    switch (gameState) {
        case GameState::MENU:
            updateMenu(deltaTime);
            break;
        case GameState::RACING:
            updateRacing(deltaTime);
            break;
        case GameState::PAUSED:
            break;
        case GameState::FINISHED:
            updateCamera(deltaTime, false);
            break;
        default:
            break;
    }
}

void Engine::updateMenu(float deltaTime) {
    (void)deltaTime;
    // Showcase orbit camera around the selected car at the start/finish line
    Vector3 carPos = vehicle.getPosition();
    float angle = gameTime * 0.45f;
    float camX = carPos.x + std::cos(angle) * 9.5f;
    float camZ = carPos.z + std::sin(angle) * 9.5f;
    renderer.getCamera().lookAt(
        Vector3(camX, carPos.y + 3.6f, camZ),
        carPos + Vector3(0.0f, 0.8f, 0.0f),
        Vector3(0.0f, 1.0f, 0.0f));
}

void Engine::updateRacing(float deltaTime) {
    handleInput(deltaTime);
    vehicle.update(deltaTime);

    raceState.raceTime += deltaTime;
    raceState.currentLapTime += deltaTime;

    // Oriented track barrier collision with smooth sliding pushback
    CollisionHit hit = track.resolveCollision(vehicle.getPosition(), 1.3f);
    if (hit.hit) {
        vehicle.applyCollisionResponse(hit.pushback, hit.normal);
    }

    checkCheckpoints();

    // Update car model transform
    carModel.setPosition(vehicle.getPosition());
    carModel.setRotation(vehicle.getHeading(), Vector3(0, 1, 0));

    updateCamera(deltaTime, false);
}

void Engine::handleInput(float deltaTime) {
    float steer = 0.0f;
    float gas = 0.0f;
    float brake = 0.0f;

    // Virtual button controls take priority if active
    if (inputState.buttonSteerLeft) steer -= 1.0f;
    if (inputState.buttonSteerRight) steer += 1.0f;
    if (inputState.buttonGas) gas = 1.0f;
    if (inputState.buttonBrake) brake = 1.0f;

    // Also support direct multi-touch regions on the GL canvas
    float w = static_cast<float>(screenWidth > 0 ? screenWidth : 1);
    float h = static_cast<float>(screenHeight > 0 ? screenHeight : 1);
    for (const auto& pt : inputState.pointers) {
        float nx = pt.x / w;
        float ny = pt.y / h;
        if (nx < 0.5f) {
            steer += (nx < 0.25f) ? -1.0f : 1.0f;
        } else {
            if (ny < 0.55f) {
                gas = 1.0f;
            } else {
                brake = 1.0f;
            }
        }
    }

    steer = std::max(-1.0f, std::min(1.0f, steer));

    // Smooth steering response
    float steerBlend = 1.0f - std::exp(-14.0f * deltaTime);
    inputState.steeringInput += (steer - inputState.steeringInput) * steerBlend;
    inputState.accelerationInput = gas;
    inputState.brakeInput = brake;

    vehicle.setControls(inputState.accelerationInput,
                        inputState.brakeInput,
                        inputState.steeringInput);
}

void Engine::updateCamera(float deltaTime, bool snap) {
    Vector3 carPos = vehicle.getPosition();
    Vector3 forward = vehicle.getForward();

    float dist = 9.2f;
    float height = 3.8f;
    Vector3 desiredPos = carPos - forward * dist + Vector3(0.0f, height, 0.0f);
    Vector3 desiredTarget = carPos + forward * 4.0f + Vector3(0.0f, 1.0f, 0.0f);

    if (snap) {
        renderer.getCamera().lookAt(desiredPos, desiredTarget, Vector3(0.0f, 1.0f, 0.0f));
    } else {
        float smooth = 1.0f - std::exp(-8.0f * deltaTime);
        Vector3 curPos = renderer.getCamera().getPosition();
        Vector3 curTgt = renderer.getCamera().getTarget();
        renderer.getCamera().lookAt(
            Vector3::lerp(curPos, desiredPos, smooth),
            Vector3::lerp(curTgt, desiredTarget, smooth),
            Vector3(0.0f, 1.0f, 0.0f));
    }
}

void Engine::checkCheckpoints() {
    int cpIdx = track.getCheckpointIndex(vehicle.getPosition());
    int cpCount = track.getCheckpointCount();
    if (cpIdx < 0 || cpCount <= 1) return;

    if (cpIdx == raceState.nextCheckpoint) {
        if (cpIdx == 0) {
            raceState.currentLap++;
            if (raceState.currentLapTime < raceState.bestLapTime || raceState.bestLapTime <= 0.0f) {
                raceState.bestLapTime = raceState.currentLapTime;
            }
            raceState.currentLapTime = 0.0f;
            LOGI("Lap %d/%d completed!", raceState.currentLap, raceState.totalLaps);

            if (raceState.currentLap >= raceState.totalLaps) {
                raceState.finished = true;
                gameState = GameState::FINISHED;
                LOGI("Race finished! Total time: %.2f s", raceState.raceTime);
            }
        }
        raceState.nextCheckpoint = (cpIdx + 1) % cpCount;
    }
}

void Engine::render() {
    if (!isInitialized) return;

    renderer.beginFrame();
    track.draw(renderer.getShader());

    // Always draw the car (showcased on the MENU orbit camera too!)
    renderer.renderModel(carModel);

    renderer.endFrame();
}

void Engine::shutdown() {
    if (isInitialized) {
        LOGI("Shutting down engine...");
        track.destroy();
        carModel.destroy();
        renderer.shutdown();
        isInitialized = false;
    }
}

void Engine::onPointerDown(int pointerId, float x, float y) {
    if (gameState == GameState::MENU) {
        startRace();
        return;
    }
    if (gameState == GameState::FINISHED) {
        startRace();
        return;
    }

    for (auto& pt : inputState.pointers) {
        if (pt.id == pointerId) {
            pt.x = x;
            pt.y = y;
            return;
        }
    }
    inputState.pointers.push_back({pointerId, x, y});
}

void Engine::onPointerMove(int pointerId, float x, float y) {
    for (auto& pt : inputState.pointers) {
        if (pt.id == pointerId) {
            pt.x = x;
            pt.y = y;
            return;
        }
    }
}

void Engine::onPointerUp(int pointerId) {
    inputState.pointers.erase(
        std::remove_if(inputState.pointers.begin(), inputState.pointers.end(),
                       [pointerId](const TouchPointer& pt) { return pt.id == pointerId; }),
        inputState.pointers.end());
}

void Engine::onTouchDown(float x, float y) {
    onPointerDown(0, x, y);
}

void Engine::onTouchMove(float x, float y) {
    onPointerMove(0, x, y);
}

void Engine::onTouchUp(float x, float y) {
    (void)x;
    (void)y;
    onPointerUp(0);
}

void Engine::setControls(bool steerLeft, bool steerRight, bool gas, bool brake) {
    inputState.buttonSteerLeft = steerLeft;
    inputState.buttonSteerRight = steerRight;
    inputState.buttonGas = gas;
    inputState.buttonBrake = brake;
}

void Engine::startRace() {
    LOGI("Starting race with car '%s'...", kCars[selectedCarIndex].name);
    resetRace();
    gameState = GameState::RACING;
    updateCamera(0.0f, true);
}

void Engine::restartRace() {
    startRace();
}

void Engine::pauseGame() {
    if (gameState == GameState::RACING) {
        gameState = GameState::PAUSED;
    }
}

void Engine::resumeGame() {
    if (gameState == GameState::PAUSED) {
        gameState = GameState::RACING;
    }
}

void Engine::resetRace() {
    Vector3 startPos = track.getStartPosition();
    float startRot = track.getStartRotation();

    vehicle.reset(startPos, startRot);
    carModel.setPosition(startPos);
    carModel.setRotation(startRot, Vector3(0, 1, 0));

    inputState.pointers.clear();
    inputState.steeringInput = 0.0f;
    inputState.accelerationInput = 0.0f;
    inputState.brakeInput = 0.0f;
    inputState.buttonSteerLeft = false;
    inputState.buttonSteerRight = false;
    inputState.buttonGas = false;
    inputState.buttonBrake = false;

    raceState = RaceState{};
    raceState.totalLaps = track.getTotalLaps();
    raceState.nextCheckpoint = 1;
}

} // namespace RacingEngine
