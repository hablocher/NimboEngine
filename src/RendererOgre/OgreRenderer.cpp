/**
 * @file
 * @brief Implementação Ogre do loop de renderização, cena, HUD e recursos.
 * @see https://www.ogre3d.org/
 */
#include "nimbo/renderer/OgreRenderer.h"
#include "nimbo/renderer/RendererFactory.h"
#include "nimbo/core/AssetManager.h"
#include "nimbo/core/Logger.h"
#include "OgreSceneObject.h"

#include <OgreApplicationContext.h>
#include <OgreCamera.h>
#include <OgreColourValue.h>
#include <OgreEntity.h>
#include <OgreException.h>
#include <OgreFrameListener.h>
#include <OgreInput.h>
#include <OgreLight.h>
#include <OgreManualObject.h>
#include <OgreMaterialManager.h>
#include <OgreOverlaySystem.h>
#include <OgreOverlayContainer.h>
#include <OgreParticleEmitter.h>
#include <OgreParticleSystem.h>
#include <OgrePass.h>
#include <OgreQuaternion.h>
#include <OgreRenderWindow.h>
#include <OgreResourceGroupManager.h>
#include <OgreRoot.h>
#include <OgreSceneManager.h>
#include <OgreSceneNode.h>
#include <OgreShaderGenerator.h>
#include <OgreShadowCameraSetupFocused.h>
#include <OgreStringConverter.h>
#include <OgreTechnique.h>
#include <OgreTrays.h>
#include <OgreViewport.h>

#ifdef _WIN32
#include <Windows.h>
#endif

#include <cctype>
#include <cmath>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace nimbo::renderer {
namespace {

using detail::OgreSceneObject;

class NimboOgreAppContext final : public OgreBites::ApplicationContext {
public:
    using OgreBites::ApplicationContext::ApplicationContext;

    void locateResources() override {
        OgreBites::ApplicationContext::locateResources();
#ifdef NIMBO_OGRE_MEDIA_DIR
        Ogre::ResourceGroupManager::getSingleton().addResourceLocation(
            Ogre::String(NIMBO_OGRE_MEDIA_DIR) + "/packs/SdkTrays.zip",
            "Zip", Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME);
#endif
        const auto& recursos = core::AssetManager::defaultManager();
        const auto locais = recursos.mountedPaths();
        const std::filesystem::path chosenAssetsRoot = locais.empty() ? std::filesystem::path{} : locais.front().second;

        if (!chosenAssetsRoot.empty()) {
            if (recursos.isZipMount("assets")) {
                Ogre::ResourceGroupManager::getSingleton().addResourceLocation(
                    chosenAssetsRoot.string(), "Zip", Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME, true);
                return;
            }
            // Registra pastas de recursos de forma não recursiva para evitar colisão de nomes de scripts
            for (const auto& sub : {"models", "materials", "textures", "maps", ""}) {
                const auto target = (sub[0] == '\0') ? chosenAssetsRoot : (chosenAssetsRoot / sub);
                std::error_code ec;
                if (std::filesystem::exists(target, ec)) {
                    const std::string normPath = target.lexically_normal().string();
                    if (!Ogre::ResourceGroupManager::getSingleton().resourceLocationExists(
                            normPath, Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME)) {
                        Ogre::ResourceGroupManager::getSingleton().addResourceLocation(
                            normPath, "FileSystem", Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME, false);
                    }
                }
            }
        }
    }
};

class OgreParticleSystem final : public OgreSceneObject, public IParticleSystem {
public:
    OgreParticleSystem(Ogre::ParticleSystem* ps, Ogre::ParticleEmitter* emitter)
        : OgreSceneObject(ps)
        , ps_(ps)
        , emitter_(emitter) {}

    void setMaterialName(std::string_view name) override {
        if (ps_) {
            ps_->setMaterialName(Ogre::String(name));
        }
    }

    void setCastShadows(bool cast) override {
        if (ps_) {
            ps_->setCastShadows(cast);
        }
    }

    void setVisible(bool visible) override {
        if (ps_) {
            ps_->setVisible(visible);
        }
    }

    void clear() override {
        if (ps_) {
            ps_->clear();
        }
    }

    void setEmitterEnabled(bool enabled) override {
        if (emitter_) {
            emitter_->setEnabled(enabled);
        } else if (ps_ && ps_->getNumEmitters() > 0) {
            ps_->getEmitter(0)->setEnabled(enabled);
        }
    }

private:
    Ogre::ParticleSystem* ps_{nullptr};
    Ogre::ParticleEmitter* emitter_{nullptr};
};

class OgreSceneNode final : public ISceneNode {
public:
    explicit OgreSceneNode(Ogre::SceneNode* node)
        : node_(node) {}

    void setPosition(physics::Vector3 pos) override {
        if (node_) {
            node_->setPosition(pos.x, pos.y, pos.z);
        }
    }

    void setPosition(float x, float y, float z) override {
        if (node_) {
            node_->setPosition(x, y, z);
        }
    }

    physics::Vector3 position() const override {
        if (!node_) {
            return {};
        }
        const auto& p = node_->getPosition();
        return {p.x, p.y, p.z};
    }

    void setOrientation(physics::Quaternion q) override {
        if (node_) {
            node_->setOrientation(Ogre::Quaternion(q.w, q.x, q.y, q.z));
        }
    }

    void setOrientation(float pitch, float yaw, float roll = 0.0F) override {
        if (node_) {
            const Ogre::Quaternion yawRot(Ogre::Radian(yaw), Ogre::Vector3::UNIT_Y);
            const Ogre::Quaternion pitchRot(Ogre::Radian(pitch), Ogre::Vector3::UNIT_X);
            const Ogre::Quaternion rollRot(Ogre::Radian(roll), Ogre::Vector3::UNIT_Z);
            node_->setOrientation(yawRot * pitchRot * rollRot);
        }
    }

    void setScale(physics::Vector3 s) override {
        if (node_) {
            node_->setScale(s.x, s.y, s.z);
        }
    }

    void setScale(float x, float y, float z) override {
        if (node_) {
            node_->setScale(x, y, z);
        }
    }

    void setVisible(bool visible) override {
        if (node_) {
            node_->setVisible(visible);
        }
    }

    void attachObject(ISceneObject* object) override {
        if (!node_ || !object) {
            return;
        }
        auto* ogreObj = dynamic_cast<OgreSceneObject*>(object);
        if (ogreObj && ogreObj->ogreObject()) {
            node_->attachObject(ogreObj->ogreObject());
        }
    }

    void lookAt(physics::Vector3 target) override {
        if (node_) {
            node_->lookAt(Ogre::Vector3(target.x, target.y, target.z), Ogre::Node::TS_WORLD);
        }
    }

    ISceneNode* createChildNode(std::string_view name) override {
        if (!node_) {
            return nullptr;
        }
        Ogre::SceneNode* child = name.empty()
            ? node_->createChildSceneNode()
            : node_->createChildSceneNode(Ogre::String(name));
        auto childWrapper = std::make_unique<OgreSceneNode>(child);
        auto* ptr = childWrapper.get();
        children_.push_back(std::move(childWrapper));
        return ptr;
    }

    Ogre::SceneNode* ogreNode() const { return node_; }

private:
    Ogre::SceneNode* node_{nullptr};
    std::vector<std::unique_ptr<OgreSceneNode>> children_;
};

class OgreCamera final : public ICamera {
public:
    OgreCamera(Ogre::Camera* camera, std::unique_ptr<OgreSceneNode> node)
        : camera_(camera)
        , node_(std::move(node)) {}

    void setNearClipDistance(float distance) override {
        if (camera_) {
            camera_->setNearClipDistance(distance);
        }
    }

    void setAutoAspectRatio(bool autoRatio) override {
        if (camera_) {
            camera_->setAutoAspectRatio(autoRatio);
        }
    }

    ISceneNode* node() override {
        return node_.get();
    }

    Ogre::Camera* ogreCamera() const { return camera_; }

private:
    Ogre::Camera* camera_{nullptr};
    std::unique_ptr<OgreSceneNode> node_;
};

/// Implementação de interface gráfica do usuário (HUD e Menus) baseada no OgreBites::TrayManager.
/// Implementa a interface agnóstica IHud e atua como ouvinte de eventos de botões do OgreBites.
class OgreHud final : public IHud, public OgreBites::TrayListener {
public:
    OgreHud(OgreBites::ApplicationContext& appContext, Ogre::RenderWindow* window)
        : appContext_(appContext)
        , window_(window) {}

