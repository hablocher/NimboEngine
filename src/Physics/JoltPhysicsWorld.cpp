/**
 * @file
 * @brief Adaptador Jolt Physics para corpos rígidos e raycast da engine.
 * @see https://jrouwe.github.io/JoltPhysics/
 */
#include "nimbo/physics/JoltPhysicsWorld.h"
#include "nimbo/core/Logger.h"

#include <Jolt/Jolt.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <string>
#include <unordered_map>

namespace nimbo::physics {
namespace {

using namespace JPH::literals;

constexpr JPH::ObjectLayer kStaticLayer = 0;
constexpr JPH::ObjectLayer kMovingLayer = 1;
const JPH::BroadPhaseLayer kStaticBroadPhaseLayer(0);
const JPH::BroadPhaseLayer kMovingBroadPhaseLayer(1);

class BroadPhaseLayerInterface final : public JPH::BroadPhaseLayerInterface {
public:
    JPH::uint GetNumBroadPhaseLayers() const override {
        return 2;
    }

    JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer layer) const override {
        return layer == kMovingLayer ? kMovingBroadPhaseLayer : kStaticBroadPhaseLayer;
    }

    const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer layer) const override {
        return layer == kMovingBroadPhaseLayer ? "Moving" : "Static";
    }
};

class ObjectVsBroadPhaseLayerFilter final : public JPH::ObjectVsBroadPhaseLayerFilter {
public:
    bool ShouldCollide(
        JPH::ObjectLayer layer,
        JPH::BroadPhaseLayer broadPhaseLayer) const override {
        return layer == kMovingLayer
            || (layer == kStaticLayer && broadPhaseLayer == kMovingBroadPhaseLayer);
    }
};

class ObjectLayerPairFilter final : public JPH::ObjectLayerPairFilter {
public:
    bool ShouldCollide(JPH::ObjectLayer left, JPH::ObjectLayer right) const override {
        return left != right || left == kMovingLayer;
    }
};

std::string formatJoltMessage(const char* format, va_list arguments) {
    char buffer[1024];
    std::vsnprintf(buffer, sizeof(buffer), format, arguments);
    buffer[sizeof(buffer) - 1] = '\0';
    return buffer;
}

void traceImpl(const char* format, ...) {
    va_list arguments;
    va_start(arguments, format);
    const std::string message = formatJoltMessage(format, arguments);
    va_end(arguments);
    nimbo::core::logInfo("Jolt: " + message);
}

#ifdef JPH_ENABLE_ASSERTS
bool assertImpl(
    const char* expression,
    const char* message,
    const char* file,
    JPH::uint line) {
    nimbo::core::logError(
        "Jolt assertion at " + std::string(file) + ":" + std::to_string(line)
        + " (" + expression + "): " + (message == nullptr ? "" : message));
    return false;
}
#endif

} // namespace

class JoltPhysicsWorld::Impl {
public:
    struct Runtime {
        Runtime() {
            nimbo::core::logInfo("Jolt runtime: registering allocator");
            JPH::RegisterDefaultAllocator();
            JPH::Trace = traceImpl;
#ifdef JPH_ENABLE_ASSERTS
            JPH::AssertFailed = assertImpl;
#endif
            JPH::Factory::sInstance = new JPH::Factory();
            JPH::RegisterTypes();
            nimbo::core::logInfo("Jolt runtime: ready");
        }

        ~Runtime() {
            nimbo::core::logInfo("Jolt runtime: shutting down");
            JPH::UnregisterTypes();
            delete JPH::Factory::sInstance;
            JPH::Factory::sInstance = nullptr;
        }
    };

    Impl()
        : jobSystem(JPH::cMaxPhysicsJobs)
        , tempAllocator(10 * 1024 * 1024) {
        physicsSystem = std::make_unique<JPH::PhysicsSystem>();
        physicsSystem->Init(
            1024,
            0,
            1024,
            1024,
            broadPhaseLayers,
            objectVsBroadPhaseLayerFilter,
            objectLayerPairFilter);
        nimbo::core::logInfo("Jolt physics world initialized");
    }

