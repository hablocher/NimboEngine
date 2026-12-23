#include "OgreSceneObject.h"

#include <OgreAnimationState.h>
#include <OgreDataStream.h>
#include <OgreMaterial.h>
#include <OgreMaterialManager.h>
#include <OgrePass.h>
#include <OgreRoot.h>
#include <OgreTechnique.h>

#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

namespace {

void verificar(bool condicao, const char* mensagem) {
    if (!condicao) throw std::runtime_error(mensagem);
}

bool proximo(float valor, float esperado) {
    return std::abs(valor - esperado) < 0.0001F;
}

class ObjetoSemAnimacao final : public nimbo::renderer::ISceneObject {
public:
    void setMaterialName(std::string_view) override {}
    void setCastShadows(bool) override {}
    void setVisible(bool) override {}
};

} // namespace

int main() {
    try {
        ObjetoSemAnimacao semAnimacao;
        verificar(!semAnimacao.hasAnimation("Oscilacao"), "Objeto sem suporte não deve indicar animação");
        verificar(!semAnimacao.setAnimationEnabled("Oscilacao", true), "Objeto sem suporte deve rejeitar ativação");
        verificar(!semAnimacao.animationLength("Oscilacao"), "Objeto sem suporte não deve indicar duração");
        nimbo::renderer::detail::OgreSceneObject vazio(nullptr);
        verificar(!vazio.hasAnimation("Oscilacao"), "Objeto Ogre sem entidade não deve indicar animação");

        Ogre::AnimationStateSet estados;
        estados.createAnimationState("Oscilacao", 0.0F, 2.0F);
        nimbo::renderer::detail::OgreSceneObject objeto(nullptr, &estados);
        verificar(objeto.hasAnimation("Oscilacao"), "Animação esquelética deve estar disponível");
        verificar(!objeto.animationEnabled("Oscilacao"), "Animação inicialmente deve estar desabilitada");
        verificar(!objeto.hasAnimation("Inexistente"), "Animação inexistente deve ser rejeitada");
        verificar(!objeto.setAnimationEnabled("Inexistente", true), "Ativação inexistente deve ser rejeitada");
        verificar(!objeto.setAnimationLoop("Inexistente", true), "Repetição inexistente deve ser rejeitada");
        verificar(!objeto.setAnimationTime("Inexistente", 0.0F), "Tempo inexistente deve ser rejeitado");
        verificar(!objeto.animationTime("Inexistente"), "Tempo inexistente não deve ser retornado");
        verificar(!objeto.animationLength("Inexistente"), "Duração inexistente não deve ser retornada");
        verificar(objeto.animationLength("Oscilacao") == 2.0F, "Duração deve ser preservada");
        verificar(objeto.setAnimationTime("Oscilacao", 0.5F), "Definição de tempo deve funcionar");
        verificar(!objeto.setAnimationTime("Oscilacao", std::numeric_limits<float>::quiet_NaN()), "Tempo inválido deve ser rejeitado");
        objeto.advanceEnabledAnimations(0.25F);
        verificar(proximo(*objeto.animationTime("Oscilacao"), 0.5F), "Animação desabilitada não deve avançar");
        verificar(objeto.setAnimationEnabled("Oscilacao", true), "Ativação deve funcionar");
        verificar(objeto.animationEnabled("Oscilacao"), "Estado habilitado deve ser consultável");
        objeto.advanceEnabledAnimations(0.25F);
        verificar(proximo(*objeto.animationTime("Oscilacao"), 0.75F), "Animação habilitada deve avançar");
        verificar(objeto.setAnimationEnabled("Oscilacao", false), "Pausa deve funcionar");
        objeto.advanceEnabledAnimations(0.25F);
        verificar(proximo(*objeto.animationTime("Oscilacao"), 0.75F), "Pausa deve preservar o tempo");
        verificar(objeto.setAnimationTime("Oscilacao", 0.0F), "Reinício deve funcionar");
        verificar(objeto.setAnimationLoop("Oscilacao", true), "Repetição deve funcionar");
        verificar(objeto.setAnimationEnabled("Oscilacao", true), "Retomada deve funcionar");
        objeto.advanceEnabledAnimations(2.25F);
        verificar(proximo(*objeto.animationTime("Oscilacao"), 0.25F), "Repetição deve voltar ao início");
        verificar(objeto.setAnimationLoop("Oscilacao", false), "Desativação da repetição deve funcionar");
        objeto.advanceEnabledAnimations(3.0F);
        verificar(proximo(*objeto.animationTime("Oscilacao"), 2.0F), "Sem repetição deve parar no final");
        {
            Ogre::Root raiz("", "", "");
            std::string script = "material TesteIluminacao\n{\n technique\n {\n pass\n {\n lighting on\n ambient 0.1 0.2 0.3 1\n diffuse 0.1 0.2 0.3 1\n emissive 0 0 0 1\n }\n }\n}";
            Ogre::DataStreamPtr fluxo = std::make_shared<Ogre::MemoryDataStream>(script.data(), script.size(), false);
            Ogre::MaterialManager::getSingleton().parseScript(fluxo, Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME);
            auto material = Ogre::MaterialManager::getSingleton().getByName("TesteIluminacao");
            verificar(material != nullptr, "Ogre deve carregar material de teste");
            const auto* passe = material->getTechnique(0)->getPass(0);
            verificar(passe->getLightingEnabled(), "Ogre deve preservar iluminação habilitada");
            verificar(passe->getAmbient() == passe->getDiffuse(), "Ogre deve preservar a cor ambiente igual à difusa");
            verificar(passe->getAmbient().r < passe->getAmbient().b, "Ogre deve preservar os canais de cor do material");
        }
        std::cout << "NimboRendererAnimationTests: OK\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << erro.what() << '\n';
        return 1;
    }
}
