#include "nimbo/gameplay/fps/MapTriggers.h"

#include <iostream>
#include <stdexcept>

int main() {
    try {
        nimbo::world::MapDefinition mapa;
        mapa.entities.push_back({"centro", "trigger_script", {0, 0, 0}, {}, {{"radius", "4"}, {"event", "chefe"}}});
        mapa.entities.push_back({"repetivel", "trigger_script", {10, 0, 0}, {}, {{"radius", "2"}, {"once", "0"}}});
        nimbo::gameplay::fps::MapTriggers gatilhos;
        if (gatilhos.update(mapa, {20, 0, 20}).size() != 0) throw std::runtime_error("Gatilho distante disparou");
        if (gatilhos.update(mapa, {0, 0, 0}).size() != 1) throw std::runtime_error("Gatilho central não disparou");
        if (!gatilhos.update(mapa, {1, 0, 0}).empty()) throw std::runtime_error("Gatilho repetiu dentro da área");
        if (!gatilhos.update(mapa, {20, 0, 20}).empty()) throw std::runtime_error("Saída do gatilho disparou");
        if (!gatilhos.update(mapa, {0, 0, 0}).empty()) throw std::runtime_error("Gatilho único repetiu após saída");
        if (gatilhos.update(mapa, {10, 0, 0}).size() != 1) throw std::runtime_error("Gatilho repetível não disparou");
        gatilhos.update(mapa, {20, 0, 20});
        if (gatilhos.update(mapa, {10, 0, 0}).size() != 1) throw std::runtime_error("Gatilho repetível não rearmou");
        gatilhos.reset();
        if (gatilhos.update(mapa, {0, 0, 0}).size() != 1) throw std::runtime_error("Reset não rearmou gatilho único");
        std::cout << "NimboMapTriggerTests: OK\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << erro.what() << '\n';
        return 1;
    }
}