    ~OgreHud() override {
        shutdown();
    }

    static void validarDimensoes(Ogre::OverlayElement* elemento) {
        if (!elemento) return;
        const float largura = elemento->getWidth();
        const float altura = elemento->getHeight();
        if (!std::isfinite(largura) || !std::isfinite(altura) || largura < 0.0F || altura < 0.0F) {
            core::logError("Overlay com dimensão inválida: " + elemento->getName() + " (" +
                           std::to_string(largura) + ", " + std::to_string(altura) + ")");
            if (!std::isfinite(largura) || largura < 0.0F) elemento->setWidth(0.0F);
            if (!std::isfinite(altura) || altura < 0.0F) elemento->setHeight(0.0F);
        }
        if (auto* container = dynamic_cast<Ogre::OverlayContainer*>(elemento)) {
            for (const auto& filho : container->getChildren()) validarDimensoes(filho.second);
        }
    }

    void validarWidgets() {
        if (!trayMgr_) return;
        for (const auto local : {OgreBites::TL_NONE, OgreBites::TL_TOPLEFT, OgreBites::TL_BOTTOMLEFT, OgreBites::TL_CENTER}) {
            if (auto* tray = trayMgr_->getTrayContainer(local)) validarDimensoes(tray);
        }
    }

    /// Inicializa os componentes do TrayManager, caixas de status, menu e botões.
    /// Os widgets centrais iniciam em TL_NONE para prevenir que o Ogre renderize o fundo de tray vazio.
    void initialize() {
        if (initialized_ || !window_) return;
        trayMgr_ = std::make_unique<OgreBites::TrayManager>("NimboHud", window_, this);
        trayMgr_->showFrameStats(OgreBites::TL_TOPRIGHT);

        // Cria os widgets em TL_NONE para não manter molduras de tray persistentes indesejadas
        statusBox_ = trayMgr_->createTextBox(OgreBites::TL_NONE, "NimboStatus", "TELEMETRIA [SEGURE ALT: MOUSE LIVRE]", 440.0F, 220.0F);
        helpBox_ = trayMgr_->createTextBox(OgreBites::TL_NONE, "NimboHelp", "GUIA E CONTROLES (F1)", 680.0F, 460.0F);
        menuBox_ = trayMgr_->createTextBox(OgreBites::TL_NONE, "NimboMenuBox", "MENU PRINCIPAL", 620.0F, 320.0F);
        btnResume_ = trayMgr_->createButton(OgreBites::TL_NONE, "NimboBtnResume", "CONTINUAR [1] (ESC)", 320.0F);
        btnNewGame_ = trayMgr_->createButton(OgreBites::TL_NONE, "NimboBtnNewGame", "NOVO JOGO [1]", 320.0F);
        btnQuit_ = trayMgr_->createButton(OgreBites::TL_NONE, "NimboBtnQuit", "SAIR [2] (Q)", 320.0F);
        staminaBar_ = trayMgr_->createProgressBar(OgreBites::TL_NONE, "NimboStaminaBar", "ESTAMINA [SHIFT]", 360.0F, 170.0F);
        staminaBar_->setProgress(1.0F);
        staminaBar_->setComment("100% [PRONTO]");

        // Retícula central simples (+) visível por padrão na visão de 3ª pessoa.
        auto& overlayMgr = Ogre::OverlayManager::getSingleton();
        crosshairOverlay_ = overlayMgr.getByName("NimboCrosshairOverlay");
        if (!crosshairOverlay_) {
            crosshairOverlay_ = overlayMgr.create("NimboCrosshairOverlay");
            crosshairOverlay_->setZOrder(600);
            auto* crossH = static_cast<Ogre::OverlayContainer*>(
                overlayMgr.createOverlayElement("Panel", "NimboCrosshairH"));
            crossH->setMetricsMode(Ogre::GMM_PIXELS);
            crossH->setHorizontalAlignment(Ogre::GHA_CENTER);
            crossH->setVerticalAlignment(Ogre::GVA_CENTER);
            crossH->setPosition(-9.0F, -1.0F);
            crossH->setDimensions(18.0F, 2.0F);
            crossH->setMaterialName("BaseWhiteNoLighting");
            auto* crossV = static_cast<Ogre::OverlayContainer*>(
                overlayMgr.createOverlayElement("Panel", "NimboCrosshairV"));
            crossV->setMetricsMode(Ogre::GMM_PIXELS);
            crossV->setHorizontalAlignment(Ogre::GHA_CENTER);
            crossV->setVerticalAlignment(Ogre::GVA_CENTER);
            crossV->setPosition(-1.0F, -9.0F);
            crossV->setDimensions(2.0F, 18.0F);
            crossV->setMaterialName("BaseWhiteNoLighting");
            crosshairOverlay_->add2D(crossH);
            crosshairOverlay_->add2D(crossV);
        }
        crosshairOverlay_->hide();

        if (!helpText_.empty()) {
            helpBox_->setText(Ogre::String(helpText_));
        }
        if (!statusText_.empty()) {
            statusBox_->setText(Ogre::String(statusText_));
        }
        statusBox_->hide();
        helpBox_->hide();
        menuBox_->hide();
        btnResume_->hide();
        btnNewGame_->hide();
        btnQuit_->hide();
        staminaBar_->hide();
        trayMgr_->clearTray(OgreBites::TL_TOPLEFT);
        trayMgr_->getTrayContainer(OgreBites::TL_TOPLEFT)->hide();
        trayMgr_->clearTray(OgreBites::TL_BOTTOMLEFT);
        trayMgr_->getTrayContainer(OgreBites::TL_BOTTOMLEFT)->hide();
        trayMgr_->clearTray(OgreBites::TL_CENTER);
        trayMgr_->getTrayContainer(OgreBites::TL_CENTER)->hide();
        trayMgr_->hideCursor();
        trayMgr_->hideBackdrop();
        setMouseCaptured(true);
        appContext_.addInputListener(trayMgr_.get());
        initialized_ = true;
        validarWidgets();
    }

    void shutdown() {
        if (!initialized_) return;
        if (trayMgr_) {
            appContext_.removeInputListener(trayMgr_.get());
            setMouseCaptured(false);
            trayMgr_.reset();
        }
        statusBox_ = nullptr;
        helpBox_ = nullptr;
        menuBox_ = nullptr;
        btnResume_ = nullptr;
        btnNewGame_ = nullptr;
        btnQuit_ = nullptr;
        staminaBar_ = nullptr;
        crosshairOverlay_ = nullptr;
        initialized_ = false;
    }

    /// Trata cliques em botões do OgreBites mapeando-os para ações semânticas de MenuAction.
    void buttonHit(OgreBites::Button* button) override {
        if (button == btnNewGame_) {
            menuAction_ = MenuAction::NewGame;
            menuChoice_ = 1;
        } else if (button == btnResume_) {
            menuAction_ = MenuAction::Resume;
            menuChoice_ = 2;
        } else if (button == btnQuit_) {
            menuAction_ = MenuAction::Quit;
            menuChoice_ = 3;
        }
    }

    void setStatusText(std::string_view text) override {
        statusText_ = text;
        if (statusBox_) {
            statusBox_->setText(Ogre::String(text));
        }
    }

    void setHelpText(std::string_view text) override {
        helpText_ = text;
        if (helpBox_) {
            helpBox_->setText(Ogre::String(text));
            validarWidgets();
        }
    }

