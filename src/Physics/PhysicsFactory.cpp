/** @file
 * @brief Registro e criação da fábrica substituível de física. */
#include "nimbo/physics/RigidBodyWorld.h"

#ifdef NIMBO_USE_JOLT
#include "nimbo/physics/JoltPhysicsWorld.h"
#endif

namespace nimbo::physics {
namespace {

std::function<std::unique_ptr<IRigidBodyWorld>()>& factory() {
    static std::function<std::unique_ptr<IRigidBodyWorld>()> value;
    return value;
}

} // namespace

void setDefaultPhysicsFactory(std::function<std::unique_ptr<IRigidBodyWorld>()> value) {
    factory() = std::move(value);
}

std::unique_ptr<IRigidBodyWorld> createDefaultRigidBodyWorld() {
    if (factory()) return factory()();
#ifdef NIMBO_USE_JOLT
    return std::make_unique<JoltPhysicsWorld>();
#else
    return nullptr;
#endif
}

} // namespace nimbo::physics
