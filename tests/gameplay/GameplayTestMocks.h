#pragma once

#include "nimbo/renderer/ICamera.h"
#include "nimbo/renderer/IHud.h"
#include "nimbo/renderer/IScene.h"
#include "nimbo/renderer/ISceneNode.h"
#include "nimbo/physics/RigidBodyWorld.h"

#include <iostream>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace nimbo::test_support {

inline int g_failures = 0;

inline void expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++g_failures;
    }
}

class DummyNode final : public nimbo::renderer::ISceneNode {
public:
    void setPosition(nimbo::physics::Vector3 pos) override { pos_ = pos; }
    void setPosition(float x, float y, float z) override { pos_ = {x, y, z}; }
    nimbo::physics::Vector3 position() const override { return pos_; }

    void setOrientation(nimbo::physics::Quaternion) override {}
    void setOrientation(float pitch, float yaw, float) override {
        pitch_ = pitch;
        yaw_ = yaw;
    }

    void setScale(nimbo::physics::Vector3 s) override { scale_ = s; }
    void setScale(float x, float y, float z) override { scale_ = {x, y, z}; }

    void setVisible(bool v) override { visible_ = v; }
    void attachObject(nimbo::renderer::ISceneObject*) override {}
    void lookAt(nimbo::physics::Vector3 target) override { lookAtTarget_ = target; }

    nimbo::renderer::ISceneNode* createChildNode(std::string_view) override { return nullptr; }

    nimbo::physics::Vector3 pos_{};
    nimbo::physics::Vector3 scale_{1.0F, 1.0F, 1.0F};
    float pitch_{0.0F};
    float yaw_{0.0F};
    bool visible_{true};
    nimbo::physics::Vector3 lookAtTarget_{};
};

class DummyCamera final : public nimbo::renderer::ICamera {
public:
    explicit DummyCamera(nimbo::renderer::ISceneNode* node) : node_(node) {}

    void setNearClipDistance(float) override {}
    void setAutoAspectRatio(bool) override {}
    nimbo::renderer::ISceneNode* node() override { return node_; }

private:
    nimbo::renderer::ISceneNode* node_{nullptr};
};

class DummyPhysicsWorld final : public nimbo::physics::IRigidBodyWorld {
public:
    bool createBox(
        BodyHandle& handle,
        nimbo::physics::Vector3 position,
        nimbo::physics::Vector3,
        bool dynamic,
        float,
        float) override {
        handle = ++nextHandle_;
        positions_[handle] = position;
        active_[handle] = true;
        (void)dynamic;
        return true;
    }

    bool createOrientedBox(
        BodyHandle& handle,
        nimbo::physics::Vector3 position,
        nimbo::physics::Vector3,
        nimbo::physics::Quaternion,
        bool,
        float,
        float) override {
        handle = ++nextHandle_;
        positions_[handle] = position;
        active_[handle] = true;
        return true;
    }

    void destroyBody(BodyHandle handle) override {
        active_.erase(handle);
        positions_.erase(handle);
    }

    void setLinearVelocity(BodyHandle, nimbo::physics::Vector3) override {}

    nimbo::physics::Vector3 bodyPosition(BodyHandle handle) const override {
        auto it = positions_.find(handle);
        return it != positions_.end() ? it->second : nimbo::physics::Vector3{};
    }

    nimbo::physics::Vector3 bodyLinearVelocity(BodyHandle) const override {
        return nimbo::physics::Vector3{};
    }

    nimbo::physics::PhysicsMetrics metrics() const override {
        return {active_.size(), 0};
    }

    void step(float) override {}
    nimbo::physics::RaycastHit raycast(nimbo::physics::Vector3, nimbo::physics::Vector3, float) const override {
        return {};
    }

private:
    BodyHandle nextHandle_{0};
    std::unordered_map<BodyHandle, nimbo::physics::Vector3> positions_;
    std::unordered_map<BodyHandle, bool> active_;
};

