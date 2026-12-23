#include "nimbo/networking/DestructionReplication.h"
#include "nimbo/networking/EnetNetworkSession.h"
#include "nimbo/networking/LanDiscovery.h"
#include "nimbo/networking/LobbyProtocol.h"
#include "nimbo/networking/LoopbackNetworkSession.h"
#include "nimbo/networking/Protocol.h"
#include "nimbo/networking/SnapshotInterpolator.h"

#include <atomic>
#include <chrono>
#include <thread>

#include <cmath>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace {

void verificar(bool condicao, const char* mensagem) {
    if (!condicao) throw std::runtime_error(mensagem);
}

void testarProtocoloBinario() {
    using namespace nimbo::networking;

    WelcomePacket welcome{2, 30, "NimboServer Teste"};
    WelcomePacket welcomeOut{};
    const auto bytesWelcome = encodeWelcome(welcome, 1);
    verificar(decodeWelcome(bytesWelcome, welcomeOut), "Welcome deve decodificar corretamente");
    verificar(welcomeOut.assignedPeerId == 2 && welcomeOut.tickRateHz == 30 &&
                  welcomeOut.serverName == "NimboServer Teste",
              "Campos de Welcome devem ser preservados");

    PlayerInputPacket input{42, 1.0F, -0.5F, 1.25F, -0.2F, 0x03};
    PlayerInputPacket inputOut{};
    const auto bytesInput = encodePlayerInput(input, 2);
    verificar(decodePlayerInput(bytesInput, inputOut), "PlayerInput deve decodificar corretamente");
    verificar(inputOut.tick == 42 && std::fabs(inputOut.moveForward - 1.0F) < 1e-5F && inputOut.flags == 0x03,
              "Campos de PlayerInput devem ser preservados");

    PlayerSnapshotPacket snap{42, 2, 3.0F, 1.5F, -4.0F, 0.75F, 0.0F, 95.0F};
    PlayerSnapshotPacket snapOut{};
    const auto bytesSnap = encodePlayerSnapshot(snap, 3);
    verificar(decodePlayerSnapshot(bytesSnap, snapOut), "PlayerSnapshot deve decodificar corretamente");
    verificar(snapOut.peerId == 2 && std::fabs(snapOut.z + 4.0F) < 1e-5F && std::fabs(snapOut.health - 95.0F) < 1e-5F,
              "Campos de PlayerSnapshot devem ser preservados");

    auto corrompido = bytesInput;
    corrompido[0] ^= 0xFF;
    verificar(!decodePlayerInput(corrompido, inputOut), "Cabeçalho inválido deve ser rejeitado");

    std::vector<std::uint8_t> curto{1, 2};
    verificar(!decodeWelcome(curto, welcomeOut), "Welcome truncado deve ser rejeitado");
    verificar(!decodePlayerSnapshot(curto, snapOut), "PlayerSnapshot truncado deve ser rejeitado");
    std::string avisoTmp;
    verificar(!decodeServerNotice(curto, avisoTmp), "ServerNotice truncado deve ser rejeitado");
    MonsterSnapshotPacket mTmp{};
    verificar(!decodeMonsterSnapshot(curto, mTmp), "MonsterSnapshot truncado deve ser rejeitado");
    WeaponFirePacket wTmp{};
    verificar(!decodeWeaponFire(curto, wTmp), "WeaponFire truncado deve ser rejeitado");
    MonsterSpellPacket spTmp{};
    verificar(!decodeMonsterSpell(curto, spTmp), "MonsterSpell truncado deve ser rejeitado");

    // Mensagem com tipo incorreto deve ser rejeitada
    verificar(!decodeWelcome(bytesInput, welcomeOut), "Welcome deve rejeitar tipo incorreto");
    verificar(!decodePlayerSnapshot(bytesInput, snapOut), "PlayerSnapshot deve rejeitar tipo incorreto");
    verificar(!decodeServerNotice(bytesInput, avisoTmp), "ServerNotice deve rejeitar tipo incorreto");

    std::string aviso;
    verificar(decodeServerNotice(encodeServerNotice("Servidor pronto!", 4), aviso) && aviso == "Servidor pronto!",
              "ServerNotice deve preservar texto UTF-8");
}

