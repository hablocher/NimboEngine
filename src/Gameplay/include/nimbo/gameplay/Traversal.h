#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace nimbo::gameplay {

/// Vetor 3D mínimo das ferramentas de deslocamento, sem dependência de Physics.
struct TraversalVector {
    float x{};
    float y{};
    float z{};
};

/// Volume axial que delimita posições válidas da base de um corpo.
struct TraversalBounds {
    TraversalVector minimum{};
    TraversalVector maximum{};
};

/// Cilindro vertical apoiado em `base`, usado como colisor simplificado.
struct TraversalCylinder {
    TraversalVector base{};
    float radius{0.0F};
    float height{0.0F};
};

/// Níveis de intensidade de salto configurável.
enum class JumpStrength : std::uint8_t {
    Weak,
    Medium,
    Strong
};

struct JumpProfile {
    JumpStrength strength{JumpStrength::Medium};
    float initialVelocity{0.0F};
};

/// Retorna o perfil associado ao nível de salto.
const JumpProfile& jumpProfile(JumpStrength strength);

/// Retorna o nome amigável do nível de salto (ex.: WEAK, MEDIUM, STRONG).
std::string_view jumpStrengthName(JumpStrength strength);

/// Alterna ciclicamente para o próximo nível de salto (Weak -> Medium -> Strong -> Weak).
JumpStrength nextJumpStrength(JumpStrength current);

/// Controlador reutilizável de nível e velocidade de salto.
class JumpController {
public:
    explicit JumpController(JumpStrength initialStrength = JumpStrength::Medium);

    /// Alterna ciclicamente para o próximo nível e retorna o novo nível.
    JumpStrength cycleStrength();
    void setStrength(JumpStrength strength);
    JumpStrength strength() const;

    /// Retorna a velocidade vertical de impulso para o salto no nível atual.
    float jumpVelocity() const;

    /// Valida e restaura estado persistido.
    bool restore(JumpStrength strength);
    void reset();

private:
    JumpStrength strength_{JumpStrength::Medium};
};

/// Indica se dois cilindros verticais se sobrepõem.
bool cylindersOverlap(const TraversalCylinder& first, const TraversalCylinder& second);

/// Indica se um ponto está dentro dos limites, com tolerância numérica.
bool insideBounds(TraversalVector point, const TraversalBounds& bounds);

/// Zona que restringe ou permite o voo (ex.: zonas proibidas ou zonas exclusivas).
struct FlightZone {
    TraversalBounds bounds{};
    bool allowed{true};
};

/// Parâmetros do voo limitado por energia.
struct FlightProfile {
    /// Duração máxima de voo contínuo, em segundos.
    float maximumEnergySeconds{3.0F};
    /// Segundos de energia recuperados por segundo enquanto o corpo está no chão.
    float rechargeRate{1.0F};
    /// Energia mínima necessária para ativar o voo.
    float minimumActivationEnergy{0.5F};
    /// Velocidade vertical aplicada ao subir ou descer.
    float verticalSpeed{4.0F};
};

/// Controla ativação, consumo e recarga de energia de voo.
///
/// A ferramenta não integra posição: o jogo consulta `verticalVelocity()` e
/// aplica o deslocamento no seu próprio modelo de movimento.
class FlightController {
public:
    explicit FlightController(FlightProfile profile = {});

    /// Verifica se uma posição está em zona autorizada para voo.
    bool canFlyAt(TraversalVector position, std::span<const FlightZone> zones = {}) const;

    /// Alterna o voo. A ativação exige `minimumActivationEnergy` e permissão na posição.
    /// @return estado ativo após a chamada.
    bool toggle(bool permitted = true);

    /// Consome energia em voo e recarrega no chão; encerra o voo ao esgotar ou sair de zona autorizada.
    void update(float deltaSeconds, bool grounded, bool permitted = true);

    /// Velocidade vertical desejada para os comandos de subir/descer.
    float verticalVelocity(bool ascend, bool descend) const;

    bool active() const;
    float energy() const;
    float energyRatio() const;
    const FlightProfile& profile() const;

    /// Restaura estado persistido; rejeita valores fora do perfil.
    bool restore(bool active, float energy);
    void reset();

private:
    FlightProfile profile_{};
    bool active_{false};
    float energy_{0.0F};
};

/// Parâmetros do teletransporte com alcance limitado.
struct TeleportProfile {
    float maximumRange{10.0F};
    /// Distância mínima para que o destino seja aceito.
    float minimumRange{1.0F};
    /// Resolução da amostragem ao longo do raio.
    float stepDistance{0.25F};
    float cooldownSeconds{1.5F};
};

