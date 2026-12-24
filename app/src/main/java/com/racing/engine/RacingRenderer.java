package com.racing.engine;

import android.content.res.AssetManager;
import android.opengl.GLSurfaceView;
import android.view.MotionEvent;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

public class RacingRenderer implements GLSurfaceView.Renderer {
    private final AssetManager assetManager;
    private long lastFrameTimeNanos;
    private int surfaceWidth;
    private int surfaceHeight;

    // HUD data (written on GL thread, read on UI thread)
    private volatile float currentSpeed;
    private volatile int currentLap;
    private volatile int totalLaps = 3;
    private volatile float raceTime;
    private volatile boolean raceFinished;
    private volatile int gameState;
    private volatile String carName = "Redemoinho 22";
    private volatile boolean initialized;

    public RacingRenderer(AssetManager assetManager) {
        this.assetManager = assetManager;
        this.lastFrameTimeNanos = System.nanoTime();
    }

    @Override
    public void onSurfaceCreated(GL10 gl, EGLConfig config) {
        nativeInit(assetManager);
        totalLaps = nativeGetTotalLaps();
        carName = nativeGetCarName();
        lastFrameTimeNanos = System.nanoTime();
        initialized = true;
    }

    @Override
    public void onSurfaceChanged(GL10 gl, int width, int height) {
        surfaceWidth = width;
        surfaceHeight = height;
        nativeResize(width, height);
    }

    @Override
    public void onDrawFrame(GL10 gl) {
        long now = System.nanoTime();
        float deltaTime = (now - lastFrameTimeNanos) / 1_000_000_000.0f;
        lastFrameTimeNanos = now;

        if (deltaTime < 0.0f || deltaTime > 0.1f) {
            deltaTime = 0.016f;
        }

        nativeUpdate(deltaTime);
        nativeRender();

        currentSpeed = nativeGetSpeed();
        currentLap = nativeGetLap();
        totalLaps = nativeGetTotalLaps();
        raceTime = nativeGetRaceTime();
        raceFinished = nativeIsFinished();
        gameState = nativeGetGameState();
    }

    public boolean handleTouchEvent(MotionEvent event) {
        if (!initialized) return false;

        int action = event.getActionMasked();
        int actionIndex = event.getActionIndex();

        switch (action) {
            case MotionEvent.ACTION_DOWN:
            case MotionEvent.ACTION_POINTER_DOWN: {
                int id = event.getPointerId(actionIndex);
                float x = event.getX(actionIndex);
                float y = event.getY(actionIndex);
                nativeOnPointerDown(id, x, y);
                return true;
            }
            case MotionEvent.ACTION_MOVE: {
                for (int i = 0; i < event.getPointerCount(); i++) {
                    int id = event.getPointerId(i);
                    nativeOnPointerMove(id, event.getX(i), event.getY(i));
                }
                return true;
            }
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_POINTER_UP: {
                int id = event.getPointerId(actionIndex);
                nativeOnPointerUp(id);
                return true;
            }
            case MotionEvent.ACTION_CANCEL: {
                for (int i = 0; i < event.getPointerCount(); i++) {
                    nativeOnPointerUp(event.getPointerId(i));
                }
                return true;
            }
        }
        return false;
    }

    public void setControls(boolean steerLeft, boolean steerRight, boolean gas, boolean brake) {
        if (!initialized) return;
        nativeSetControls(steerLeft, steerRight, gas, brake);
    }

    public void startRace() {
        if (!initialized) return;
        nativeStartRace();
    }

    public void pauseGame() {
        if (!initialized) return;
        nativePauseGame();
    }

    public void resumeGame() {
        if (!initialized) return;
        nativeResumeGame();
    }

    public void nextCar() {
        if (!initialized) return;
        nativeNextCar();
        carName = nativeGetCarName();
    }

    // HUD getters
    public float getCurrentSpeed() { return currentSpeed; }
    public int getCurrentLap() { return currentLap; }
    public int getTotalLaps() { return totalLaps; }
    public float getRaceTime() { return raceTime; }
    public boolean isRaceFinished() { return raceFinished; }
    public int getGameState() { return gameState; }
    public String getCarName() { return carName; }
    public int getSurfaceWidth() { return surfaceWidth; }
    public int getSurfaceHeight() { return surfaceHeight; }

    // Native methods
    private native void nativeInit(AssetManager assetManager);
    private native void nativeResize(int width, int height);
    private native void nativeUpdate(float deltaTime);
    private native void nativeRender();
    private native void nativeOnPointerDown(int pointerId, float x, float y);
    private native void nativeOnPointerMove(int pointerId, float x, float y);
    private native void nativeOnPointerUp(int pointerId);
    private native void nativeSetControls(boolean steerLeft, boolean steerRight, boolean gas, boolean brake);
    private native void nativeStartRace();
    private native void nativePauseGame();
    private native void nativeResumeGame();
    private native void nativeNextCar();
    private native String nativeGetCarName();
    private native float nativeGetSpeed();
    private native int nativeGetLap();
    private native int nativeGetTotalLaps();
    private native float nativeGetRaceTime();
    private native boolean nativeIsFinished();
    private native int nativeGetGameState();
}