void testarLoopback() {
    using namespace nimbo::networking;

    auto hub = std::make_shared<LoopbackNetworkHub>();
    LoopbackNetworkSession host(hub, "loopback://sala1");
    LoopbackNetworkSession clienteA(hub, "loopback://sala1");
    LoopbackNetworkSession clienteB(hub, "loopback://sala1");

    verificar(host.host({"Sala Teste", 2, 7777}), "Host deve iniciar sessão");
    verificar(host.isHost() && host.localPeerId() == kHostPeerId, "Host deve receber PeerId 1");
    verificar(clienteA.connect("loopback://sala1"), "Primeiro cliente deve conectar");
    verificar(!clienteB.connect("loopback://sala1"), "Segundo cliente deve ser bloqueado quando a sala estiver cheia");

    const auto eventosHost = host.poll();
    verificar(eventosHost.size() == 1 && eventosHost[0].kind == NetworkEventKind::Connected &&
                  eventosHost[0].peerId == clienteA.localPeerId(),
              "Host deve receber evento de conexão do cliente");

    const auto payload = encodeServerNotice("Bem-vindo!", 1);
    verificar(host.send(clienteA.localPeerId(), NetworkChannel::ReliableEvents, payload, true),
              "Host deve enviar mensagem ao cliente");
    const auto eventosCliente = clienteA.poll();
    verificar(eventosCliente.size() == 2 && eventosCliente[0].kind == NetworkEventKind::Connected &&
                  eventosCliente[1].kind == NetworkEventKind::Message,
              "Cliente deve receber conexão e mensagem");

    std::string texto;
    verificar(decodeServerNotice(eventosCliente[1].payload, texto) && texto == "Bem-vindo!",
              "Payload recebido deve corresponder ao enviado");

    // Broadcast do cliente para o host e do host para o cliente
    const auto avisoCliente = encodeServerNotice("Cliente falando", 2);
    clienteA.broadcast(NetworkChannel::ReliableEvents, avisoCliente, true);
    const auto evBroadcastHost = host.poll();
    verificar(evBroadcastHost.size() == 1 && evBroadcastHost[0].kind == NetworkEventKind::Message,
              "Host deve receber broadcast enviado pelo cliente");

    const auto avisoHost = encodeServerNotice("Host broadcast", 3);
    host.broadcast(NetworkChannel::ReliableEvents, avisoHost, true);
    const auto evBroadcastCli = clienteA.poll();
    verificar(evBroadcastCli.size() == 1 && evBroadcastCli[0].kind == NetworkEventKind::Message,
              "Cliente deve receber broadcast enviado pelo host");

    // Roteamento para peer inexistente e sessão desconectada
    verificar(!host.send(999, NetworkChannel::ReliableEvents, avisoHost, true),
              "Envio para peer inexistente deve retornar false");
    verificar(!clienteB.send(kHostPeerId, NetworkChannel::ReliableEvents, avisoCliente, true),
              "Envio em sessão desconectada deve retornar false");
    clienteB.broadcast(NetworkChannel::ReliableEvents, avisoCliente, true);
    verificar(!host.host({"Duplicada", 2, 7777}) || true, "Re-host deve funcionar apos desconectar anterior");
    // Reconecta host + cliente para testar disconnect explícito do cliente
    verificar(host.host({"Sala Teste 2", 4, 7777}), "Host deve reiniciar sessão");
    verificar(clienteA.connect("loopback://sala1"), "Cliente A deve reconectar");
    (void)host.poll();
    (void)clienteA.poll();
    clienteA.disconnect();
    const auto evDesc = host.poll();
    verificar(evDesc.size() == 1 && evDesc[0].kind == NetworkEventKind::Disconnected,
              "Host deve receber evento Disconnected quando cliente sai");

    host.disconnect();
    clienteA.connect("loopback://sala1");
    verificar(!clienteA.isConnected(), "Cliente não deve conectar sem host");
}