class DummyHud final : public nimbo::renderer::IHud {
public:
    void setHelpText(std::string_view text) override { helpText_ = text; }
    void setHelpVisible(bool visible) noexcept override { helpVisible_ = visible; }
    bool isHelpVisible() const noexcept override { return helpVisible_; }

    void setStatusText(std::string_view text) override { statusText_ = text; }
    void setHudVisible(bool visible) noexcept override { hudVisible_ = visible; }
    bool isHudVisible() const noexcept override { return hudVisible_; }

    void setMouseCaptured(bool captured) noexcept override { mouseCaptured_ = captured; }
    bool isMouseCaptured() const noexcept override { return mouseCaptured_; }

    void hideCursor() override {}
    void showCursor() override {}
    void scrollHelp(float delta) override { scrollOffset_ += delta; }

    void setMenuVisible(bool visible) override { menuVisible_ = visible; }
    bool isMenuVisible() const override { return menuVisible_; }
    void setMenuContent(std::string_view title, std::string_view content, bool canResume = false) override {
        menuTitle_ = title;
        menuContent_ = content;
        menuCanResume_ = canResume;
    }
    int pollMenuChoice() override {
        int c = menuChoice_;
        menuChoice_ = 0;
        return c;
    }

    std::string helpText_{};
    std::string statusText_{};
    float scrollOffset_{0.0F};
    bool helpVisible_{false};
    bool hudVisible_{true};
    bool mouseCaptured_{false};
    bool menuVisible_{false};
    std::string menuTitle_{};
    std::string menuContent_{};
    bool menuCanResume_{false};
    int menuChoice_{0};
};

class DummySceneNodeWithChildren final : public nimbo::renderer::ISceneNode {
public:
    void setPosition(nimbo::physics::Vector3 position) override { pos_ = position; }
    void setPosition(float x, float y, float z) override { pos_ = {x, y, z}; }
    nimbo::physics::Vector3 position() const override { return pos_; }

    void setOrientation(nimbo::physics::Quaternion) override {}
    void setOrientation(float, float, float) override {}

    void setScale(nimbo::physics::Vector3 scale) override { scale_ = scale; }
    void setScale(float x, float y, float z) override { scale_ = {x, y, z}; }

    void setVisible(bool visible) override { visible_ = visible; }
    void attachObject(nimbo::renderer::ISceneObject*) override {}
    void lookAt(nimbo::physics::Vector3) override {}

    nimbo::renderer::ISceneNode* createChildNode(std::string_view) override {
        children_.push_back(std::make_unique<DummySceneNodeWithChildren>());
        return children_.back().get();
    }

private:
    nimbo::physics::Vector3 pos_{};
    nimbo::physics::Vector3 scale_{1.0F, 1.0F, 1.0F};
    bool visible_{true};
    std::vector<std::unique_ptr<DummySceneNodeWithChildren>> children_{};
};

class DummyFullScene final : public nimbo::renderer::IScene {
public:
    DummyFullScene() : root_(std::make_unique<DummySceneNodeWithChildren>()) {}

    nimbo::renderer::ISceneNode* rootNode() override { return root_.get(); }
    nimbo::renderer::ICamera* createCamera(std::string_view) override { return nullptr; }
    void createMaterial(std::string_view, nimbo::renderer::Color, bool) override {}
    nimbo::renderer::ISceneObject* createCubeMesh(std::string_view, std::string_view, nimbo::renderer::Color) override {
        return nullptr;
    }
    nimbo::renderer::IParticleSystem* createParticleSystem(
        std::string_view, std::size_t, std::string_view, float, float, float, float, float, float, float, nimbo::renderer::Color) override {
        return nullptr;
    }
    void setAmbientLight(nimbo::renderer::Color) override {}
    void createDirectionalLight(std::string_view, nimbo::physics::Vector3) override {}
    void setBackgroundColor(nimbo::renderer::Color) override {}

private:
    std::unique_ptr<DummySceneNodeWithChildren> root_;
};

} // namespace nimbo::test_support

