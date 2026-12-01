#include "core/player.hpp"

namespace fruti {
namespace {
constexpr float kWorldLimit = 298.0f;

void pushOutOfColliders(Vec3& pos, float r, const World& world) {
    for (const Aabb& b : world.colliders) {
        if (pos.y > b.maxY) continue;
        const float cx = clampf(pos.x, b.minX, b.maxX);
        const float cz = clampf(pos.z, b.minZ, b.maxZ);
        const float dx = pos.x - cx, dz = pos.z - cz;
        const float d2 = dx * dx + dz * dz;
        if (d2 >= r * r) continue;
        if (d2 > 1e-8f) {
            const float d = std::sqrt(d2);
            pos.x = cx + dx / d * r;
            pos.z = cz + dz / d * r;
        } else {
            // Centre is inside the box: leave through the closest face.
            const float l = pos.x - b.minX, rr = b.maxX - pos.x, t = pos.z - b.minZ, bt = b.maxZ - pos.z;
            const float m = std::min(std::min(l, rr), std::min(t, bt));
            if (m == l) pos.x = b.minX - r;
            else if (m == rr) pos.x = b.maxX + r;
            else if (m == t) pos.z = b.minZ - r;
            else pos.z = b.maxZ + r;
        }
    }
}
}  // namespace

void Player::look(float dYaw, float dPitch) {
    yaw += dYaw;
    pitch = clampf(pitch + dPitch, -1.5f, 1.5f);
    // Keep yaw bounded so long sessions never lose float precision.
    if (yaw > kPi) yaw -= 2.0f * kPi;
    if (yaw < -kPi) yaw += 2.0f * kPi;
}

Vec3 Player::eye(const PlayerParams& p) const {
    const float speed = std::sqrt(vel.x * vel.x + vel.z * vel.z);
    const float bob = onGround ? std::sin(bobPhase * 2.0f) * 0.035f * clampf(speed / p.walkSpeed, 0.0f, 1.5f) : 0.0f;
    return pos + Vec3{0, p.eyeHeight + bob, 0};
}

void Player::update(float dt, const PlayerInput& in, const World& world, const PlayerParams& p) {
    justJumped = false;

    const float sy = std::sin(yaw), cy = std::cos(yaw);
    const Vec3 fwd{-sy, 0.0f, -cy}, right{cy, 0.0f, -sy};
    Vec3 wish = fwd * in.forward + right * in.strafe;
    const float len = length(wish);
    if (len > 1.0f) wish = wish / len;

    const float speed = p.walkSpeed * (in.sprint ? p.sprintMultiplier : 1.0f) * (inWater ? 0.55f : 1.0f);
    const float k = std::min(1.0f, p.acceleration * dt);
    vel.x += (wish.x * speed - vel.x) * k;
    vel.z += (wish.z * speed - vel.z) * k;

    vel.y -= (inWater ? p.gravity * 0.3f : p.gravity) * dt;
    if (inWater) vel.y *= 1.0f - std::min(1.0f, 2.5f * dt);
    if (in.jump) {
        if (onGround) {
            vel.y = p.jumpSpeed;
            onGround = false;
            justJumped = true;
        } else if (inWater) {
            vel.y = std::max(vel.y, 3.5f);  // swim stroke
        }
    }

    pos += vel * dt;
    pos.x = clampf(pos.x, -kWorldLimit, kWorldLimit);
    pos.z = clampf(pos.z, -kWorldLimit, kWorldLimit);
    pushOutOfColliders(pos, p.radius, world);

    // Ground contact is a single O(1) terrain lookup.
    const float ground = world.terrain.walkHeight(pos.x, pos.z);
    onGround = false;
    if (pos.y <= ground) {
        pos.y = ground;
        if (vel.y < 0.0f) vel.y = 0.0f;
        onGround = true;
    }
    inWater = pos.y < Terrain::kWaterLevel - 0.15f;

    if (onGround) bobPhase += std::sqrt(vel.x * vel.x + vel.z * vel.z) * dt * 1.6f;
}

}  // namespace fruti