    void setHelpVisible(bool visible) override {
        helpVisible_ = visible;
        if (!trayMgr_) return;
        if (helpVisible_) {
            setHudVisible(true);
            if (menuBox_) { menuBox_->hide(); trayMgr_->removeWidgetFromTray(menuBox_); }
            if (btnResume_) { btnResume_->hide(); trayMgr_->removeWidgetFromTray(btnResume_); }
            if (btnNewGame_) { btnNewGame_->hide(); trayMgr_->removeWidgetFromTray(btnNewGame_); }
            if (btnQuit_) { btnQuit_->hide(); trayMgr_->removeWidgetFromTray(btnQuit_); }

            trayMgr_->clearTray(OgreBites::TL_CENTER);
            if (helpBox_) {
                trayMgr_->moveWidgetToTray(helpBox_, OgreBites::TL_CENTER);
                helpBox_->show();
            }
            trayMgr_->getTrayContainer(OgreBites::TL_CENTER)->show();
            trayMgr_->showCursor();
            setMouseCaptured(false);
        } else {
            if (helpBox_) {
                helpBox_->hide();
                trayMgr_->removeWidgetFromTray(helpBox_);
            }
            if (menuVisible_) {
                trayMgr_->clearTray(OgreBites::TL_CENTER);
                if (menuBox_) { trayMgr_->moveWidgetToTray(menuBox_, OgreBites::TL_CENTER); menuBox_->show(); }
                if (btnResume_ && canResume_) { trayMgr_->moveWidgetToTray(btnResume_, OgreBites::TL_CENTER); btnResume_->show(); }
                if (btnNewGame_) { trayMgr_->moveWidgetToTray(btnNewGame_, OgreBites::TL_CENTER); btnNewGame_->show(); }
                if (btnQuit_) { trayMgr_->moveWidgetToTray(btnQuit_, OgreBites::TL_CENTER); btnQuit_->show(); }
                trayMgr_->getTrayContainer(OgreBites::TL_CENTER)->show();
            } else {
                trayMgr_->clearTray(OgreBites::TL_CENTER);
                trayMgr_->getTrayContainer(OgreBites::TL_CENTER)->hide();
                trayMgr_->hideCursor();
                trayMgr_->hideBackdrop();
                setMouseCaptured(true);
            }
        }
    }

    bool isHelpVisible() const override { return helpVisible_; }

    void setMenuVisible(bool visible) override {
        menuVisible_ = visible;
        if (!trayMgr_) return;
        if (menuVisible_) {
            // Em qualquer menu, remove e esconde completamente o painel de status e estatísticas de FPS
            if (statusBox_) {
                statusBox_->hide();
                trayMgr_->removeWidgetFromTray(statusBox_);
            }
            if (staminaBar_) {
                staminaBar_->hide();
                trayMgr_->removeWidgetFromTray(staminaBar_);
            }
            trayMgr_->clearTray(OgreBites::TL_TOPLEFT);
            trayMgr_->getTrayContainer(OgreBites::TL_TOPLEFT)->hide();
            trayMgr_->clearTray(OgreBites::TL_BOTTOMLEFT);
            trayMgr_->getTrayContainer(OgreBites::TL_BOTTOMLEFT)->hide();
            trayMgr_->hideFrameStats();

            trayMgr_->clearTray(OgreBites::TL_CENTER);
            if (helpBox_) {
                helpBox_->hide();
                trayMgr_->removeWidgetFromTray(helpBox_);
            }
            if (menuBox_) {
                trayMgr_->moveWidgetToTray(menuBox_, OgreBites::TL_CENTER);
                menuBox_->show();
            }
            if (btnResume_ && canResume_) {
                trayMgr_->moveWidgetToTray(btnResume_, OgreBites::TL_CENTER);
                btnResume_->show();
            }
            if (btnNewGame_) {
                trayMgr_->moveWidgetToTray(btnNewGame_, OgreBites::TL_CENTER);
                btnNewGame_->show();
            }
            if (btnQuit_) {
                trayMgr_->moveWidgetToTray(btnQuit_, OgreBites::TL_CENTER);
                btnQuit_->show();
            }

            trayMgr_->getTrayContainer(OgreBites::TL_CENTER)->show();
            trayMgr_->showCursor();
            setMouseCaptured(false);
        } else {
            if (menuBox_) {
                menuBox_->hide();
                trayMgr_->removeWidgetFromTray(menuBox_);
            }
            if (btnResume_) {
                btnResume_->hide();
                trayMgr_->removeWidgetFromTray(btnResume_);
            }
            if (btnNewGame_) {
                btnNewGame_->hide();
                trayMgr_->removeWidgetFromTray(btnNewGame_);
            }
            if (btnQuit_) {
                btnQuit_->hide();
                trayMgr_->removeWidgetFromTray(btnQuit_);
            }

            if (helpVisible_) {
                if (helpBox_) {
                    trayMgr_->moveWidgetToTray(helpBox_, OgreBites::TL_CENTER);
                    helpBox_->show();
                }
            } else {
                trayMgr_->clearTray(OgreBites::TL_CENTER);
                trayMgr_->getTrayContainer(OgreBites::TL_CENTER)->hide();
                if (!altCursorActive_) {
                    trayMgr_->hideCursor();
                    trayMgr_->hideBackdrop();
                    setMouseCaptured(true);
                } else {
                    trayMgr_->showCursor();
                    setMouseCaptured(false);
                }
            }
            if (hudVisible_ && !helpVisible_) {
                if (statusBox_) {
                    trayMgr_->moveWidgetToTray(statusBox_, OgreBites::TL_TOPLEFT);
                    statusBox_->show();
                }
                if (staminaBar_) {
                    trayMgr_->moveWidgetToTray(staminaBar_, OgreBites::TL_BOTTOMLEFT);
                    staminaBar_->show();
                }
                trayMgr_->getTrayContainer(OgreBites::TL_TOPLEFT)->show();
                trayMgr_->getTrayContainer(OgreBites::TL_BOTTOMLEFT)->show();
                trayMgr_->showFrameStats(OgreBites::TL_TOPRIGHT);
            }
        }
        validarWidgets();
    }

    bool isMenuVisible() const override { return menuVisible_; }

    void setMenuContent(std::string_view title, std::string_view content, bool canResume = false) override {
        canResume_ = canResume;
        (void)title;
        if (menuBox_) {
            menuBox_->setText(Ogre::String(content));
        }
        if (btnResume_) {
            btnResume_->setCaption("CONTINUAR [1] (ESC)");
        }
        if (btnNewGame_) {
            btnNewGame_->setCaption(canResume ? "NOVO JOGO [2] (N)" : "NOVO JOGO [1] (N)");
        }
        if (btnQuit_) {
            btnQuit_->setCaption(canResume ? "SAIR [3] (Q)" : "SAIR [2] (Q)");
        }
    }

    MenuAction pollMenuAction() override {
        const MenuAction action = menuAction_;
        menuAction_ = MenuAction::None;
        return action;
    }

    int pollMenuChoice() override {
        const int choice = menuChoice_;
        menuChoice_ = 0;
        return choice;
    }

    void scrollHelp(float delta) override {
        if (!helpBox_) return;
        const float current = helpBox_->getScrollPercentage();
        const float step = 0.08F;
        const float updated = std::clamp(current - delta * step, 0.0F, 1.0F);
        helpBox_->setScrollPercentage(updated);
    }

    void scrollStatus(float delta) override {
        if (!statusBox_) return;
        const float current = statusBox_->getScrollPercentage();
        const float step = 0.08F;
        const float updated = std::clamp(current - delta * step, 0.0F, 1.0F);
        statusBox_->setScrollPercentage(updated);
    }

    void setAltCursorMode(bool active) override {
        if (altCursorActive_ == active) return;
        altCursorActive_ = active;
        if (menuVisible_ || helpVisible_) return;

        if (altCursorActive_) {
            trayMgr_->showCursor();
            setMouseCaptured(false);
        } else {
            trayMgr_->hideCursor();
            setMouseCaptured(true);
        }
    }

    bool isAltCursorMode() const override {
        return altCursorActive_;
    }

    void setStaminaIndicator(float stamina, float maxStamina, bool sprinting, bool exhausted) override {
        if (!staminaBar_) return;
        const float safeMax = (maxStamina > 0.001F) ? maxStamina : 100.0F;
        const float ratio = std::clamp(stamina / safeMax, 0.0F, 1.0F);
        const int pct = static_cast<int>(std::round(ratio * 100.0F));
        staminaBar_->setProgress(ratio);

        std::string stateLabel = "PRONTO";
        if (exhausted) {
            stateLabel = "EXAUSTO (RECARGA)";
        } else if (sprinting) {
            stateLabel = "CORRENDO";
        } else if (pct < 100) {
            stateLabel = "RECARREGANDO";
        }
        staminaBar_->setCaption("ESTAMINA [SHIFT]");
        staminaBar_->setComment(std::to_string(pct) + "% [" + stateLabel + "]");
    }

