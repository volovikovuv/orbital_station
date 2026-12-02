#include <cassert>
#include <exception>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include "../include/command_center.h"
#include "../include/environment.h"
#include "../include/external_object.h"
#include "../include/module_factory.h"
#include "../include/station_facade.h"
#include "../include/station_mediator.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace {

void exec(StationFacade& facade, const std::string& cmd) {
    std::cout << "\n> " << cmd << std::endl;
    static_cast<void>(facade.processInput(cmd));
}

void runLegacyScenarios() {
    std::cout << "\n=== ПОВТОР СЦЕНАРИЕВ ЛР1-2 ===\n";

    CommandCenter center(5, 500, 300, 10);
    StandardModuleFactory stdFactory;
    AdvancedModuleFactory advFactory;

    center.addModule(stdFactory.createResidentialModule("Жилой отсек Альфа", 80));
    center.addModule(stdFactory.createEnergyModule("Солнечная панель 1", 90));
    center.addModule(advFactory.createResearchModule("Физическая лаборатория", 100));

    for (size_t i = 0; i < center.getModuleCount(); ++i) {
        if (auto* mod = center.getModuleAt(i)) {
            static_cast<void>(mod->activate());
        }
    }

    center.setEnvironment(std::make_shared<EarthOrbit>());
    center.applyEnvironmentEffects();

    center.setEnvironment(std::make_shared<DeepSpace>());
    center.applyEnvironmentEffects();
    center.applyEnvironmentEffects();

    SolarStorm storm(25);
    center.interactWith(storm, 0);

    CargoContainer cargo(120);
    center.interactWith(cargo, 0);

    SpaceAnomaly anomaly(2);
    center.interactWith(anomaly, 1);

    center.printStatistics("Итог сценариев ЛР1-2");
}

void runStationScenarios() {
    std::cout << "\n=== СЦЕНАРИИ УПРАВЛЕНИЯ СТАНЦИЕЙ (ЛР3) ===\n";

    CommandCenter center(4, 500, 100, 10);
    center.setEnvironment(std::make_shared<EarthOrbit>());
    StationMediator mediator(center);
    StationFacade facade(mediator);

    exec(facade, "build solar \"Солнечная панель\"");
    exec(facade, "build crew \"Жилой отсек А\"");
    exec(facade, "activate 0");
    exec(facade, "activate 1");
    exec(facade, "status");
}

void runLoggingScenarios() {
    std::cout << "\n=== ДЕМОНСТРАЦИОННЫЕ СЦЕНАРИИ ЛОГИРОВАНИЯ (ЛР4) ===\n";

    CommandCenter center(6, 500, 300, 10);
    center.setEnvironment(std::make_shared<EarthOrbit>());
    StationMediator mediator(center);
    StationFacade facade(mediator);

    std::cout << "\n--- Сценарий 1: Консоль + текстовый формат ---";
    exec(facade, "set_logger console");
    exec(facade, "set_format text");
    exec(facade, "build solar");
    exec(facade, "activate 0");

    std::cout << "\n--- Сценарий 2: Файл logs.json + формат JSON ---";
    exec(facade, "build reactor");
    exec(facade, "build biology");
    exec(facade, "set_logger file logs.json");
    exec(facade, "set_format json");
    exec(facade, "research 2");

    std::cout << "\n--- Сценарий 3: Авария и отключение логирования ---";
    exec(facade, "set_logger console");
    exec(facade, "set_format text");
    exec(facade, "damage 1");
    exec(facade, "set_logger null");
    exec(facade, "repair 1");
    exec(facade, "set_logger console");
    exec(facade, "status");

    std::cout << "\n--- Сценарий 4: Переключение форматов на лету ---";
    exec(facade, "set_format csv");
    exec(facade, "list_modules");
    exec(facade, "set_format text");
    exec(facade, "list_modules");
}

void runSerializationAndValueSemanticsChecks() {
    std::cout << "\n=== ПРОВЕРКА SERIALIZATION (operator<< / parse) И СЕМАНТИКИ C++ ===\n";

    CommandCenter originalCenter(4, 420, 250, 12);
    originalCenter.addModule(ModuleFactory::createModule("solar", "Solar-Main"));
    originalCenter.getModuleAt(0)->activate();

    std::ostringstream modOut;
    modOut << *originalCenter.getModuleAt(0);
    auto parsedModule = Module::parse(modOut.str());
    assert(parsedModule != nullptr);
    assert(parsedModule->getName() == "Solar-Main");
    assert(parsedModule->isActive());

    std::ostringstream stationOut;
    stationOut << originalCenter.getStation();
    Station parsedStation(1);
    assert(parsedStation.parse(stationOut.str()));
    assert(parsedStation.getModuleCount() == 1);

    std::ostringstream centerOut;
    centerOut << originalCenter;
    CommandCenter parsedCenter(1);
    assert(parsedCenter.parse(centerOut.str()));
    assert(parsedCenter.getEnergy() == 420);
    assert(parsedCenter.getModuleCount() == 1);
    assert(!parsedCenter.parse("Invalid{broken_data}"));

    std::cout << "Сериализованный CommandCenter:\n  " << centerOut.str() << "\n";

    CommandCenter valueCopy(2);
    valueCopy = originalCenter;

    CommandCenter& aliasRef = originalCenter;

    valueCopy.spendEnergy(100);
    valueCopy.getModuleAt(0)->deactivate();

    assert(valueCopy.getEnergy() == 320);
    assert(originalCenter.getEnergy() == 420);
    assert(originalCenter.getModuleAt(0)->isActive());

    aliasRef.spendEnergy(20);
    assert(originalCenter.getEnergy() == 400);

    std::cout << "Проверка parse() и независимости присваивания объектов C++ успешно пройдена.\n";
}

void runInteractiveLoop() {
    std::cout << "\n=== ИНТЕРАКТИВНЫЙ РЕЖИМ ===\n"
              << "Введите команду (help - справка, exit - выход):" << std::endl;

    CommandCenter center(8, 500, 300, 10);
    center.setEnvironment(std::make_shared<EarthOrbit>());
    StationMediator mediator(center);
    StationFacade facade(mediator);

    std::string input;
    while (!facade.isExitRequested()) {
        std::cout << "> " << std::flush;
        if (!std::getline(std::cin, input)) {
            break;
        }
        static_cast<void>(facade.processInput(input));
    }
}

}

int main() {
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);

    try {
        runLegacyScenarios();
        runStationScenarios();
        runLoggingScenarios();
        runSerializationAndValueSemanticsChecks();
        runInteractiveLoop();
    } catch (const std::exception& e) {
        std::cerr << "\nКритическая ошибка: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}