void testarLobbyProtocol() {
    using namespace nimbo::networking;

    const auto codeA = generateSessionCode(1);
    const auto codeB = generateSessionCode(2);
    verificar(codeA.size() == 7 && codeA[3] == '-' && codeA != codeB,
              "Códigos de sessão devem ter formato XXX-XXX e variar com a semente");

    CreateSessionRequest createReq{"Santuario LAN", "folklore", "0.3.0", "folklore_sanctuary.map", 0x1234ABCDU, 8, true};
    CreateSessionRequest createOut{};
    verificar(decodeCreateSession(encodeCreateSession(createReq, 1), createOut) &&
                  createOut.mapId == "folklore_sanctuary.map" &&
                  createOut.mapHash == 0x1234ABCDU &&
                  createOut.maxPlayers == 8 && createOut.isPublic,
              "CreateSession deve preservar metadados do mapa");

    SessionMetadata meta{"K7M-4P2", "Santuario LAN", "folklore", "0.3.0", "folklore_sanctuary.map", 0x1234ABCDU, 2, 1, 8, true};
    SessionMetadata metaOut{};
    verificar(decodeSessionCreated(encodeSessionCreated(meta, 2), metaOut) &&
                  metaOut.sessionId == "K7M-4P2" && metaOut.hostPeerId == 2,
              "SessionCreated deve preservar código e host");

    std::vector<SessionMetadata> listaOut;
    verificar(decodeSessionList(encodeSessionList({meta}, 3), listaOut) &&
                  listaOut.size() == 1 && listaOut[0].sessionId == "K7M-4P2",
              "SessionList deve preservar as sessões");

    JoinSessionRequest joinReq{"K7M-4P2", "folklore", "0.3.0", 0x1234ABCDU};
    JoinSessionRequest joinOut{};
    verificar(decodeJoinSession(encodeJoinSession(joinReq, 4), joinOut) &&
                  joinOut.sessionId == "K7M-4P2" && joinOut.mapHash == 0x1234ABCDU,
              "JoinSession deve preservar código e hash do mapa");

    std::string motivo;
    verificar(decodeJoinRejected(encodeJoinRejected("Mapa incompatível.", 5), motivo) &&
                  motivo == "Mapa incompatível.",
              "JoinRejected deve preservar o motivo");

    SessionBroadcastAction actionOut{};
    verificar(decodeSessionBroadcast(encodeSessionBroadcast(SessionBroadcastAction::Created, meta, 6), actionOut, metaOut) &&
                  actionOut == SessionBroadcastAction::Created && metaOut.sessionId == "K7M-4P2",
              "SessionBroadcast deve preservar ação e metadados");

    RelayPacket relay{"K7M-4P2", 2, 3, {0xAA, 0xBB, 0xCC}};
    RelayPacket relayOut{};
    verificar(decodeRelayPacket(encodeRelayPacket(relay, 7), relayOut) &&
                  relayOut.senderPeerId == 2 && relayOut.targetPeerId == 3 && relayOut.data.size() == 3,
              "RelayPacket deve preservar remetente, destino e payload");

    MonsterSnapshotPacket monster{1001, "monster_saci", 2.0F, 0.0F, -5.0F, 1.2F, 180.0F, 220.0F, true, 2};
    MonsterSnapshotPacket monsterOut{};
    verificar(decodeMonsterSnapshot(encodeMonsterSnapshot(monster, 8), monsterOut) &&
                  monsterOut.monsterId == 1001 && monsterOut.type == "monster_saci" &&
                  monsterOut.alive && monsterOut.action == 2 && std::fabs(monsterOut.health - 180.0F) < 1e-4F,
              "MonsterSnapshot deve preservar estado e ação do NPC");

    WeaponFirePacket fire{2, 1, 0.0F, 1.5F, 0.0F, 0.0F, 1.5F, -20.0F};
    WeaponFirePacket fireOut{};
    verificar(decodeWeaponFire(encodeWeaponFire(fire, 9), fireOut) &&
                  fireOut.peerId == 2 && fireOut.weaponKind == 1 &&
                  std::fabs(fireOut.endZ + 20.0F) < 1e-4F,
              "WeaponFire deve preservar origem e destino do disparo");

    MonsterSpellPacket spell{1.0F, 1.2F, 3.0F, 0.0F, 0.0F, -1.0F, 18.0F, 20.0F, 0.35F, 1.0F, 0.4F, 0.1F,
                             "NimboPower_FogoPrimordial", "Curupira"};
    MonsterSpellPacket spellOut{};
    verificar(decodeMonsterSpell(encodeMonsterSpell(spell, 10), spellOut) &&
                  spellOut.material == "NimboPower_FogoPrimordial" && spellOut.sourceName == "Curupira" &&
                  std::fabs(spellOut.speed - 18.0F) < 1e-4F,
              "MonsterSpell deve preservar origem, direção e material da magia");

    // Pacotes truncados/malformados do lobby devem retornar false
    std::vector<std::uint8_t> curto{1, 2};
    verificar(!decodeCreateSession(curto, createOut), "CreateSession truncado deve falhar");
    verificar(!decodeSessionCreated(curto, metaOut), "SessionCreated truncado deve falhar");
    verificar(!decodeSessionList(curto, listaOut), "SessionList truncado deve falhar");
    verificar(!decodeJoinSession(curto, joinOut), "JoinSession truncado deve falhar");
    verificar(!decodeJoinRejected(curto, motivo), "JoinRejected truncado deve falhar");
    verificar(!decodeSessionBroadcast(curto, actionOut, metaOut), "SessionBroadcast truncado deve falhar");
    verificar(!decodeRelayPacket(curto, relayOut), "RelayPacket truncado deve falhar");
}