    void setHudVisible(bool visible) override {
        hudVisible_ = visible;
        if (!trayMgr_) return;
        if (hudVisible_) {
            if (helpVisible_ || menuVisible_) {
                if (statusBox_) {
                    statusBox_->hide();
                    trayMgr_->removeWidgetFromTray(statusBox_);
                }
                if (staminaBar_) {
                    staminaBar_->hide();
                    trayMgr_->removeWidgetFromTray(staminaBar_);
                }
                trayMgr_->clearTray(OgreBites::TL_TOPLEFT);
                trayMgr_->getTrayContainer(OgreBites::TL_TOPLEFT)->hide();
                trayMgr_->clearTray(OgreBites::TL_BOTTOMLEFT);
                trayMgr_->getTrayContainer(OgreBites::TL_BOTTOMLEFT)->hide();
                trayMgr_->hideFrameStats();
            } else {
                trayMgr_->clearTray(OgreBites::TL_CENTER);
                trayMgr_->getTrayContainer(OgreBites::TL_CENTER)->hide();
                if (statusBox_) {
                    trayMgr_->moveWidgetToTray(statusBox_, OgreBites::TL_TOPLEFT);
                    statusBox_->show();
                }
                if (staminaBar_) {
                    trayMgr_->moveWidgetToTray(staminaBar_, OgreBites::TL_BOTTOMLEFT);
                    staminaBar_->show();
                }
                trayMgr_->getTrayContainer(OgreBites::TL_TOPLEFT)->show();
                trayMgr_->getTrayContainer(OgreBites::TL_BOTTOMLEFT)->show();
                trayMgr_->showFrameStats(OgreBites::TL_TOPRIGHT);
                if (!altCursorActive_) {
                    trayMgr_->hideCursor();
                    trayMgr_->hideBackdrop();
                    setMouseCaptured(true);
                } else {
                    trayMgr_->showCursor();
                    setMouseCaptured(false);
                }
            }
        } else {
            if (statusBox_) {
                statusBox_->hide();
                trayMgr_->removeWidgetFromTray(statusBox_);
            }
            if (staminaBar_) {
                staminaBar_->hide();
                trayMgr_->removeWidgetFromTray(staminaBar_);
            }
            trayMgr_->clearTray(OgreBites::TL_TOPLEFT);
            trayMgr_->getTrayContainer(OgreBites::TL_TOPLEFT)->hide();
            trayMgr_->clearTray(OgreBites::TL_BOTTOMLEFT);
            trayMgr_->getTrayContainer(OgreBites::TL_BOTTOMLEFT)->hide();
            trayMgr_->hideAll();
            trayMgr_->hideCursor();
            trayMgr_->hideBackdrop();
            setMouseCaptured(true);
        }
    }

    bool isHudVisible() const override { return hudVisible_; }

    void setMouseCaptured(bool captured) override {
        mouseCaptured_ = captured;
        if (trayMgr_) {
            if (captured || (!helpVisible_ && !menuVisible_ && !altCursorActive_)) {
                trayMgr_->hideCursor();
            } else {
                trayMgr_->showCursor();
            }
        }
        appContext_.setWindowGrab(captured);
#ifdef _WIN32
        if (captured) {
            while (ShowCursor(FALSE) >= 0) {}
        } else {
            while (ShowCursor(TRUE) < 0) {}
        }
#endif
    }

    bool isMouseCaptured() const override { return mouseCaptured_; }

    void hideCursor() override {
        if (trayMgr_) {
            trayMgr_->hideCursor();
        }
    }

    void setCrosshairVisible(bool visible) override {
        if (!crosshairOverlay_) return;
        if (visible) {
            crosshairOverlay_->show();
        } else {
            crosshairOverlay_->hide();
        }
    }

    void showCursor() override {
        if (trayMgr_) {
            trayMgr_->showCursor();
        }
    }

    void frameRendered(const Ogre::FrameEvent& event) {
        if (trayMgr_) {
            trayMgr_->frameRendered(event);
            if (!helpVisible_ && !menuVisible_ && !altCursorActive_) {
                trayMgr_->getTrayContainer(OgreBites::TL_CENTER)->hide();
                if (mouseCaptured_) {
                    trayMgr_->hideCursor();
                }
            }
        }
    }

    OgreBites::TrayManager* trayManager() const { return trayMgr_.get(); }

private:
    OgreBites::ApplicationContext& appContext_;
    Ogre::RenderWindow* window_{nullptr};
    std::unique_ptr<OgreBites::TrayManager> trayMgr_;
    OgreBites::TextBox* statusBox_{nullptr};
    OgreBites::TextBox* helpBox_{nullptr};
    OgreBites::TextBox* menuBox_{nullptr};
    OgreBites::Button* btnResume_{nullptr};
    OgreBites::Button* btnNewGame_{nullptr};
    OgreBites::Button* btnQuit_{nullptr};
    OgreBites::ProgressBar* staminaBar_{nullptr};
    Ogre::Overlay* crosshairOverlay_{nullptr};
    std::string helpText_;
    std::string statusText_;
    bool mouseCaptured_{false};
    bool hudVisible_{true};
    bool helpVisible_{false};
    bool menuVisible_{false};
    bool altCursorActive_{false};
    MenuAction menuAction_{MenuAction::None};
    int menuChoice_{0};
    bool canResume_{false};
    bool initialized_{false};
};

class OgreScene final : public IScene {
public:
    OgreScene(Ogre::SceneManager* sceneManager, Ogre::RenderWindow* window, std::function<void()> onViewportCreated)
        : sceneManager_(sceneManager)
        , window_(window)
        , onViewportCreated_(std::move(onViewportCreated)) {
        rootNode_ = std::make_unique<OgreSceneNode>(sceneManager_->getRootSceneNode());
    }

    ISceneNode* rootNode() override {
        return rootNode_.get();
    }

    ICamera* createCamera(std::string_view name) override {
        Ogre::Camera* camera = sceneManager_->createCamera(Ogre::String(name));
        camera->setNearClipDistance(0.1F);
        camera->setAutoAspectRatio(true);
        Ogre::SceneNode* camNode = sceneManager_->getRootSceneNode()->createChildSceneNode(
            Ogre::String(name) + "Node");
        camNode->attachObject(camera);

        if (!viewport_ && window_) {
            window_->addViewport(camera);
            viewport_ = window_->getViewport(0);
            viewport_->setMaterialScheme(Ogre::MSN_SHADERGEN);
            if (onViewportCreated_) onViewportCreated_();
        }

        auto camWrapper = std::make_unique<OgreCamera>(camera, std::make_unique<OgreSceneNode>(camNode));
        auto* ptr = camWrapper.get();
        cameras_.push_back(std::move(camWrapper));
        return ptr;
    }

    void createMaterial(std::string_view name, Color color, bool emissive = false) override {
        const Ogre::String matName(name);
        auto& matMgr = Ogre::MaterialManager::getSingleton();
        if (matMgr.resourceExists(matName, Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME)) {
            return; // Já definido e configurado via script .material com texturas!
        }
        Ogre::MaterialPtr material = matMgr.create(
            matName, Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME);
        if (!material) return;

        const Ogre::ColourValue colour(color.r, color.g, color.b, color.a);
        const bool lit = !emissive;
        material->setLightingEnabled(lit);
        material->setDiffuse(colour);
        material->setAmbient(colour);
        material->setSelfIllumination(emissive ? colour : Ogre::ColourValue::Black);

        Ogre::Pass* pass = material->getTechnique(0)->getPass(0);
        pass->setLightingEnabled(lit);
        pass->setDiffuse(colour);
        pass->setAmbient(colour);
        pass->setSelfIllumination(emissive ? colour : Ogre::ColourValue::Black);
        pass->setVertexColourTracking(Ogre::TVC_DIFFUSE);

        // Se existir textura correspondente com o mesmo nome, associa com amostragem Point (Pixel Art)
        const Ogre::String texName = matName + ".png";
        if (Ogre::ResourceGroupManager::getSingleton().resourceExists(
                Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME, texName)) {
            auto* tu = pass->createTextureUnitState(texName);
            tu->setTextureFiltering(Ogre::TFO_NONE);
        }
    }

