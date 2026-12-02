#include "../include/module.h"
#include "../include/i_logger.h"
#include "../include/module_factory.h"
#include <algorithm>
#include <sstream>
#include <unordered_map>
#include <utility>

namespace {

std::string moduleStateToToken(const ModuleState state) {
    switch (state) {
        case ModuleState::Active:    return "Active";
        case ModuleState::Inactive:  return "Inactive";
        case ModuleState::Repair:    return "Repair";
        case ModuleState::Emergency: return "Emergency";
    }
    return "Inactive";
}

bool parseModuleState(const std::string& token, ModuleState& outState) {
    if (token == "Active")    { outState = ModuleState::Active;    return true; }
    if (token == "Inactive")  { outState = ModuleState::Inactive;  return true; }
    if (token == "Repair")    { outState = ModuleState::Repair;    return true; }
    if (token == "Emergency") { outState = ModuleState::Emergency; return true; }
    return false;
}

bool parseStrictInt(const std::string& token, int& outValue) {
    try {
        size_t pos = 0;
        const int parsed = std::stoi(token, &pos);
        if (pos != token.size()) {
            return false;
        }
        outValue = parsed;
        return true;
    } catch (...) {
        return false;
    }
}

std::string mapModuleTypeToFactoryKey(const std::string& type) {
    if (type == "SolarModule")   return "solar";
    if (type == "ReactorModule") return "reactor";
    if (type == "BiologyLab")    return "biology";
    if (type == "PhysicsLab")    return "physics";
    if (type == "CrewCabin" || type == "CrewModule")       return "crew";
    if (type == "MedicalCabin" || type == "MedicalModule") return "medical";
    return type;
}

}

int Module::nextId_ = 1;

Module::Module(std::string name, const int efficiency, const ModuleState state,
               std::shared_ptr<const ModuleTypeInfo> typeInfo)
    : id(nextId_++),
      name(std::move(name)),
      efficiency(std::clamp(efficiency, 0, 100)),
      state(state),
      durability_(100),
      energyConsumption_(10),
      capacity_(10),
      typeInfo_(typeInfo ? std::move(typeInfo)
                         : std::make_shared<const ModuleTypeInfo>(ModuleTypeInfo{100, 10, this->efficiency, 50})),
      logger_(nullptr) {
}

Module::Module(const Module& other)
    : id(nextId_++),
      name(other.name),
      efficiency(other.efficiency),
      state(other.state),
      index_(other.index_),
      durability_(other.durability_),
      energyConsumption_(other.energyConsumption_),
      capacity_(other.capacity_),
      typeInfo_(other.typeInfo_),
      logger_(nullptr) {
}

void Module::subscribe(IObserver* observer) {
    if (observer && std::ranges::find(observers_, observer) == observers_.end()) {
        observers_.push_back(observer);
    }
}

void Module::unsubscribe(IObserver* observer) {
    std::erase(observers_, observer);
}

void Module::notify(const ModuleEvent& event) {
    for (const auto observersCopy = observers_; auto* observer : observersCopy) {
        if (observer) {
            observer->onModuleEvent(event);
        }
    }
}

void Module::setLogger(ILogger* logger) {
    logger_ = logger;
}

bool Module::activate() {
    if (state == ModuleState::Emergency || durability_.getValue() == 0) {
        return false;
    }
    state = ModuleState::Active;

    if (logger_) {
        logger_->log(LogEvent(LogLevel::INFO, "MODULE:" + getType(),
                              "Activated (name: " + name + ", ID: " + std::to_string(id) + ")"));
    }

    notify(ModuleEvent{.type = "Activated", .moduleId = id, .damage = 0, .timestamp = std::time(nullptr)});
    return true;
}

void Module::deactivate() {
    if (state != ModuleState::Emergency) {
        const bool wasActive = (state == ModuleState::Active);
        state = ModuleState::Inactive;

        if (wasActive && logger_) {
            logger_->log(LogEvent(LogLevel::INFO, "MODULE:" + getType(),
                                  "Deactivated (name: " + name + ", ID: " + std::to_string(id) + ")"));
        }
    }
}

void Module::setState(const ModuleState newState) {
    state = newState;
}

void Module::moveToIndex(const int index) {
    index_ = index;
}

void Module::repair(const int amount) {
    if (amount <= 0) {
        return;
    }
    durability_.repair(amount);
    if ((state == ModuleState::Emergency || state == ModuleState::Repair) && durability_.getValue() > 0) {
        state = ModuleState::Inactive;
    }

    if (logger_) {
        logger_->log(LogEvent(LogLevel::INFO, "MODULE:" + getType(),
                              "Repaired, durability " + std::to_string(durability_.getValue()) + "/100"));
    }
}

void Module::setEnergyConsumption(const int amount) {
    energyConsumption_.setValue(amount);
}

void Module::transferEnergyTo(Module& target, const int amount) {
    if (amount <= 0 || this == &target) {
        return;
    }
    energyConsumption_.increase(amount);
    target.energyConsumption_.decrease(amount);
    efficiency = std::clamp(efficiency - amount / 2, 0, 100);
    target.efficiency = std::clamp(target.efficiency + amount / 2, 0, 100);

    if (logger_) {
        logger_->log(LogEvent(LogLevel::INFO, "MODULE:" + getType(),
                              "Energy transfer " + std::to_string(amount) + " to '" + target.getName() + "'"));
    }

    notify(ModuleEvent{.type = "EnergyConsumed", .moduleId = id, .damage = amount, .timestamp = std::time(nullptr)});
}