/// Retorna o perfil padrão de voo para jogos FPS.
inline FlightProfile defaultFpsFlightProfile() noexcept {
    FlightProfile profile{};
    profile.maximumEnergySeconds = 5.0F;
    profile.rechargeRate = 1.0F;
    profile.minimumActivationEnergy = 0.5F;
    profile.verticalSpeed = 6.0F;
    return profile;
}

/// Retorna o perfil padrão de teletransporte para jogos FPS.
inline TeleportProfile defaultFpsTeleportProfile() noexcept {
    TeleportProfile profile{};
    profile.maximumRange = 10.0F;
    profile.minimumRange = 1.0F;
    profile.stepDistance = 0.25F;
    profile.cooldownSeconds = 1.5F;
    return profile;
}

enum class TeleportRejection : std::uint8_t {
    None,
    CoolingDown,
    InvalidRequest,
    NoValidDestination
};

/// Pedido de teletransporte descrito no espaço do jogo.
struct TeleportRequest {
    TraversalVector origin{};
    /// Direção do raio; não precisa estar normalizada.
    TraversalVector direction{};
    TraversalBounds bounds{};
    float bodyRadius{0.4F};
    float bodyHeight{1.8F};
    std::span<const TraversalCylinder> obstacles{};
};

struct TeleportResult {
    bool accepted{false};
    TraversalVector destination{};
    float distance{0.0F};
    TeleportRejection rejection{TeleportRejection::None};
};

/// Planeja e executa teletransportes com validação de destino.
///
/// O raio avança da origem até o alcance máximo e é interrompido ao sair dos
/// limites. Em seguida recua até o primeiro ponto que não sobreponha
/// obstáculos; se nenhum ponto além do alcance mínimo for válido, o pedido é
/// rejeitado.
class TeleportController {
public:
    explicit TeleportController(TeleportProfile profile = {});

    /// Calcula o destino sem considerar nem iniciar o cooldown.
    TeleportResult plan(const TeleportRequest& request) const;
    /// Planeja respeitando o cooldown e o inicia quando o pedido é aceito.
    TeleportResult tryTeleport(const TeleportRequest& request);
    /// Valida limites e sobreposição de um corpo apoiado em `point`.
    bool isValidDestination(TraversalVector point, const TeleportRequest& request) const;

    void update(float deltaSeconds);
    bool ready() const;
    float cooldownRemaining() const;
    const TeleportProfile& profile() const;

    /// Restaura o cooldown persistido; rejeita valores fora do perfil.
    bool restore(float cooldownRemaining);
    void reset();

private:
    TeleportProfile profile_{};
    float cooldownRemaining_{0.0F};
};

std::string_view teleportRejectionName(TeleportRejection rejection);

/// Caixa de colisão axial para cinemática e mapa.
struct TraversalBox {
    TraversalVector position{};
    TraversalVector halfExtent{};
};

/// Rampa orientada no plano XZ com elevação contínua.
struct TraversalRamp {
    TraversalVector baseCenter{};
    float width{4.0F};
    float length{8.0F};
    float height{3.0F};
    TraversalVector direction{0.0F, 0.0F, -1.0F}; // Normalizado no plano XZ
};

/// Volume de escada vertical (ladder) para escalada livre.
struct LadderZone {
    TraversalVector bottomCenter{};
    float height{6.0F};
    float width{1.2F};
    float depth{0.6F};
    TraversalVector outwardNormal{0.0F, 0.0F, 1.0F}; // Vetor normal apontando para o jogador
};

/// Controlador de engate e escalada em escadas verticais.
class LadderController {
public:
    explicit LadderController(float climbSpeed = 3.5F);

    /// Tenta engatar na escada mais próxima se o jogador estiver no volume e olhando para ela.
    bool tryAttach(
        TraversalVector playerPosition,
        TraversalVector lookDirection,
        std::span<const LadderZone> ladders);

    /// Atualiza subida ou descida.
    /// Retorna o deslocamento vertical a aplicar.
    float updateClimb(float deltaSeconds, bool moveUp, bool moveDown);

    /// Desengata voluntariamente (ex.: pulo para trás) ou por fim da escada.
    void detach();

    /// Verifica se o jogador deve se desengatar no topo e receber um passo à frente.
    bool reachedTop(TraversalVector playerPosition) const;

    /// Verifica se o jogador alcançou o chão na base da escada.
    bool reachedBottom(TraversalVector playerPosition) const;

