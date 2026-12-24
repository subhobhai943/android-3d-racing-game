#ifndef VEHICLE_H
#define VEHICLE_H

#include "Vector3.h"

namespace RacingEngine {

struct VehicleSpecs {
    float maxSpeed = 56.0f;         // m/s (~201 km/h)
    float maxReverseSpeed = 14.0f;  // m/s
    float accelerationRate = 22.0f; // m/s^2
    float brakeRate = 32.0f;        // m/s^2
    float turnRate = 2.15f;         // rad/s
    float dragCoeff = 0.35f;        // aerodynamic drag per second
    float rollingFriction = 4.5f;   // m/s^2 coasting deceleration
    float grip = 8.5f;              // lateral velocity damping per second
};

class Vehicle {
public:
    Vehicle();

    void reset(const Vector3& startPos, float startYaw);
    void update(float deltaTime);
    void setControls(float throttle, float brake, float steer);
    void applyCollisionResponse(const Vector3& pushback, const Vector3& wallNormal);

    void setSpecs(const VehicleSpecs& s) { specs = s; }
    const VehicleSpecs& getSpecs() const { return specs; }

    void setPosition(const Vector3& pos) { position = pos; }
    void setHeading(float yawRad) { yaw = yawRad; }

    Vector3 getPosition() const { return position; }
    Vector3 getVelocity() const { return velocity; }
    Vector3 getForward() const;
    float getHeading() const { return yaw; }
    float getSpeed() const;
    float getForwardSpeed() const { return forwardSpeed; }
    float getSteeringAngle() const { return steerInput; }

private:
    Vector3 position;
    Vector3 velocity;
    float yaw;           // radians, 0 faces +Z, positive turns left (+X)
    float forwardSpeed;  // signed speed along forward vector

    float throttleInput; // 0..1
    float brakeInput;    // 0..1
    float steerInput;    // -1 (left) .. +1 (right)

    VehicleSpecs specs;
};

} // namespace RacingEngine

#endif // VEHICLE_H
