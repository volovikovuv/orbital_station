#include "../include/environment.h"
#include "../include/interaction_strategy.h"
#include "../include/module.h"
#include <utility>

void EarthOrbit::applyEffect(Module& module) {
    (void)module;
}

std::string EarthOrbit::getName() const {
    return "EarthOrbit";
}

double EarthOrbit::getEnergyModifier() const {
    return 1.0;
}

double EarthOrbit::getDamageModifier() const {
    return 0.0;
}

void DeepSpace::applyEffect(Module& module) {
    module * getEnergyModifier();
    module - Damage{.amount = static_cast<int>(getDamageModifier()), .type = "Radiation"};
    if (module.getState() == ModuleState::Emergency) {
        return;
    }

    if (const std::string type = module.getType(); type == "SolarModule") {
        EnergyModuleStrategy().apply(module);
    } else if (type == "CrewCabin" || type == "MedicalCabin") {
        CrewModuleStrategy().apply(module);
    } else if (type == "BiologyLab" || type == "PhysicsLab") {
        ResearchModuleStrategy().apply(module);
    } else if (type == "ReactorModule") {
        ReactorModuleStrategy().apply(module);
    }
}

std::string DeepSpace::getName() const {
    return "DeepSpace";
}

double DeepSpace::getEnergyModifier() const {
    return 1.5;
}

double DeepSpace::getDamageModifier() const {
    return 5.0;
}

void AsteroidField::applyEffect(Module& module) {
    module - Damage{.amount = static_cast<int>(getDamageModifier()), .type = "Physical"};
    if (module.getState() == ModuleState::Emergency) {
        return;
    }

    if (const std::string type = module.getType(); type == "BiologyLab" || type == "PhysicsLab") {
        ResearchModuleStrategy().apply(module);
    } else if (type == "CrewCabin" || type == "MedicalCabin") {
        CrewModuleStrategy().apply(module);
    } else if (type == "SolarModule") {
        EnergyModuleStrategy().apply(module);
    } else if (type == "ReactorModule") {
        ReactorModuleStrategy().apply(module);
    }
}

std::string AsteroidField::getName() const {
    return "AsteroidField";
}

double AsteroidField::getEnergyModifier() const {
    return 1.2;
}

double AsteroidField::getDamageModifier() const {
    return 20.0;
}

EnvironmentProxy::EnvironmentProxy(std::shared_ptr<Environment> realEnvironment)
    : realEnvironment_(std::move(realEnvironment)) {}

void EnvironmentProxy::applyEffect(Module& module) {
    if (!realEnvironment_) {
        return;
    }

    const int moduleId = module.getId();
    const std::string envName = realEnvironment_->getName();

    if (const auto it = effectCache_.find(moduleId); it != effectCache_.end() && it->second == envName) {
        return;
    }

    if (const std::string state = module.getStateString(); state == "Ремонт" || state == "Авария") {
        return;
    }

    if (const std::string type = module.getType();
        (type == "BiologyLab" || type == "PhysicsLab") && realEnvironment_->getDamageModifier() > 0.0) {
        effectCache_[moduleId] = envName;
        return;
    }

    realEnvironment_->applyEffect(module);
    effectCache_[moduleId] = envName;
}

std::string EnvironmentProxy::getName() const {
    return realEnvironment_ ? realEnvironment_->getName() : "None";
}

double EnvironmentProxy::getEnergyModifier() const {
    return realEnvironment_ ? realEnvironment_->getEnergyModifier() : 1.0;
}

double EnvironmentProxy::getDamageModifier() const {
    return realEnvironment_ ? realEnvironment_->getDamageModifier() : 0.0;
}