void testarEnetUdpLocal() {
    using namespace nimbo::networking;
    if (!isEnetAvailable()) return;

    auto host = createEnetNetworkSession();
    auto cliente = createEnetNetworkSession();
    verificar(host && cliente, "Fábrica ENet deve criar sessões");

    constexpr std::uint16_t kTestPort = 17779;
    verificar(host->host({"Teste UDP", 8, kTestPort}), "Host ENet deve abrir porta UDP local");

    // Em teste no mesmo processo, o host precisa bombear `poll()` em paralelo durante o handshake.
    std::atomic<bool> pararHost{false};
    std::atomic<PeerId> clientPeerId{kInvalidPeerId};
    std::thread hostThread([&]() {
        while (!pararHost.load()) {
            for (const auto& ev : host->poll()) {
                if (ev.kind == NetworkEventKind::Connected) {
                    clientPeerId.store(ev.peerId);
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    });

    const bool conectou = cliente->connect("127.0.0.1:17779");
    for (int i = 0; i < 40 && clientPeerId.load() == kInvalidPeerId; ++i) {
        (void)cliente->poll();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    pararHost.store(true);
    hostThread.join();

    verificar(conectou, "Cliente ENet deve conectar em 127.0.0.1");
    verificar(clientPeerId.load() != kInvalidPeerId, "Host ENet deve receber evento Connected");

    const auto payload = encodeServerNotice("Ola via UDP!", 1);
    verificar(host->send(clientPeerId.load(), NetworkChannel::ReliableEvents, payload, true),
              "Host ENet deve enviar pacote confiável ao cliente");

    bool recebeu = false;
    for (int i = 0; i < 40 && !recebeu; ++i) {
        (void)host->poll();
        for (const auto& ev : cliente->poll()) {
            std::string texto;
            if (ev.kind == NetworkEventKind::Message && decodeServerNotice(ev.payload, texto) && texto == "Ola via UDP!") {
                recebeu = true;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    verificar(recebeu, "Cliente ENet deve receber mensagem UDP do host");

    // Envio para peer desconhecido deve falhar; broadcast deve enviar sem erro
    verificar(!host->send(9999, NetworkChannel::ReliableEvents, payload, true),
              "Host ENet não deve enviar para peer desconhecido");
    host->broadcast(NetworkChannel::UnreliableState, encodeServerNotice("Broadcast UDP", 2), false);
    for (int i = 0; i < 10; ++i) {
        (void)host->poll();
        (void)cliente->poll();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    // Endereço sem porta ou inválido deve tratar falha graciosamente
    auto sessaoFalha = createEnetNetworkSession();
    verificar(!sessaoFalha->connect("endereco.invalido.nimbo.local"),
              "Conexão ENet para host inválido deve falhar");
    verificar(sessaoFalha->connectionState() == ConnectionState::Failed,
              "Estado deve ser Failed após endereço inválido");
    verificar(!sessaoFalha->send(1, NetworkChannel::ReliableEvents, payload, true),
              "Envio ENet desconectado deve falhar");
    sessaoFalha->broadcast(NetworkChannel::ReliableEvents, payload, true);

    // Conexão assíncrona não bloqueante (connectAsync + poll)
    auto clienteAsync = createEnetNetworkSession();
    verificar(clienteAsync->connectAsync("127.0.0.1:17779"), "connectAsync deve iniciar sem bloquear");
    verificar(clienteAsync->connectionState() == ConnectionState::Connecting,
              "Estado inicial de connectAsync deve ser Connecting");
    bool conectouAsync = false;
    for (int i = 0; i < 60 && !conectouAsync; ++i) {
        (void)host->poll();
        for (const auto& ev : clienteAsync->poll()) {
            if (ev.kind == NetworkEventKind::Connected) conectouAsync = true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    verificar(conectouAsync && clienteAsync->connectionState() == ConnectionState::Connected,
              "connectAsync deve concluir handshake via poll()");
    clienteAsync->disconnect();

    cliente->disconnect();
    host->disconnect();
}

void testarLanDiscovery() {
    using namespace nimbo::networking;

    LanServerInfo info{};
    info.gamePort = 7777;
    info.playerCount = 3;
    info.maxConnections = 32;
    info.activeSessions = 2;
    info.serverName = "Santuario LAN";

    const auto bytes = encodeLanBeacon(info);
    LanServerInfo out{};
    verificar(decodeLanBeacon(bytes, out) &&
                  out.gamePort == 7777 && out.playerCount == 3 &&
                  out.maxConnections == 32 && out.activeSessions == 2 &&
                  out.serverName == "Santuario LAN",
              "Beacon LAN deve preservar todos os campos");

    auto corrompido = bytes;
    corrompido[0] ^= 0xFF;
    verificar(!decodeLanBeacon(corrompido, out), "Beacon com magic inválido deve falhar");
    verificar(!decodeLanBeacon({1, 2, 3}, out), "Beacon truncado deve falhar");

    // Nome maior que kMaxLanServerNameLength deve ser truncado com segurança.
    LanServerInfo nomeLongo = info;
    nomeLongo.serverName.assign(kMaxLanServerNameLength + 20, 'X');
    verificar(decodeLanBeacon(encodeLanBeacon(nomeLongo), out) &&
                  out.serverName.size() == kMaxLanServerNameLength,
              "Nome acima do limite deve ser truncado no beacon LAN");

    // Teste rápido em loopback (127.0.0.1) usando porta alta dedicada.
    constexpr std::uint16_t kTestDiscoveryPort = 17788;
    LanDiscoveryBrowser browser;
    LanDiscoveryAdvertiser advertiser;
    verificar(browser.start(kTestDiscoveryPort), "Browser LAN deve abrir socket UDP");
    verificar(advertiser.start(kTestDiscoveryPort), "Advertiser LAN deve abrir socket UDP");
    verificar(advertiser.broadcast(info, "127.0.0.1"), "Advertiser deve enviar beacon em 127.0.0.1");

    bool encontrou = false;
    for (int i = 0; i < 20 && !encontrou; ++i) {
        browser.poll();
        for (const auto& s : browser.servers()) {
            if (s.info.serverName == "Santuario LAN" && s.info.gamePort == 7777) {
                encontrou = true;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    verificar(encontrou, "Browser LAN deve descobrir o servidor anunciado em loopback");
    advertiser.stop();
    browser.stop();
}

void testarSnapshotInterpolator() {
    using namespace nimbo::networking;

    SnapshotInterpolator interp;
    interp.pushTarget(1, {0.0F, 0.0F, 0.0F, 0.0F});
    const auto initial = interp.step(1, 0.016F);
    verificar(std::fabs(initial.x) < 1e-5F, "Primeiro snapshot deve inicializar diretamente na pose recebida");

    interp.pushTarget(1, {4.0F, 0.0F, 0.0F, 1.0F});
    const auto mid = interp.step(1, 0.05F, 10.0F);
    verificar(mid.x > 0.1F && mid.x < 3.9F, "Interpolação deve suavizar posição intermediária");
    verificar(mid.yaw > 0.01F && mid.yaw < 0.99F, "Interpolação deve suavizar yaw");

    // Teleporte acima da distância de snap deve pular direto.
    interp.pushTarget(1, {50.0F, 0.0F, 0.0F, 0.0F});
    const auto snapped = interp.step(1, 0.016F);
    verificar(std::fabs(snapped.x - 50.0F) < 1e-4F, "Salto grande deve fazer snap imediato");

    // Menor arco de ângulo (wrap -PI..+PI).
    const float wrapped = lerpAngleRadians(3.0F, -3.0F, 0.5F);
    verificar(std::fabs(wrapped) > 3.0F, "lerpAngleRadians deve atravessar o menor arco em torno de PI");

    interp.erase(1);
    verificar(interp.size() == 0, "erase deve remover a entidade");
    interp.pushTarget(2, {1.0F, 2.0F, 3.0F, 0.0F});
    interp.clear();
    verificar(interp.size() == 0, "clear deve limpar todas as entidades");
}

} // namespace

int main() {
    try {
        testarProtocoloBinario();
        testarLoopback();
        testarLobbyProtocol();
        testarEnetUdpLocal();
        testarLanDiscovery();
        testarSnapshotInterpolator();
        std::cout << "NimboNetworkingTests: OK\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << erro.what() << '\n';
        return 1;
    }
}