    ISceneObject* createCubeMesh(
        std::string_view name,
        std::string_view materialName,
        Color vertexColor) override {
        auto* object = sceneManager_->createManualObject(Ogre::String(name));
        object->begin(Ogre::String(materialName), Ogre::RenderOperation::OT_TRIANGLE_LIST);
        const Ogre::ColourValue colour(vertexColor.r, vertexColor.g, vertexColor.b, vertexColor.a);

        struct FaceVertex {
            Ogre::Vector3 pos;
            Ogre::Vector3 norm;
            float u, v;
        };

        const FaceVertex faceVertices[24] = {
            // Face Frontal (+Z)
            {{-0.5F, -0.5F,  0.5F}, {0.0F, 0.0F,  1.0F}, 0.0F, 1.0F},
            {{ 0.5F, -0.5F,  0.5F}, {0.0F, 0.0F,  1.0F}, 1.0F, 1.0F},
            {{ 0.5F,  0.5F,  0.5F}, {0.0F, 0.0F,  1.0F}, 1.0F, 0.0F},
            {{-0.5F,  0.5F,  0.5F}, {0.0F, 0.0F,  1.0F}, 0.0F, 0.0F},
            // Face Traseira (-Z)
            {{ 0.5F, -0.5F, -0.5F}, {0.0F, 0.0F, -1.0F}, 0.0F, 1.0F},
            {{-0.5F, -0.5F, -0.5F}, {0.0F, 0.0F, -1.0F}, 1.0F, 1.0F},
            {{-0.5F,  0.5F, -0.5F}, {0.0F, 0.0F, -1.0F}, 1.0F, 0.0F},
            {{ 0.5F,  0.5F, -0.5F}, {0.0F, 0.0F, -1.0F}, 0.0F, 0.0F},
            // Face Superior (+Y)
            {{-0.5F,  0.5F,  0.5F}, {0.0F,  1.0F, 0.0F}, 0.0F, 1.0F},
            {{ 0.5F,  0.5F,  0.5F}, {0.0F,  1.0F, 0.0F}, 1.0F, 1.0F},
            {{ 0.5F,  0.5F, -0.5F}, {0.0F,  1.0F, 0.0F}, 1.0F, 0.0F},
            {{-0.5F,  0.5F, -0.5F}, {0.0F,  1.0F, 0.0F}, 0.0F, 0.0F},
            // Face Inferior (-Y)
            {{-0.5F, -0.5F, -0.5F}, {0.0F, -1.0F, 0.0F}, 0.0F, 1.0F},
            {{ 0.5F, -0.5F, -0.5F}, {0.0F, -1.0F, 0.0F}, 1.0F, 1.0F},
            {{ 0.5F, -0.5F,  0.5F}, {0.0F, -1.0F, 0.0F}, 1.0F, 0.0F},
            {{-0.5F, -0.5F,  0.5F}, {0.0F, -1.0F, 0.0F}, 0.0F, 0.0F},
            // Face Direita (+X)
            {{ 0.5F, -0.5F,  0.5F}, { 1.0F, 0.0F, 0.0F}, 0.0F, 1.0F},
            {{ 0.5F, -0.5F, -0.5F}, { 1.0F, 0.0F, 0.0F}, 1.0F, 1.0F},
            {{ 0.5F,  0.5F, -0.5F}, { 1.0F, 0.0F, 0.0F}, 1.0F, 0.0F},
            {{ 0.5F,  0.5F,  0.5F}, { 1.0F, 0.0F, 0.0F}, 0.0F, 0.0F},
            // Face Esquerda (-X)
            {{-0.5F, -0.5F, -0.5F}, {-1.0F, 0.0F, 0.0F}, 0.0F, 1.0F},
            {{-0.5F, -0.5F,  0.5F}, {-1.0F, 0.0F, 0.0F}, 1.0F, 1.0F},
            {{-0.5F,  0.5F,  0.5F}, {-1.0F, 0.0F, 0.0F}, 1.0F, 0.0F},
            {{-0.5F,  0.5F, -0.5F}, {-1.0F, 0.0F, 0.0F}, 0.0F, 0.0F}
        };

        for (const auto& v : faceVertices) {
            object->position(v.pos);
            object->normal(v.norm);
            object->textureCoord(v.u, v.v);
            object->colour(colour);
        }

        for (unsigned short f = 0; f < 6; ++f) {
            const unsigned short base = f * 4;
            object->index(base + 0);
            object->index(base + 1);
            object->index(base + 2);
            object->index(base + 0);
            object->index(base + 2);
            object->index(base + 3);
        }
        object->end();
        object->setCastShadows(true);

        auto objWrapper = std::make_unique<OgreSceneObject>(object);
        auto* ptr = objWrapper.get();
        sceneObjects_.push_back(std::move(objWrapper));
        return ptr;
    }

    ISceneObject* createSphereMesh(
        std::string_view name,
        std::string_view materialName,
        Color vertexColor,
        float radius,
        int rings,
        int segments) override {
        const std::string objName(name);
        const Ogre::String matName(materialName);
        if (sceneManager_->hasManualObject(objName)) {
            sceneManager_->destroyManualObject(objName);
        }

        // Garante que o material esférico (ex: Sol / Lua) carregue sua textura equirretangular com filtragem suave
        Ogre::MaterialPtr mat = Ogre::MaterialManager::getSingleton().getByName(matName);
        if (mat && mat->getNumTechniques() > 0 && mat->getTechnique(0)->getNumPasses() > 0) {
            Ogre::Pass* pass = mat->getTechnique(0)->getPass(0);
            pass->setLightingEnabled(false);
            pass->setCullingMode(Ogre::CULL_NONE);
            if (pass->getNumTextureUnitStates() == 0) {
                const Ogre::String texName = matName + ".png";
                if (Ogre::ResourceGroupManager::getSingleton().resourceExists(
                        Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME, texName)) {
                    pass->createTextureUnitState(texName);
                }
            }
            for (unsigned short t = 0; t < pass->getNumTextureUnitStates(); ++t) {
                pass->getTextureUnitState(t)->setTextureFiltering(Ogre::TFO_TRILINEAR);
            }
        }

        auto* object = sceneManager_->createManualObject(objName);
        object->begin(matName, Ogre::RenderOperation::OT_TRIANGLE_LIST);
        const Ogre::ColourValue colour(vertexColor.r, vertexColor.g, vertexColor.b, vertexColor.a);

        const int safeRings = std::max(8, rings);
        const int safeSegments = std::max(8, segments);
        const float safeRadius = std::max(0.05F, radius);
        constexpr float kPi = 3.14159265358979323846F;

        for (int r = 0; r <= safeRings; ++r) {
            const float v = static_cast<float>(r) / static_cast<float>(safeRings);
            const float phi = v * kPi;
            const float sinPhi = std::sin(phi);
            const float cosPhi = std::cos(phi);

            for (int s = 0; s <= safeSegments; ++s) {
                const float u = static_cast<float>(s) / static_cast<float>(safeSegments);
                const float theta = u * 2.0F * kPi;
                const float sinTheta = std::sin(theta);
                const float cosTheta = std::cos(theta);

                const float nx = sinPhi * cosTheta;
                const float ny = cosPhi;
                const float nz = sinPhi * sinTheta;

                object->position(nx * safeRadius, ny * safeRadius, nz * safeRadius);
                object->normal(nx, ny, nz);
                object->textureCoord(u, v);
                object->colour(colour);
            }
        }

        const unsigned short stride = static_cast<unsigned short>(safeSegments + 1);
        for (int r = 0; r < safeRings; ++r) {
            for (int s = 0; s < safeSegments; ++s) {
                const unsigned short i0 = static_cast<unsigned short>(r * stride + s);
                const unsigned short i1 = static_cast<unsigned short>((r + 1) * stride + s);
                const unsigned short i2 = static_cast<unsigned short>((r + 1) * stride + (s + 1));
                const unsigned short i3 = static_cast<unsigned short>(r * stride + (s + 1));

                object->index(i0);
                object->index(i2);
                object->index(i1);

                object->index(i0);
                object->index(i3);
                object->index(i2);
            }
        }

        object->end();
        object->setCastShadows(false);

        auto objWrapper = std::make_unique<OgreSceneObject>(object);
        auto* ptr = objWrapper.get();
        sceneObjects_.push_back(std::move(objWrapper));
        return ptr;
    }

