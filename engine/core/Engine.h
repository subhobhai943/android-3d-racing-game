#ifndef ENGINE_H
#define ENGINE_H

#include <GLES3/gl3.h>
#include <EGL/egl.h>
#include <android/asset_manager.h>
#include <string>
#include <vector>
#include "Renderer.h"
#include "Camera.h"
#include "Track.h"
#include "Vehicle.h"
#include "Mesh.h"

namespace RacingEngine {

enum class GameState {
    MENU = 0,
    LOADING = 1,
    RACING = 2,
    PAUSED = 3,
    FINISHED = 4
};

struct TouchPointer {
    int id = -1;
    float x = 0.0f;
    float y = 0.0f;
};

struct InputState {
    std::vector<TouchPointer> pointers;
    float steeringInput = 0.0f;    // -1 (left) to +1 (right)
    float accelerationInput = 0.0f; // 0 to 1
    float brakeInput = 0.0f;        // 0 to 1
    bool buttonSteerLeft = false;
    bool buttonSteerRight = false;
    bool buttonGas = false;
    bool buttonBrake = false;
};

struct RaceState {
    int currentLap = 0;
    int totalLaps = 3;
    int nextCheckpoint = 1;
    float raceTime = 0.0f;
    float bestLapTime = 0.0f;
    float currentLapTime = 0.0f;
    bool finished = false;
};

class Engine {
public:
    Engine();
    ~Engine();

    bool initialize(AAssetManager* assetManager);
    void resize(int width, int height);
    void update(float deltaTime);
    void render();
    void shutdown();

    // Multi-touch input handling
    void onPointerDown(int pointerId, float x, float y);
    void onPointerMove(int pointerId, float x, float y);
    void onPointerUp(int pointerId);
    void onTouchDown(float x, float y);
    void onTouchMove(float x, float y);
    void onTouchUp(float x, float y);

    // Virtual button controls
    void setControls(bool steerLeft, bool steerRight, bool gas, bool brake);

    // Game state & car selection
    GameState getGameState() const { return gameState; }
    void startRace();
    void pauseGame();
    void resumeGame();
    void restartRace();
    void nextCar();
    int getSelectedCarIndex() const { return selectedCarIndex; }
    std::string getSelectedCarName() const;

    // For HUD display
    float getSpeed() const { return vehicle.getSpeed(); }
    int getCurrentLap() const { return raceState.currentLap; }
    int getTotalLaps() const { return raceState.totalLaps; }
    float getRaceTime() const { return raceState.raceTime; }
    float getBestLapTime() const { return raceState.bestLapTime; }
    bool isRaceFinished() const { return raceState.finished; }

private:
    int screenWidth;
    int screenHeight;
    AAssetManager* assetManager;

    bool isInitialized;
    float gameTime;

    Renderer renderer;
    Vehicle vehicle;
    Track track;
    InputState inputState;
    RaceState raceState;
    GameState gameState;

    Model carModel;
    int selectedCarIndex;
    bool carLoadedFromGltf;

    bool loadCarModel(int index);
    void updateMenu(float deltaTime);
    void updateRacing(float deltaTime);
    void handleInput(float deltaTime);
    void updateCamera(float deltaTime, bool snap = false);
    void checkCheckpoints();
    void resetRace();
};

} // namespace RacingEngine

#endif // ENGINE_H