    ~Impl() {
        physicsSystem.reset();
    }

    Runtime runtime;
    std::unique_ptr<JPH::PhysicsSystem> physicsSystem;
    BroadPhaseLayerInterface broadPhaseLayers;
    ObjectVsBroadPhaseLayerFilter objectVsBroadPhaseLayerFilter;
    ObjectLayerPairFilter objectLayerPairFilter;
    JPH::TempAllocatorImpl tempAllocator;
    JPH::JobSystemSingleThreaded jobSystem;
    std::unordered_map<BodyHandle, bool> bodies;
};

JoltPhysicsWorld::JoltPhysicsWorld()
    : impl_(std::make_unique<Impl>()) {}

JoltPhysicsWorld::~JoltPhysicsWorld() = default;

void JoltPhysicsWorld::step(float deltaSeconds) {
    const float frameTime = std::clamp(deltaSeconds, 0.0F, 0.1F);
    impl_->physicsSystem->Update(frameTime, 1, &impl_->tempAllocator, &impl_->jobSystem);
}

RaycastHit JoltPhysicsWorld::raycast(
    Vector3 origin, Vector3 direction, float distance) const {
    const JPH::RVec3 joltOrigin(origin.x, origin.y, origin.z);
    const JPH::Vec3 joltDirection(direction.x, direction.y, direction.z);
    const JPH::RRayCast ray(joltOrigin, joltDirection * distance);
    JPH::RayCastResult result;
    if (!impl_->physicsSystem->GetNarrowPhaseQuery().CastRay(ray, result)) {
        return {};
    }
    const JPH::RVec3 hitPosition = ray.GetPointOnRay(result.mFraction);
    Vector3 normal{};
    const JPH::BodyLockRead lock(
        impl_->physicsSystem->GetBodyLockInterface(), result.mBodyID);
    if (lock.Succeeded()) {
        const JPH::Vec3 joltNormal =
            lock.GetBody().GetWorldSpaceSurfaceNormal(result.mSubShapeID2, hitPosition);
        normal = {joltNormal.GetX(), joltNormal.GetY(), joltNormal.GetZ()};
    }
    return {
        true,
        static_cast<std::uint64_t>(result.mBodyID.GetIndexAndSequenceNumber()),
        {static_cast<float>(hitPosition.GetX()),
         static_cast<float>(hitPosition.GetY()),
         static_cast<float>(hitPosition.GetZ())},
        normal};
}

bool JoltPhysicsWorld::createBox(
    BodyHandle& handle,
    Vector3 position,
    Vector3 halfExtent,
    bool dynamic,
    float restitution,
    float friction) {
    const JPH::RefConst<JPH::BoxShapeSettings> shapeSettings =
        new JPH::BoxShapeSettings(
            JPH::Vec3(halfExtent.x, halfExtent.y, halfExtent.z));
    JPH::BodyCreationSettings settings(
        shapeSettings.GetPtr(),
        JPH::RVec3(position.x, position.y, position.z),
        JPH::Quat::sIdentity(),
        dynamic ? JPH::EMotionType::Dynamic : JPH::EMotionType::Static,
        dynamic ? kMovingLayer : kStaticLayer);
    settings.mRestitution = std::clamp(restitution, 0.0F, 1.0F);
    settings.mFriction = std::clamp(friction, 0.0F, 1.0F);
    JPH::Body* body = impl_->physicsSystem->GetBodyInterface().CreateBody(settings);
    if (body == nullptr) {
        return false;
    }
    const JPH::BodyID bodyId = body->GetID();
    impl_->physicsSystem->GetBodyInterface().AddBody(
        bodyId,
        dynamic ? JPH::EActivation::Activate : JPH::EActivation::DontActivate);
    handle = bodyId.GetIndexAndSequenceNumber();
    impl_->bodies.emplace(handle, dynamic);
    nimbo::core::logInfo(
        std::string("Jolt box created: ") + std::to_string(handle));
    return true;
}