    ISceneObject* createSpriteQuad(
        std::string_view name,
        std::string_view materialName,
        float width,
        float height) override {
        const std::string objName(name);
        const Ogre::String matName(materialName);

        // Garante que o material do sprite tenha transparencia RGBA real, sem iluminacao que sobrescreva o alpha no RTSS,
        // e com amostragem Point (TFO_NONE) para nitidez maxima de Pixel Art estilo Doom / Boltgun.
        Ogre::MaterialPtr mat = Ogre::MaterialManager::getSingleton().getByName(matName);
        if (!mat) {
            mat = Ogre::MaterialManager::getSingleton().create(
                matName, Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME);
        }
        if (mat && mat->getNumTechniques() > 0 && mat->getTechnique(0)->getNumPasses() > 0) {
            Ogre::Pass* pass = mat->getTechnique(0)->getPass(0);
            pass->setLightingEnabled(false);
            pass->setCullingMode(Ogre::CULL_NONE);
            pass->setManualCullingMode(Ogre::MANUAL_CULL_NONE);
            pass->setSceneBlending(Ogre::SBT_TRANSPARENT_ALPHA);
            pass->setAlphaRejectSettings(Ogre::CMPF_GREATER_EQUAL, 128);
            pass->setDepthCheckEnabled(true);
            pass->setDepthWriteEnabled(true);

            if (pass->getNumTextureUnitStates() == 0) {
                std::string suffix = std::string(materialName);
                const std::string prefix = "Sprite_";
                if (suffix.rfind(prefix, 0) == 0) {
                    suffix = suffix.substr(prefix.size());
                }
                const Ogre::String texFile = "sprite_" + suffix + ".png";
                if (Ogre::ResourceGroupManager::getSingleton().resourceExists(
                        Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME, texFile)) {
                    pass->createTextureUnitState(texFile);
                }
            }
            for (unsigned short t = 0; t < pass->getNumTextureUnitStates(); ++t) {
                auto* tu = pass->getTextureUnitState(t);
                tu->setTextureFiltering(Ogre::TFO_NONE);
                tu->setTextureAddressingMode(Ogre::TextureUnitState::TAM_CLAMP);
            }
            Ogre::RTShader::ShaderGenerator::getSingleton().invalidateMaterial(
                Ogre::RTShader::ShaderGenerator::DEFAULT_SCHEME_NAME,
                matName,
                Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME);
        }

        if (sceneManager_->hasManualObject(objName)) {
            sceneManager_->destroyManualObject(objName);
        }
        auto* object = sceneManager_->createManualObject(objName);
        object->begin(matName, Ogre::RenderOperation::OT_TRIANGLE_LIST);

        const float hw = width * 0.5F;
        object->position(-hw, 0.0F, 0.0F);
        object->normal(0.0F, 0.0F, 1.0F);
        object->textureCoord(0.0F, 1.0F);
        object->colour(1.0F, 1.0F, 1.0F, 1.0F);

        object->position(hw, 0.0F, 0.0F);
        object->normal(0.0F, 0.0F, 1.0F);
        object->textureCoord(1.0F, 1.0F);
        object->colour(1.0F, 1.0F, 1.0F, 1.0F);

        object->position(hw, height, 0.0F);
        object->normal(0.0F, 0.0F, 1.0F);
        object->textureCoord(1.0F, 0.0F);
        object->colour(1.0F, 1.0F, 1.0F, 1.0F);

        object->position(-hw, height, 0.0F);
        object->normal(0.0F, 0.0F, 1.0F);
        object->textureCoord(0.0F, 0.0F);
        object->colour(1.0F, 1.0F, 1.0F, 1.0F);

        object->index(0); object->index(1); object->index(2);
        object->index(0); object->index(2); object->index(3);

        object->end();
        object->setCastShadows(false);

        auto spriteWrapper = std::make_unique<OgreSceneObject>(object);
        auto* spritePtr = spriteWrapper.get();
        sceneObjects_.push_back(std::move(spriteWrapper));
        return spritePtr;
    }

    ISceneObject* createCustomMesh(
        std::string_view name,
        std::string_view materialName,
        Color vertexColor,
        std::span<const physics::Vector3> vertices,
        std::span<const unsigned short> indices,
        std::span<const physics::Vector3> normals = {}) override {
        auto* object = sceneManager_->createManualObject(Ogre::String(name));
        object->begin(Ogre::String(materialName), Ogre::RenderOperation::OT_TRIANGLE_LIST);
        const Ogre::ColourValue colour(vertexColor.r, vertexColor.g, vertexColor.b, vertexColor.a);
        const bool hasNormals = !normals.empty() && normals.size() == vertices.size();
        for (std::size_t i = 0; i < vertices.size(); ++i) {
            object->position(vertices[i].x, vertices[i].y, vertices[i].z);
            if (hasNormals) {
                object->normal(normals[i].x, normals[i].y, normals[i].z);
            }
            object->colour(colour);
        }
        for (unsigned short index : indices) {
            object->index(index);
        }
        object->end();
        object->setCastShadows(true);

        auto objWrapper = std::make_unique<OgreSceneObject>(object);
        auto* ptr = objWrapper.get();
        sceneObjects_.push_back(std::move(objWrapper));
        return ptr;
    }

    ISceneObject* createMeshObject(
        std::string_view name,
        std::string_view meshName,
        std::string_view materialName = {}) override {
        auto* entity = sceneManager_->createEntity(Ogre::String(name), Ogre::String(meshName));
        if (!materialName.empty()) {
            entity->setMaterialName(Ogre::String(materialName));
        }
        entity->setCastShadows(true);
        auto objWrapper = std::make_unique<OgreSceneObject>(entity);
        auto* ptr = objWrapper.get();
        animatedObjects_.push_back(ptr);
        sceneObjects_.push_back(std::move(objWrapper));
        return ptr;
    }

    void advanceAnimations(float seconds) {
        for (auto* objeto : animatedObjects_) {
            objeto->advanceEnabledAnimations(seconds);
        }
    }

    IParticleSystem* createParticleSystem(
        std::string_view name,
        std::size_t maxParticles,
        std::string_view materialName,
        float width,
        float height,
        float emissionRate,
        float velocityMin,
        float velocityMax,
        float ttlMin,
        float ttlMax,
        Color color) override {
        auto* ps = sceneManager_->createParticleSystem(Ogre::String(name), maxParticles);
        ps->setMaterialName(Ogre::String(materialName));
        ps->setDefaultWidth(width);
        ps->setDefaultHeight(height);
        auto* emitter = ps->addEmitter("Point");
        emitter->setEmissionRate(emissionRate);
        emitter->setParticleVelocity(velocityMin, velocityMax);
        emitter->setTimeToLive(ttlMin, ttlMax);
        emitter->setAngle(Ogre::Degree(180.0F));
        emitter->setDuration(0.08F);
        emitter->setColour(Ogre::ColourValue(color.r, color.g, color.b, color.a));
        emitter->setEnabled(false);

        auto psWrapper = std::make_unique<OgreParticleSystem>(ps, emitter);
        auto* ptr = psWrapper.get();
        particleSystems_.push_back(std::move(psWrapper));
        return ptr;
    }

    void setAmbientLight(Color color) override {
        sceneManager_->setAmbientLight(Ogre::ColourValue(color.r, color.g, color.b, color.a));
    }

    void createDirectionalLight(std::string_view name, physics::Vector3 direction) override {
        const std::string lightName(name);
        auto existente = directionalLights_.find(lightName);
        if (existente != directionalLights_.end()) {
            existente->second.second->setDirection(direction.x, direction.y, direction.z);
            return;
        }
        Ogre::Light* light = sceneManager_->hasLight(lightName) ? sceneManager_->getLight(lightName) : sceneManager_->createLight(lightName);
        light->setType(Ogre::Light::LT_DIRECTIONAL);
        Ogre::SceneNode* lightNode = sceneManager_->getRootSceneNode()->createChildSceneNode();
        lightNode->setDirection(direction.x, direction.y, direction.z);
        lightNode->attachObject(light);
        light->setCastShadows(true);
        light->setSpecularColour(Ogre::ColourValue(0.25F, 0.25F, 0.25F));
        directionalLights_[lightName] = {light, lightNode};
    }

    void setShadowsEnabled(bool enabled, Color shadowColor, float farDistance) override {
        if (!sceneManager_) return;
        if (enabled) {
            sceneManager_->setShadowTechnique(Ogre::SHADOWTYPE_TEXTURE_MODULATIVE);
            sceneManager_->setShadowColour(Ogre::ColourValue(shadowColor.r, shadowColor.g, shadowColor.b, shadowColor.a));
            sceneManager_->setShadowFarDistance(farDistance);
            sceneManager_->setShadowTextureSize(2048);
            sceneManager_->setShadowTextureCount(1);
            sceneManager_->setShadowCameraSetup(Ogre::FocusedShadowCameraSetup::create());
        } else {
            sceneManager_->setShadowTechnique(Ogre::SHADOWTYPE_NONE);
        }
    }

