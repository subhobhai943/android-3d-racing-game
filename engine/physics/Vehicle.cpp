#include "Vehicle.h"
#include <algorithm>
#include <cmath>

namespace RacingEngine {

Vehicle::Vehicle()
    : position(0.0f, 0.0f, 0.0f),
      velocity(0.0f, 0.0f, 0.0f),
      yaw(0.0f),
      forwardSpeed(0.0f),
      throttleInput(0.0f),
      brakeInput(0.0f),
      steerInput(0.0f) {}

void Vehicle::reset(const Vector3& startPos, float startYaw) {
    position = startPos;
    velocity = Vector3(0.0f, 0.0f, 0.0f);
    yaw = startYaw;
    forwardSpeed = 0.0f;
    throttleInput = 0.0f;
    brakeInput = 0.0f;
    steerInput = 0.0f;
}

void Vehicle::setControls(float throttle, float brake, float steer) {
    throttleInput = std::max(0.0f, std::min(1.0f, throttle));
    brakeInput = std::max(0.0f, std::min(1.0f, brake));
    steerInput = std::max(-1.0f, std::min(1.0f, steer));
}

Vector3 Vehicle::getForward() const {
    return Vector3(std::sin(yaw), 0.0f, std::cos(yaw));
}

float Vehicle::getSpeed() const {
    return std::sqrt(velocity.x * velocity.x + velocity.z * velocity.z);
}

void Vehicle::update(float deltaTime) {
    if (deltaTime <= 0.0f) return;

    // 1. Update heading based on speed (steerInput: -1 = left/+yaw, +1 = right/-yaw)
    float absSpeed = std::fabs(forwardSpeed);
    if (absSpeed > 0.25f) {
        float speedFactor = std::min(1.0f, absSpeed / 8.0f);
        // Slightly reduce turn rate at top speed for stability
        float highSpeedScale = 1.0f - 0.28f * std::min(1.0f, absSpeed / specs.maxSpeed);
        float dirSign = (forwardSpeed >= 0.0f) ? 1.0f : -1.0f;
        yaw -= steerInput * specs.turnRate * speedFactor * highSpeedScale * dirSign * deltaTime;
    }

    // 2. Longitudinal acceleration / braking / reverse
    if (throttleInput > 0.01f) {
        if (forwardSpeed < 0.0f) {
            forwardSpeed += specs.brakeRate * throttleInput * deltaTime;
        } else {
            forwardSpeed += specs.accelerationRate * throttleInput * deltaTime;
        }
    }

    if (brakeInput > 0.01f) {
        if (forwardSpeed > 0.5f) {
            forwardSpeed -= specs.brakeRate * brakeInput * deltaTime;
            if (forwardSpeed < 0.0f) forwardSpeed = 0.0f;
        } else {
            // Allow gentle reversing when nearly stopped
            forwardSpeed -= specs.accelerationRate * 0.45f * brakeInput * deltaTime;
        }
    }

    // 3. Coasting rolling friction when neither throttle nor brake is pressed
    if (throttleInput <= 0.01f && brakeInput <= 0.01f) {
        if (forwardSpeed > 0.0f) {
            forwardSpeed = std::max(0.0f, forwardSpeed - specs.rollingFriction * deltaTime);
        } else if (forwardSpeed < 0.0f) {
            forwardSpeed = std::min(0.0f, forwardSpeed + specs.rollingFriction * deltaTime);
        }
    }

    // 4. Framerate-independent aerodynamic drag
    forwardSpeed *= std::exp(-specs.dragCoeff * deltaTime);

    // 5. Clamp speeds
    forwardSpeed = std::max(-specs.maxReverseSpeed, std::min(specs.maxSpeed, forwardSpeed));

    // 6. Blend actual velocity toward forward heading (smooth arcade grip / subtle drift)
    Vector3 forward = getForward();
    Vector3 desiredVel = forward * forwardSpeed;
    float gripBlend = 1.0f - std::exp(-specs.grip * deltaTime);
    velocity.x += (desiredVel.x - velocity.x) * gripBlend;
    velocity.z += (desiredVel.z - velocity.z) * gripBlend;
    velocity.y = 0.0f;

    // 7. Integrate position
    position.x += velocity.x * deltaTime;
    position.z += velocity.z * deltaTime;
    position.y = 0.0f;
}

void Vehicle::applyCollisionResponse(const Vector3& pushback, const Vector3& wallNormal) {
    position.x += pushback.x;
    position.z += pushback.z;

    float vDotN = velocity.x * wallNormal.x + velocity.z * wallNormal.z;
    if (vDotN < 0.0f) {
        // Remove velocity component going into the wall + slight scrape slowdown
        velocity.x -= 1.25f * vDotN * wallNormal.x;
        velocity.z -= 1.25f * vDotN * wallNormal.z;
        velocity.x *= 0.85f;
        velocity.z *= 0.85f;

        Vector3 fwd = getForward();
        forwardSpeed = velocity.x * fwd.x + velocity.z * fwd.z;
    }
}

} // namespace RacingEngine