    bool onLadder() const;
    float climbSpeed() const;
    const LadderZone* activeLadder() const;

    bool restore(bool onLadder);
    void reset();

private:
    float climbSpeed_{3.5F};
    bool onLadder_{false};
    LadderZone activeLadder_{};
};

/// Ambiente geométrico estático consultado pela cinemática do jogador.
///
/// ### Conceitos Teóricos e Links de Estudo:
/// - **Kinematic Character Controller (KCC)**:
///   Diferente de simulações com esferas ou cápsulas físicas em motores de física (Jolt/PhysX),
///   jogadores de FPS clássicos (Quake, DOOM, Source) utilizam controladores cinemáticos manuais.
///   Isso elimina instabilidade, fricção indesejada em paredes e oscilações ao subir degraus ou rampas.
///   Wikis:
///   - Cinemática clássica: https://en.wikipedia.org/wiki/Kinematics
///   - Detecção de colisão: https://en.wikipedia.org/wiki/Collision_detection
/// - **Separating Axis Theorem (SAT) e AABB / Cilindro**:
///   Wikis:
///   - https://en.wikipedia.org/wiki/Hyperplane_separation_theorem
///   - https://en.wikipedia.org/wiki/Bounding_volume
struct KinematicEnvironment {
    TraversalBounds bounds{};
    std::span<const TraversalBox> obstacles{};
    std::span<const TraversalRamp> ramps{};
    float maxStepHeight{0.40F};
    float playerRadius{0.40F};
    float playerHeight{1.80F};
};

/// Resultado do passo de cinemática com resolução de colisão.
struct KinematicStepResult {
    TraversalVector newPosition{};
    bool grounded{false};
    bool steppedUp{false};
    bool onSlope{false};
    bool hitWall{false};
};

/// Executa movimento cinemático resolvendo colisão com paredes, step-up em degraus e aderência a rampas.
///
/// ### Algoritmo de Resolução em Três Etapas (Quake / Source Style):
/// 1. **Teste de Penetração Direta**:
///    Testa o deslocamento planar desejado contra todos os obstáculos AABB utilizando interseção cilindro-caixa.
/// 2. **Step-Up Automático (Subida de Degraus)**:
///    Se houver colisão frontal contra uma caixa e a diferença vertical entre o topo da caixa e os pés
///    for menor ou igual a `maxStepHeight` (ex: 0.40m), o jogador é automaticamente elevado para o topo do degrau.
/// 3. **Wall Slide (Deslizamento em Paredes)**:
///    Se o degrau for muito alto, a componente de movimento perpendicular à parede é anulada e o vetor
///    restante é projetado no plano tangencial da parede (movimento deslizante desacoplado em X e Z).
/// 4. **Aderência ao Chão / Rampas (Ground Adherence)**:
///    Determina o ponto de apoio firme através de `findGroundHeight`. Se estiver sobre uma rampa válida,
///    o jogador acompanha a inclinação suavemente sem saltar ou descolar.
///
/// Wikis para estudo:
/// - Wall sliding / Sliding vector: https://en.wikipedia.org/wiki/Collision_detection
/// - Kinematics: https://en.wikipedia.org/wiki/Kinematics
KinematicStepResult resolveKinematicMovement(
    TraversalVector currentPosition,
    TraversalVector desiredMovement,
    const KinematicEnvironment& env);

/// Retorna a altura de piso firme (ground Y) mais alta abaixo ou no ponto dado.
/// Avalia limites de arena, rampas inclinadas e topos de caixas de obstáculos.
/// Se o jogador estiver transitando sob uma rampa elevada, a rampa não atua como chão,
/// permitindo passagem livre por baixo.
float findGroundHeight(
    TraversalVector position,
    float currentY,
    const KinematicEnvironment& env);

/// Retorna a altura máxima permitida para a base (pés) do jogador devido ao teto (limite superior ou obstáculos acima).
///
/// ### Resolução de Colisão no Teto (Roof Bump):
/// Durante a fase ascendente do salto (\f$ v_y > 0 \f$), se a cabeça do jogador (\f$ y + \text{playerHeight} \f$)
/// colidir com o teto, a velocidade vertical é truncada imediatamente para 0, iniciando a queda acelerada pela gravidade.
///
/// Wiki: https://en.wikipedia.org/wiki/Euler_method
float findCeilingHeight(
    TraversalVector position,
    float currentY,
    const KinematicEnvironment& env);

} // namespace nimbo::gameplay