int Module::getId() const {
    return id;
}

const std::string& Module::getName() const {
    return name;
}

int Module::getEfficiency() const {
    return efficiency;
}

int Module::getHealth() const {
    return durability_.getValue();
}

int Module::getEnergyConsumption() const {
    return energyConsumption_.getValue();
}

int Module::getCapacity() const {
    return capacity_.getValue();
}

int Module::getPosition() const {
    return index_;
}

bool Module::isActive() const {
    return state == ModuleState::Active;
}

ModuleState Module::getState() const {
    return state;
}

std::shared_ptr<const ModuleTypeInfo> Module::getTypeInfo() const {
    return typeInfo_;
}

std::string Module::getStateString() const {
    switch (state) {
        case ModuleState::Active:
            return "Включён";
        case ModuleState::Inactive:
            return "Отключён";
        case ModuleState::Repair:
            return "Ремонт";
        case ModuleState::Emergency:
            return "Авария";
        default:
            return "Неизвестно";
    }
}

std::unique_ptr<Module> Module::parse(const std::string& data) {
    const std::string prefix = "Module{";
    if (data.size() <= prefix.size() + 1 ||
        data.compare(0, prefix.size(), prefix) != 0 ||
        data.back() != '}') {
        return nullptr;
    }

    const std::string body = data.substr(prefix.size(), data.size() - prefix.size() - 1);
    std::unordered_map<std::string, std::string> fields;
    std::istringstream iss(body);
    std::string pair;

    while (std::getline(iss, pair, ';')) {
        const size_t eqPos = pair.find('=');
        if (eqPos == std::string::npos || eqPos == 0) {
            return nullptr;
        }
        fields[pair.substr(0, eqPos)] = pair.substr(eqPos + 1);
    }

    if (!fields.count("type") || !fields.count("name") ||
        !fields.count("state") || !fields.count("health") || !fields.count("energy")) {
        return nullptr;
    }

    const std::string& type = fields["type"];
    const std::string& parsedName = fields["name"];
    if (type.empty() || parsedName.empty()) {
        return nullptr;
    }

    ModuleState parsedState = ModuleState::Inactive;
    int parsedHealth = 0;
    int parsedEnergy = 0;

    if (!parseModuleState(fields["state"], parsedState) ||
        !parseStrictInt(fields["health"], parsedHealth) ||
        !parseStrictInt(fields["energy"], parsedEnergy) ||
        parsedHealth < 0 || parsedHealth > 100 || parsedEnergy < 0) {
        return nullptr;
    }

    auto module = ModuleFactory::createModule(type, parsedName);
    if (!module) {
        module = ModuleFactory::createModule(mapModuleTypeToFactoryKey(type), parsedName);
    }
    if (!module) {
        return nullptr;
    }

    const int currentHealth = module->getHealth();
    if (parsedHealth < currentHealth) {
        static_cast<void>(*module - Damage{.amount = currentHealth - parsedHealth, .type = "Parse"});
    } else if (parsedHealth > currentHealth) {
        module->repair(parsedHealth - currentHealth);
    }

    module->setEnergyConsumption(parsedEnergy);
    module->setState(parsedState);
    return module;
}

Module& operator-(Module& module, const Damage& damage) {
    if (damage.amount <= 0 || module.durability_.getValue() == 0) {
        return module;
    }

    module.durability_.decrease(damage.amount);
    const int currentHealth = module.durability_.getValue();

    if (module.logger_) {
        if (currentHealth == 0) {
            module.logger_->log(LogEvent(LogLevel::ALERT, "MODULE:" + module.getType(),
                                         "Module destroyed! Durability 0/100"));
        } else if (currentHealth < 50) {
            module.logger_->log(LogEvent(LogLevel::ALERT, "MODULE:" + module.getType(),
                                         "Critical damage! Durability " + std::to_string(currentHealth) + "/100"));
        } else {
            module.logger_->log(LogEvent(LogLevel::WARNING, "MODULE:" + module.getType(),
                                         "Damaged by " + std::to_string(damage.amount) +
                                         ", durability " + std::to_string(currentHealth) + "/100"));
        }
    }

    module.notify(ModuleEvent{.type = "Damaged", .moduleId = module.id, .damage = damage.amount, .timestamp = std::time(nullptr)});

    if (currentHealth == 0) {
        module.setState(ModuleState::Emergency);
        module.notify(ModuleEvent{.type = "Destroyed", .moduleId = module.id, .damage = damage.amount, .timestamp = std::time(nullptr)});
    }
    return module;
}

Module& operator*(Module& module, const double modifier) {
    if (modifier < 0.0 || module.state == ModuleState::Emergency) {
        return module;
    }

    module.efficiency = std::clamp(static_cast<int>(module.efficiency * modifier), 0, 100);
    const int newEnergy = static_cast<int>(module.energyConsumption_.getValue() * modifier);
    module.energyConsumption_.setValue(newEnergy);

    module.notify(ModuleEvent{.type = "EnergyConsumed", .moduleId = module.id, .damage = newEnergy, .timestamp = std::time(nullptr)});
    return module;
}

std::ostream& operator<<(std::ostream& os, const Module& module) {
    os << "Module{"
       << "id=" << module.getId()
       << ";type=" << module.getType()
       << ";name=" << module.getName()
       << ";state=" << moduleStateToToken(module.getState())
       << ";health=" << module.getHealth()
       << ";energy=" << module.getEnergyConsumption()
       << ";efficiency=" << module.getEfficiency()
       << '}';
    return os;
}