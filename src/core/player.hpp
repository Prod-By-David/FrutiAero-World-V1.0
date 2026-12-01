// First-person character controller: no physics engine, just gravity, a terrain lookup and AABB push-out.
#pragma once
#include "core/mathx.hpp"
#include "core/world.hpp"

namespace fruti {

struct PlayerParams {
    float walkSpeed = 7.5f;
    float sprintMultiplier = 1.8f;
    float jumpSpeed = 8.5f;
    float gravity = 24.0f;
    float radius = 0.45f;
    float eyeHeight = 1.7f;
    float acceleration = 12.0f;
};

struct PlayerInput {
    float strafe = 0.0f;   // +1 = right
    float forward = 0.0f;  // +1 = forward
    bool jump = false;
    bool sprint = false;
};

class Player {
public:
    Vec3 pos{0, 2, 0};  // feet position
    Vec3 vel{0, 0, 0};
    float yaw = 0.0f;
    float pitch = 0.0f;
    bool onGround = false;
    bool inWater = false;
    bool justJumped = false;
    float bobPhase = 0.0f;

    void look(float dYaw, float dPitch);
    void update(float dt, const PlayerInput& in, const World& world, const PlayerParams& p);

    Vec3 eye(const PlayerParams& p) const;
    Vec3 chest() const { return pos + Vec3{0, 1.0f, 0}; }
    Vec3 forward() const { return forwardFromYawPitch(yaw, pitch); }
};

}  // namespace fruti
