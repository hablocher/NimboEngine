#pragma once

#include "nimbo/renderer/ISceneObject.h"

#include <OgreAnimationState.h>
#include <OgreEntity.h>
#include <OgreManualObject.h>
#include <OgreParticleSystem.h>

#include <algorithm>
#include <cmath>

namespace nimbo::renderer::detail {

/**
 * @brief Adaptador de objetos Ogre para o contrato ISceneObject.
 * Animações são consultadas sem criar estados inexistentes; estados habilitados avançam por quadro.
 */
class OgreSceneObject : public virtual ISceneObject {
public:
    /// Aceita um objeto Ogre ou um conjunto de estados explícito para testes headless.
    explicit OgreSceneObject(Ogre::MovableObject* object, Ogre::AnimationStateSet* states = nullptr)
        : object_(object), states_(states) {}

    void setMaterialName(std::string_view name) override {
        if (!object_ || name.empty()) {
            return;
        }
        if (auto* manual = dynamic_cast<Ogre::ManualObject*>(object_)) {
            manual->setMaterialName(0, Ogre::String(name));
        } else if (auto* ps = dynamic_cast<Ogre::ParticleSystem*>(object_)) {
            ps->setMaterialName(Ogre::String(name));
        } else if (auto* ent = dynamic_cast<Ogre::Entity*>(object_)) {
            ent->setMaterialName(Ogre::String(name));
        }
    }

    void setCastShadows(bool cast) override {
        if (object_) {
            object_->setCastShadows(cast);
        }
    }

    void setVisible(bool visible) override {
        if (object_) {
            object_->setVisible(visible);
        }
    }

    bool hasAnimation(std::string_view name) const override {
        return animationState(name) != nullptr;
    }

    bool animationEnabled(std::string_view name) const override {
        const auto* estado = animationState(name);
        return estado && estado->getEnabled();
    }

    bool setAnimationEnabled(std::string_view name, bool enabled) override {
        auto* estado = animationState(name);
        if (!estado) return false;
        estado->setEnabled(enabled);
        return true;
    }

    bool setAnimationLoop(std::string_view name, bool loop) override {
        auto* estado = animationState(name);
        if (!estado) return false;
        estado->setLoop(loop);
        return true;
    }

    bool setAnimationTime(std::string_view name, float seconds) override {
        auto* estado = animationState(name);
        if (!estado || !std::isfinite(seconds)) return false;
        estado->setTimePosition(std::clamp(seconds, 0.0F, estado->getLength()));
        return true;
    }

    std::optional<float> animationTime(std::string_view name) const override {
        const auto* estado = animationState(name);
        return estado ? std::optional<float>(estado->getTimePosition()) : std::nullopt;
    }

    std::optional<float> animationLength(std::string_view name) const override {
        const auto* estado = animationState(name);
        return estado ? std::optional<float>(estado->getLength()) : std::nullopt;
    }

    /// Avança somente estados habilitados; valores inválidos são ignorados.
    void advanceEnabledAnimations(float seconds) {
        if (!std::isfinite(seconds) || seconds <= 0.0F) return;
        auto* estados = animationStates();
        if (!estados) return;
        for (auto* estado : estados->getEnabledAnimationStates()) {
            estado->addTime(seconds);
        }
    }

    /// Retorna o objeto nativo para integração interna do backend.
    Ogre::MovableObject* ogreObject() const { return object_; }

protected:
    Ogre::MovableObject* object_{nullptr};

private:
    Ogre::AnimationStateSet* animationStates() const {
        if (states_) return states_;
        auto* entidade = dynamic_cast<Ogre::Entity*>(object_);
        return entidade ? entidade->getAllAnimationStates() : nullptr;
    }

    Ogre::AnimationState* animationState(std::string_view name) const {
        if (name.empty()) return nullptr;
        auto* estados = animationStates();
        if (!estados) return nullptr;
        const Ogre::String chave(name);
        return estados->hasAnimationState(chave) ? estados->getAnimationState(chave) : nullptr;
    }

    Ogre::AnimationStateSet* states_{nullptr};
};

} // namespace nimbo::renderer::detail