bool JoltPhysicsWorld::createOrientedBox(
    BodyHandle& handle,
    Vector3 position,
    Vector3 halfExtent,
    Quaternion rotation,
    bool dynamic,
    float restitution,
    float friction) {
    const JPH::RefConst<JPH::BoxShapeSettings> shapeSettings =
        new JPH::BoxShapeSettings(
            JPH::Vec3(halfExtent.x, halfExtent.y, halfExtent.z));
    const JPH::Quat joltQuat(rotation.x, rotation.y, rotation.z, rotation.w);
    JPH::BodyCreationSettings settings(
        shapeSettings.GetPtr(),
        JPH::RVec3(position.x, position.y, position.z),
        joltQuat.Normalized(),
        dynamic ? JPH::EMotionType::Dynamic : JPH::EMotionType::Static,
        dynamic ? kMovingLayer : kStaticLayer);
    settings.mRestitution = std::clamp(restitution, 0.0F, 1.0F);
    settings.mFriction = std::clamp(friction, 0.0F, 1.0F);
    JPH::Body* body = impl_->physicsSystem->GetBodyInterface().CreateBody(settings);
    if (body == nullptr) {
        return false;
    }
    const JPH::BodyID bodyId = body->GetID();
    impl_->physicsSystem->GetBodyInterface().AddBody(
        bodyId,
        dynamic ? JPH::EActivation::Activate : JPH::EActivation::DontActivate);
    handle = bodyId.GetIndexAndSequenceNumber();
    impl_->bodies.emplace(handle, dynamic);
    nimbo::core::logInfo(
        std::string("Jolt oriented box created: ") + std::to_string(handle));
    return true;
}

void JoltPhysicsWorld::destroyBody(BodyHandle handle) {
    if (impl_->bodies.erase(handle) == 0) {
        return;
    }
    const JPH::BodyID bodyId(handle);
    auto& bodyInterface = impl_->physicsSystem->GetBodyInterface();
    bodyInterface.RemoveBody(bodyId);
    bodyInterface.DestroyBody(bodyId);
    nimbo::core::logInfo(
        std::string("Jolt body destroyed: ") + std::to_string(handle));
}

void JoltPhysicsWorld::setLinearVelocity(BodyHandle handle, Vector3 velocity) {
    const JPH::BodyID bodyId(handle);
    impl_->physicsSystem->GetBodyInterface().SetLinearVelocity(
        bodyId, JPH::Vec3(velocity.x, velocity.y, velocity.z));
}

Vector3 JoltPhysicsWorld::bodyPosition(BodyHandle handle) const {
    const JPH::BodyID bodyId(handle);
    const JPH::RVec3 position =
        impl_->physicsSystem->GetBodyInterface().GetPosition(bodyId);
    return {
        static_cast<float>(position.GetX()),
        static_cast<float>(position.GetY()),
        static_cast<float>(position.GetZ())};
}

Vector3 JoltPhysicsWorld::bodyLinearVelocity(BodyHandle handle) const {
    const JPH::BodyID bodyId(handle);
    const JPH::Vec3 velocity =
        impl_->physicsSystem->GetBodyInterface().GetLinearVelocity(bodyId);
    return {velocity.GetX(), velocity.GetY(), velocity.GetZ()};
}

PhysicsMetrics JoltPhysicsWorld::metrics() const {
    PhysicsMetrics result;
    result.activeBodies = impl_->bodies.size();
    for (const auto& [handle, dynamic] : impl_->bodies) {
        static_cast<void>(handle);
        result.dynamicBodies += dynamic ? 1U : 0U;
    }
    return result;
}

} // namespace nimbo::physics
