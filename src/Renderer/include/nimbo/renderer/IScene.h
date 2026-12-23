#pragma once

#include "nimbo/physics/Physics.h"
#include "nimbo/renderer/ICamera.h"
#include "nimbo/renderer/ILightingSystem.h"
#include "nimbo/renderer/IParticleSystem.h"
#include "nimbo/renderer/ISceneNode.h"
#include "nimbo/renderer/ISceneObject.h"
#include "nimbo/renderer/RendererTypes.h"

#include <cstddef>
#include <span>
#include <string_view>

namespace nimbo::renderer {

/// Contrato abstrato da cena tridimensional agnóstica de renderizador.
///
/// ### Conceitos Fundamentais e Links de Estudo:
/// - **Padrão Grafo de Cena (Scene Graph)**:
///   Estrutura de dados hierárquica em árvore onde nós filhos herdam transformações espaciais
///   (posição, rotação e escala) de nós pais através da multiplicação em cascata de matrizes de transformação 4x4.
///   Wikis:
///   - https://en.wikipedia.org/wiki/Scene_graph
///   - Matriz de transformação afim 3D: https://en.wikipedia.org/wiki/Transformation_matrix
/// - **Geometria Indexada (Vertex Buffer e Index Buffer)**:
///   `createCustomMesh` envia buffers de vértices e listas de índices para a GPU, permitindo reutilização
///   de vértices compartilhados e máxima eficiência na renderização de sólidos convexos.
///   Wiki: https://en.wikipedia.org/wiki/Vertex_buffer
/// - **Sistemas de Partículas (Particle Systems)**:
///   Simulação de emissores pontuais ou volumétricos para efeitos visuais dinâmicos (faíscas, fumaça, fragmentos).
///   Wiki: https://en.wikipedia.org/wiki/Particle_system
class IScene : public virtual ILightingSystem {
public:
    virtual ~IScene() = default;

    virtual ISceneNode* rootNode() = 0;
    virtual ICamera* createCamera(std::string_view name) = 0;

    /// Permite trocar a iluminação sem substituir a cena; o sistema fornecido deve sobreviver à cena.
    virtual void setLightingSystem(ILightingSystem* system) { lightingSystem_ = system; }
    virtual ILightingSystem& lighting() { return lightingSystem_ ? *lightingSystem_ : *this; }

    virtual void createMaterial(std::string_view name, Color color, bool emissive = false) = 0;
    virtual ISceneObject* createCubeMesh(std::string_view name, std::string_view materialName, Color vertexColor) = 0;

    /// Cria uma malha esférica 3D geometricamente redonda com coordenadas UV equirretangulares (para Sol, Lua e orbes).
    virtual ISceneObject* createSphereMesh(
        std::string_view name,
        std::string_view materialName,
        Color vertexColor,
        float radius = 1.0F,
        int rings = 32,
        int segments = 32) {
        (void)radius;
        (void)rings;
        (void)segments;
        return createCubeMesh(name, materialName, vertexColor);
    }

    /// Cria um plano vertical (Sprite / Quad 2.5D) texturizado para renderização de personagens e projéteis no estilo Doom / Boltgun.
    virtual ISceneObject* createSpriteQuad(
        std::string_view name,
        std::string_view materialName,
        float width,
        float height) {
        (void)name;
        (void)materialName;
        (void)width;
        (void)height;
        return nullptr;
    }

    virtual ISceneObject* createCustomMesh(
        std::string_view name,
        std::string_view materialName,
        Color vertexColor,
        std::span<const physics::Vector3> vertices,
        std::span<const unsigned short> indices,
        std::span<const physics::Vector3> normals = {}) {
        (void)name;
        (void)materialName;
        (void)vertexColor;
        (void)vertices;
        (void)indices;
        (void)normals;
        return nullptr;
    }

    /// Cria um objeto visual associado a uma malha 3D externa (.mesh) carregada pelo sistema de recursos.
    virtual ISceneObject* createMeshObject(
        std::string_view name,
        std::string_view meshName,
        std::string_view materialName = {}) {
        (void)name;
        (void)meshName;
        (void)materialName;
        return nullptr;
    }

    virtual IParticleSystem* createParticleSystem(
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
        Color color) = 0;

    virtual void setBackgroundColor(Color color) = 0;

    virtual void setSkyDome(std::string_view materialName, float curvature = 10.0F, float tiling = 8.0F) {
        (void)materialName;
        (void)curvature;
        (void)tiling;
    }

    virtual void setSkyBox(std::string_view materialName) {
        (void)materialName;
    }

    virtual void disableSky() {}

private:
    ILightingSystem* lightingSystem_{nullptr};
};

} // namespace nimbo::renderer