    void createPointLight(
        std::string_view name,
        physics::Vector3 position,
        Color color,
        float range = 18.0F) override {
        const std::string lightName(name);
        Ogre::Light* light = nullptr;
        Ogre::SceneNode* lightNode = nullptr;
        auto it = pointLights_.find(lightName);
        if (it != pointLights_.end()) {
            light = it->second.first;
            lightNode = it->second.second;
        } else if (sceneManager_->hasLight(lightName)) {
            light = sceneManager_->getLight(lightName);
            lightNode = light->getParentSceneNode();
            if (!lightNode) {
                lightNode = sceneManager_->getRootSceneNode()->createChildSceneNode(lightName + "Node");
                lightNode->attachObject(light);
            }
            pointLights_[lightName] = {light, lightNode};
        } else {
            light = sceneManager_->createLight(lightName);
            light->setType(Ogre::Light::LT_POINT);
            lightNode = sceneManager_->getRootSceneNode()->createChildSceneNode(lightName + "Node");
            lightNode->attachObject(light);
            pointLights_[lightName] = {light, lightNode};
        }

        lightNode->setPosition(position.x, position.y, position.z);
        light->setDiffuseColour(color.r, color.g, color.b);
        light->setSpecularColour(color.r * 0.25F, color.g * 0.25F, color.b * 0.25F);

        const float safeRange = std::max(1.0F, range);
        light->setAttenuation(safeRange, 1.0F, 0.0F, 4.0F / (safeRange * safeRange));
        light->setCastShadows(false);
    }

    void setPointLightPosition(std::string_view name, physics::Vector3 position) override {
        auto it = pointLights_.find(std::string(name));
        if (it != pointLights_.end() && it->second.second) {
            it->second.second->setPosition(position.x, position.y, position.z);
        }
    }

    void setPointLightColor(std::string_view name, Color diffuse, Color specular) override {
        auto it = pointLights_.find(std::string(name));
        if (it != pointLights_.end() && it->second.first) {
            it->second.first->setDiffuseColour(diffuse.r, diffuse.g, diffuse.b);
            it->second.first->setSpecularColour(specular.r, specular.g, specular.b);
        }
    }

    void destroyPointLight(std::string_view name) override {
        const std::string lightName(name);
        auto it = pointLights_.find(lightName);
        if (it != pointLights_.end()) {
            if (sceneManager_) {
                if (it->second.second) {
                    sceneManager_->destroySceneNode(it->second.second);
                }
                if (it->second.first) {
                    sceneManager_->destroyLight(it->second.first);
                }
            }
            pointLights_.erase(it);
        }
    }

    void setLightDirection(std::string_view name, physics::Vector3 direction) override {
        auto it = directionalLights_.find(std::string(name));
        if (it != directionalLights_.end() && it->second.second) {
            it->second.second->setDirection(direction.x, direction.y, direction.z);
        }
    }

    void setLightColor(std::string_view name, Color diffuse, Color specular) override {
        auto it = directionalLights_.find(std::string(name));
        if (it != directionalLights_.end() && it->second.first) {
            it->second.first->setDiffuseColour(diffuse.r, diffuse.g, diffuse.b);
            it->second.first->setSpecularColour(specular.r, specular.g, specular.b);
        }
    }

    void setFog(Color color, float density, float start, float end) override {
        if (!sceneManager_) return;
        if (density <= 0.0F) {
            sceneManager_->setFog(Ogre::FOG_NONE);
        } else {
            sceneManager_->setFog(
                Ogre::FOG_EXP2,
                Ogre::ColourValue(color.r, color.g, color.b, color.a),
                density,
                start,
                end);
        }
    }

    void setSkyDome(std::string_view materialName, float curvature, float tiling) override {
        if (!sceneManager_ || materialName.empty()) return;
        try {
            sceneManager_->setSkyDome(true, Ogre::String(materialName), curvature, tiling);
        } catch (const Ogre::Exception& e) {
            core::logError(std::string("Falha ao configurar SkyDome com material '") + std::string(materialName) + "': " + e.what());
        }
    }

    void setSkyBox(std::string_view materialName) override {
        if (!sceneManager_ || materialName.empty()) return;
        try {
            sceneManager_->setSkyBox(true, Ogre::String(materialName));
        } catch (const Ogre::Exception& e) {
            core::logError(std::string("Falha ao configurar SkyBox com material '") + std::string(materialName) + "': " + e.what());
        }
    }

    void disableSky() override {
        if (!sceneManager_) return;
        sceneManager_->setSkyDome(false, "");
        sceneManager_->setSkyBox(false, "");
    }

    void setBackgroundColor(Color color) override {
        if (viewport_) {
            viewport_->setBackgroundColour(Ogre::ColourValue(color.r, color.g, color.b, color.a));
        }
    }

    Ogre::Viewport* viewport() const { return viewport_; }

private:
    Ogre::SceneManager* sceneManager_{nullptr};
    Ogre::RenderWindow* window_{nullptr};
    Ogre::Viewport* viewport_{nullptr};
    std::function<void()> onViewportCreated_{};
    std::unique_ptr<OgreSceneNode> rootNode_;
    std::vector<std::unique_ptr<ICamera>> cameras_;
    std::vector<std::unique_ptr<ISceneObject>> sceneObjects_;
    std::vector<OgreSceneObject*> animatedObjects_;
    std::vector<std::unique_ptr<IParticleSystem>> particleSystems_;
    std::unordered_map<std::string, std::pair<Ogre::Light*, Ogre::SceneNode*>> directionalLights_;
    std::unordered_map<std::string, std::pair<Ogre::Light*, Ogre::SceneNode*>> pointLights_;
};

class OgreInputForwarder final : public OgreBites::InputListener {
public:
    OgreInputForwarder(IInputListener* listener, OgreHud& hud)
        : listener_(listener)
        , hud_(hud) {}

    bool keyPressed(const OgreBites::KeyboardEvent& event) override {
        if (!listener_) return false;
        KeyEvent ke;
        ke.repeat = event.repeat;
        ke.alt = (event.keysym.mod & OgreBites::KMOD_ALT) != 0;
        ke.shift = (event.keysym.mod & OgreBites::KMOD_SHIFT) != 0;
        ke.ctrl = (event.keysym.mod & OgreBites::KMOD_CTRL) != 0;
        const int sym = event.keysym.sym;
        constexpr int kSdlkLCtrl = (1 << 30) | 224;
        constexpr int kSdlkLShift = (1 << 30) | 225;
        constexpr int kSdlkLAlt = (1 << 30) | 226;
        constexpr int kSdlkRCtrl = (1 << 30) | 228;
        constexpr int kSdlkRShift = (1 << 30) | 229;
        constexpr int kSdlkRAlt = (1 << 30) | 230;

        if (sym == kSdlkLAlt || sym == kSdlkRAlt || sym == 1073742050 || sym == 1073742054) {
            hud_.setAltCursorMode(true);
            ke.key = (sym == kSdlkRAlt || sym == 1073742054) ? Key::RightAlt : Key::LeftAlt;
        } else if (sym == kSdlkLShift || sym == 1073742049) {
            ke.key = Key::LeftShift;
        } else if (sym == kSdlkRShift || sym == 1073742053) {
            ke.key = Key::RightShift;
        } else if (sym == 27 || sym == OgreBites::SDLK_ESCAPE) {
            ke.key = Key::Escape;
        } else if (sym == OgreBites::SDLK_F1) {
            ke.key = Key::F1;
        } else if (sym == OgreBites::SDLK_F2) {
            ke.key = Key::F2;
        } else if (sym == OgreBites::SDLK_F3) {
            ke.key = Key::F3;
        } else if (sym == OgreBites::SDLK_F4) {
            ke.key = Key::F4;
        } else if (sym == OgreBites::SDLK_F5) {
            ke.key = Key::F5;
        } else if (sym == OgreBites::SDLK_F6) {
            ke.key = Key::F6;
        } else if (sym == kSdlkLCtrl) {
            ke.key = Key::LeftCtrl;
        } else if (sym == kSdlkRCtrl) {
            ke.key = Key::RightCtrl;
        } else if (sym >= 'A' && sym <= 'Z') {
            ke.key = std::tolower(sym);
        } else {
            ke.key = sym;
        }
        return listener_->onKeyPressed(ke);
    }

    bool keyReleased(const OgreBites::KeyboardEvent& event) override {
        if (!listener_) return false;
        KeyEvent ke;
        ke.repeat = event.repeat;
        ke.alt = (event.keysym.mod & OgreBites::KMOD_ALT) != 0;
        ke.shift = (event.keysym.mod & OgreBites::KMOD_SHIFT) != 0;
        ke.ctrl = (event.keysym.mod & OgreBites::KMOD_CTRL) != 0;
        const int sym = event.keysym.sym;
        constexpr int kSdlkLCtrl = (1 << 30) | 224;
        constexpr int kSdlkLShift = (1 << 30) | 225;
        constexpr int kSdlkLAlt = (1 << 30) | 226;
        constexpr int kSdlkRCtrl = (1 << 30) | 228;
        constexpr int kSdlkRShift = (1 << 30) | 229;
        constexpr int kSdlkRAlt = (1 << 30) | 230;

        if (sym == kSdlkLAlt || sym == kSdlkRAlt || sym == 1073742050 || sym == 1073742054) {
            hud_.setAltCursorMode(false);
            ke.key = (sym == kSdlkRAlt || sym == 1073742054) ? Key::RightAlt : Key::LeftAlt;
        } else if (sym == kSdlkLShift || sym == 1073742049) {
            ke.key = Key::LeftShift;
        } else if (sym == kSdlkRShift || sym == 1073742053) {
            ke.key = Key::RightShift;
        } else if (sym == 27 || sym == OgreBites::SDLK_ESCAPE) {
            ke.key = Key::Escape;
        } else if (sym == OgreBites::SDLK_F1) {
            ke.key = Key::F1;
        } else if (sym == OgreBites::SDLK_F2) {
            ke.key = Key::F2;
        } else if (sym == OgreBites::SDLK_F3) {
            ke.key = Key::F3;
        } else if (sym == OgreBites::SDLK_F4) {
            ke.key = Key::F4;
        } else if (sym == OgreBites::SDLK_F5) {
            ke.key = Key::F5;
        } else if (sym == OgreBites::SDLK_F6) {
            ke.key = Key::F6;
        } else if (sym == kSdlkLCtrl) {
            ke.key = Key::LeftCtrl;
        } else if (sym == kSdlkRCtrl) {
            ke.key = Key::RightCtrl;
        } else if (sym >= 'A' && sym <= 'Z') {
            ke.key = std::tolower(sym);
        } else {
            ke.key = sym;
        }
        return listener_->onKeyReleased(ke);
    }

    bool mouseMoved(const OgreBites::MouseMotionEvent& event) override {
        if (hud_.isMenuVisible() || hud_.isAltCursorMode()) {
            return false;
        }
        if (!listener_) return false;
        MouseMoveEvent me{event.xrel, event.yrel};
        return listener_->onMouseMoved(me);
    }

    bool mousePressed(const OgreBites::MouseButtonEvent& event) override {
        if (hud_.isMenuVisible() || hud_.isAltCursorMode()) {
            return false;
        }
        if (!listener_) return false;
        MouseButtonEvent be;
        if (event.button == OgreBites::BUTTON_RIGHT) {
            be.button = MouseButton::Right;
        } else if (event.button == OgreBites::BUTTON_MIDDLE) {
            be.button = MouseButton::Middle;
        } else {
            be.button = MouseButton::Left;
        }
        return listener_->onMousePressed(be);
    }

    bool mouseReleased(const OgreBites::MouseButtonEvent& event) override {
        if (hud_.isMenuVisible() || hud_.isAltCursorMode()) {
            return false;
        }
        if (!listener_) return false;
        MouseButtonEvent be;
        if (event.button == OgreBites::BUTTON_RIGHT) {
            be.button = MouseButton::Right;
        } else if (event.button == OgreBites::BUTTON_MIDDLE) {
            be.button = MouseButton::Middle;
        } else {
            be.button = MouseButton::Left;
        }
        return listener_->onMouseReleased(be);
    }

    bool mouseWheelRolled(const OgreBites::MouseWheelEvent& event) override {
        if (hud_.isHelpVisible()) {
            hud_.scrollHelp(static_cast<float>(event.y));
            return true;
        }
        if (hud_.isAltCursorMode()) {
            hud_.scrollStatus(static_cast<float>(event.y));
            return true;
        }
        return false;
    }

private:
    IInputListener* listener_{nullptr};
    OgreHud& hud_;
};

class OgreFrameForwarder final : public Ogre::FrameListener {
public:
    OgreFrameForwarder(IGameApp& app, OgreHud& hud, OgreScene& scene)
        : app_(app)
        , hud_(hud)
        , scene_(scene) {}

    bool frameRenderingQueued(const Ogre::FrameEvent& event) override {
        hud_.frameRendered(event);
        const bool continuar = app_.onFrame(event.timeSinceLastFrame);
        if (app_.animationsEnabled()) scene_.advanceAnimations(event.timeSinceLastFrame);
        return continuar;
    }

private:
    IGameApp& app_;
    OgreHud& hud_;
    OgreScene& scene_;
};

} // namespace

OgreRenderer::OgreRenderer(std::string_view applicationName)
    : applicationName_(applicationName) {
}

OgreRenderer::~OgreRenderer() = default;

void OgreRenderer::setRetroPresentation(const RetroPresentationConfig& config) {
    retroConfig_ = config;
}

int OgreRenderer::run(IGameApp& app, IInputListener* inputListener) {
    try {
        if (retroConfig_.enableDownscale || retroConfig_.enableDithering || retroConfig_.enableScanlines) {
            core::logInfo(
                "Apresentação retrô configurada (downscale=" + std::string(retroConfig_.enableDownscale ? "sim" : "não") +
                ", " + std::to_string(retroConfig_.internalWidth) + "x" + std::to_string(retroConfig_.internalHeight) +
                ", dithering=" + std::string(retroConfig_.enableDithering ? "sim" : "não") +
                ", scanlines=" + std::string(retroConfig_.enableScanlines ? "sim" : "não") + ").");
        }
        NimboOgreAppContext appContext(applicationName_);
        appContext.initApp();

#ifdef _WIN32
        HWND hwnd = nullptr;
        appContext.getRenderWindow()->getCustomAttribute("WINDOW", &hwnd);
        if (hwnd != nullptr) {
            ShowWindow(hwnd, SW_MAXIMIZE);
            UpdateWindow(hwnd);
            appContext.getRenderWindow()->windowMovedOrResized();
        }
#endif

        Ogre::Root* root = appContext.getRoot();
        Ogre::SceneManager* sceneManager = root->createSceneManager();
        Ogre::OverlaySystem* overlaySystem = appContext.getOverlaySystem();
        sceneManager->addRenderQueueListener(overlaySystem);
        appContext.initialiseRTShaderSystem();
        Ogre::RTShader::ShaderGenerator::getSingleton().addSceneManager(sceneManager);

        auto hud = std::make_unique<OgreHud>(appContext, appContext.getRenderWindow());
        auto scene = std::make_unique<OgreScene>(sceneManager, appContext.getRenderWindow(),
                                                  [hudPtr = hud.get()] { hudPtr->initialize(); });

        std::unique_ptr<OgreInputForwarder> inputForwarder;
        if (inputListener) {
            inputForwarder = std::make_unique<OgreInputForwarder>(inputListener, *hud);
            appContext.addInputListener(inputForwarder.get());
        }

        app.onInit(*scene, *hud);

        OgreFrameForwarder frameForwarder(app, *hud, *scene);
        root->addFrameListener(&frameForwarder);

        root->startRendering();

        root->removeFrameListener(&frameForwarder);
        app.onShutdown();

        if (inputForwarder) {
            appContext.removeInputListener(inputForwarder.get());
        }
        sceneManager->removeRenderQueueListener(overlaySystem);
        hud.reset();
        scene.reset();
        appContext.closeApp();
        return 0;
    } catch (const Ogre::Exception& exception) {
        core::logError(exception.getFullDescription());
        return 1;
    }
}

namespace {
const bool registeredRenderer = [] {
    setDefaultRendererFactory([](std::string_view name) { return std::make_unique<OgreRenderer>(name); });
    return true;
}();
} // namespace

} // namespace nimbo::renderer
