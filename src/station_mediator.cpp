#include "../include/station_mediator.h"
#include "../include/command_center.h"
#include "../include/i_logger.h"
#include "../include/module_factory.h"
#include <algorithm>
#include <sstream>

namespace {

Module* getValidModule(CommandCenter& center, ILogger* logger, const int index) {
    if (index < 0 || static_cast<size_t>(index) >= center.getModuleCount()) {
        if (logger) {
            logger->log(LogEvent(LogLevel::ERROR, "MEDIATOR",
                                 "Invalid module index (" + std::to_string(index) + ")"));
        }
        return nullptr;
    }
    return center.getModuleAt(static_cast<size_t>(index));
}

bool isEnergyModuleType(const std::string& type) {
    return type == "ReactorModule" || type == "SolarModule";
}

bool isResearchModuleType(const std::string& type) {
    return type == "BiologyLab" || type == "PhysicsLab";
}

}

StationMediator::StationMediator(CommandCenter& center)
    : center_(center), logger_(nullptr) {}

void StationMediator::setLogger(ILogger* logger) {
    logger_ = logger;
    center_.setLogger(logger_);
}

bool StationMediator::requestEnergy(const int requesterModuleId, const int amount) {
    if (amount <= 0) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::WARNING, "MEDIATOR",
                                 "Requested energy amount must be positive"));
        }
        return false;
    }

    Module* requester = center_.findModuleById(requesterModuleId);
    if (!requester) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::ERROR, "MEDIATOR",
                                 "Requester module ID " + std::to_string(requesterModuleId) + " not found"));
        }
        return false;
    }
    if (requester->getState() == ModuleState::Emergency) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::WARNING, "MEDIATOR",
                                 "Emergency module '" + requester->getName() + "' cannot request energy"));
        }
        return false;
    }

    const Module* provider = nullptr;
    for (const auto& mod : center_.getStation()) {
        if (mod.getId() == requesterModuleId || !mod.isActive()) {
            continue;
        }
        if (mod.getType() == "ReactorModule") {
            provider = &mod;
            break;
        }
        if (mod.getType() == "SolarModule" && !provider) {
            provider = &mod;
        }
    }

    if (!provider) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::WARNING, "MEDIATOR",
                                 "No active energy provider for '" + requester->getName() + "'"));
        }
        return false;
    }

    if (!center_.spendEnergy(amount)) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::ERROR, "MEDIATOR",
                                 "Insufficient station energy (needed " + std::to_string(amount) +
                                 ", available " + std::to_string(center_.getEnergy()) + ")"));
        }
        return false;
    }

    if (logger_) {
        logger_->log(LogEvent(LogLevel::INFO, "MEDIATOR",
                              "Energy request granted: '" + requester->getName() + "' received " +
                              std::to_string(amount) + " from '" + provider->getName() + "'"));
    }
    return true;
}

void StationMediator::notifyDamage(const int moduleId, const int amount) {
    if (amount <= 0) {
        return;
    }

    Module* module = center_.findModuleById(moduleId);
    if (!module) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::ERROR, "MEDIATOR",
                                 "Module ID " + std::to_string(moduleId) + " not found for damage handling"));
        }
        return;
    }

    if (logger_) {
        logger_->log(LogEvent(LogLevel::WARNING, "MEDIATOR",
                              "Handling damage for '" + module->getName() + "' (ID: " +
                              std::to_string(moduleId) + "), amount: " + std::to_string(amount)));
    }

    static_cast<void>(*module - Damage{.amount = amount, .type = "Physical"});

    if (module->getState() == ModuleState::Emergency) {
        center_.flushPendingRemovals();
        if (logger_) {
            logger_->log(LogEvent(LogLevel::ALERT, "MEDIATOR",
                                 "Emergency module ID " + std::to_string(moduleId) +
                                 " undocked, redistributing resources"));
        }
        distributeResources();
        return;
    }

    if (module->getHealth() < 50) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::WARNING, "MEDIATOR",
                                 "Critical durability on '" + module->getName() + "' (" +
                                 std::to_string(module->getHealth()) + "/100), redistributing energy"));
        }
        distributeResources();
    }
}

void StationMediator::notifyActivation(const int moduleId, const bool isActive) {
    const Module* module = center_.findModuleById(moduleId);
    if (!module || !logger_) {
        return;
    }

    if (isActive && isEnergyModuleType(module->getType())) {
        logger_->log(LogEvent(LogLevel::INFO, "MEDIATOR",
                              "Power source '" + module->getName() + "' online in grid"));
    }
}

void StationMediator::notifyResearchComplete(const int moduleId) {
    const Module* module = center_.findModuleById(moduleId);
    if (!module) {
        return;
    }

    int score = module->getEfficiency();
    std::string envName = "None";
    if (const auto env = center_.getEnvironment()) {
        envName = env->getName();
        if (const int hazardPenalty = static_cast<int>(env->getDamageModifier()); hazardPenalty > 0) {
            score = std::max(0, score - hazardPenalty);
        }
    }

    if (logger_) {
        logger_->log(LogEvent(LogLevel::INFO, "STATION",
                              "Research completed in " + module->getType() +
                              ", efficiency: " + std::to_string(score) + "% (env: " + envName + ")"));
    }
}

void StationMediator::distributeResources() {
    int activeCount = 0;
    for (const auto& mod : center_.getStation()) {
        if (mod.isActive() && mod.getState() != ModuleState::Emergency) {
            ++activeCount;
        }
    }

    if (activeCount == 0) {
        energyAllocation_.clear();
        return;
    }

    const int sharePercent = 100 / activeCount;
    energyAllocation_.clear();

    const size_t totalModules = center_.getModuleCount();
    for (size_t i = 0; i < totalModules; ++i) {
        Module* mod = center_.getModuleAt(i);
        if (!mod || !mod->isActive() || mod->getState() == ModuleState::Emergency) {
            continue;
        }

        const int baseConsumption = mod->getTypeInfo() ? mod->getTypeInfo()->baseEnergyConsumption : 10;
        int targetConsumption = (baseConsumption * sharePercent + 50) / 100;
        if (sharePercent > 0 && targetConsumption == 0) {
            targetConsumption = 1;
        }

        const int delta = targetConsumption - mod->getEnergyConsumption();
        if (delta > 0) {
            if (!center_.spendEnergy(delta)) {
                continue;
            }
        } else if (delta < 0) {
            center_.restoreEnergy(-delta);
        }

        mod->setEnergyConsumption(targetConsumption);
        energyAllocation_[mod->getId()] = sharePercent;
    }

    if (logger_) {
        logger_->log(LogEvent(LogLevel::INFO, "MEDIATOR",
                              "Energy redistributed across " + std::to_string(activeCount) +
                              " active modules (" + std::to_string(sharePercent) + "% each)"));
    }
}

bool StationMediator::activateModule(const int index) {
    Module* module = getValidModule(center_, logger_, index);
    if (!module) {
        return false;
    }

    if (module->isActive()) {
        return true;
    }

    if (!module->activate()) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::ERROR, "MEDIATOR",
                                 "Cannot activate emergency module '" + module->getName() + "' before repair"));
        }
        return false;
    }

    notifyActivation(module->getId(), true);
    return true;
}

bool StationMediator::deactivateModule(const int index) {
    Module* module = getValidModule(center_, logger_, index);
    if (!module) {
        return false;
    }

    if (module->getState() == ModuleState::Emergency) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::ERROR, "MEDIATOR",
                                 "Module '" + module->getName() + "' is in Emergency state"));
        }
        return false;
    }

    if (!module->isActive()) {
        return true;
    }

    module->deactivate();
    notifyActivation(module->getId(), false);
    return true;
}

bool StationMediator::moveModule(const int fromIndex, const int toIndex) {
    const size_t count = center_.getModuleCount();
    if (fromIndex < 0 || toIndex < 0 ||
        static_cast<size_t>(fromIndex) >= count ||
        static_cast<size_t>(toIndex) >= count) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::ERROR, "MEDIATOR",
                                 "Invalid move indices (" + std::to_string(fromIndex) +
                                 " -> " + std::to_string(toIndex) + ")"));
        }
        return false;
    }

    if (fromIndex == toIndex) {
        return true;
    }

    center_.moveModule(static_cast<size_t>(fromIndex), static_cast<size_t>(toIndex));
    return true;
}

bool StationMediator::repairModule(const int index) {
    Module* module = getValidModule(center_, logger_, index);
    if (!module) {
        return false;
    }

    const int missingHealth = 100 - module->getHealth();
    if (missingHealth <= 0) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::INFO, "MEDIATOR",
                                 "Module '" + module->getName() + "' already at full durability"));
        }
        return false;
    }

    if (!center_.spendEnergy(missingHealth)) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::ERROR, "MEDIATOR",
                                 "Insufficient energy for repair (needed " + std::to_string(missingHealth) + ")"));
        }
        return false;
    }

    module->repair(missingHealth);
    return true;
}

bool StationMediator::distributeEnergy(const int index, const int percent) {
    Module* module = getValidModule(center_, logger_, index);
    if (!module) {
        return false;
    }

    if (percent < 0 || percent > 100) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::ERROR, "MEDIATOR",
                                 "Energy percentage must be within 0..100"));
        }
        return false;
    }

    if (module->getState() == ModuleState::Emergency) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::ERROR, "MEDIATOR",
                                 "Cannot allocate energy to emergency module '" + module->getName() + "'"));
        }
        return false;
    }

    int allocatedByOthers = 0;
    for (const auto& [id, allocatedPercent] : energyAllocation_) {
        if (id != module->getId() && center_.findModuleById(id) != nullptr) {
            allocatedByOthers += allocatedPercent;
        }
    }

    if (allocatedByOthers + percent > 100) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::ERROR, "MEDIATOR",
                                 "Total energy allocation exceeds 100%"));
        }
        return false;
    }

    const int baseConsumption = module->getTypeInfo() ? module->getTypeInfo()->baseEnergyConsumption : 10;
    int targetConsumption = (baseConsumption * percent + 50) / 100;
    if (percent > 0 && targetConsumption == 0) {
        targetConsumption = 1;
    }

    const int delta = targetConsumption - module->getEnergyConsumption();
    if (delta > 0) {
        if (!center_.spendEnergy(delta)) {
            if (logger_) {
                logger_->log(LogEvent(LogLevel::ERROR, "MEDIATOR",
                                     "Insufficient station energy to increase allocation"));
            }
            return false;
        }
    } else if (delta < 0) {
        center_.restoreEnergy(-delta);
    }

    module->setEnergyConsumption(targetConsumption);
    energyAllocation_[module->getId()] = percent;

    if (logger_) {
        logger_->log(LogEvent(LogLevel::INFO, "MEDIATOR",
                              "Allocated " + std::to_string(percent) + "% energy to '" + module->getName() + "'"));
    }
    return true;
}

bool StationMediator::startResearch(const int index) {
    Module* module = getValidModule(center_, logger_, index);
    if (!module) {
        return false;
    }

    if (!isResearchModuleType(module->getType())) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::ERROR, "MEDIATOR",
                                 "Module '" + module->getName() + "' is not a research lab"));
        }
        return false;
    }

    if (module->getState() == ModuleState::Emergency) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::ERROR, "MEDIATOR",
                                 "Emergency lab '" + module->getName() + "' requires repair"));
        }
        return false;
    }

    const int researchCost = std::max(10, module->getEnergyConsumption());

    bool hasEnergyProvider = false;
    for (const auto& mod : center_.getStation()) {
        if (mod.isActive() && isEnergyModuleType(mod.getType())) {
            hasEnergyProvider = true;
            break;
        }
    }

    const bool energyGranted = hasEnergyProvider
                                   ? requestEnergy(module->getId(), researchCost)
                                   : center_.spendEnergy(researchCost);

    if (!energyGranted) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::ERROR, "MEDIATOR",
                                 "Insufficient energy to start research in '" + module->getName() + "'"));
        }
        return false;
    }

    if (!module->isActive()) {
        static_cast<void>(module->activate());
        notifyActivation(module->getId(), true);
    }

    if (logger_) {
        logger_->log(LogEvent(LogLevel::INFO, "MODULE:" + module->getType(),
                              "Research started, efficiency " + std::to_string(module->getEfficiency()) + "%"));
    }

    notifyResearchComplete(module->getId());
    return true;
}

bool StationMediator::buildModule(const std::string& type, const std::string& name) {
    if (name.empty()) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::ERROR, "MEDIATOR", "Module name cannot be empty"));
        }
        return false;
    }

    if (center_.getModuleCount() >= center_.getMaxModules()) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::ERROR, "MEDIATOR",
                                 "Station module limit reached (" + std::to_string(center_.getMaxModules()) + ")"));
        }
        return false;
    }

    auto module = ModuleFactory::createModule(type, name);
    if (!module) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::ERROR, "MEDIATOR",
                                 "Unknown module type '" + type + "'"));
        }
        return false;
    }

    const int buildCost = module->getTypeInfo() ? module->getTypeInfo()->cost : 50;
    if (!center_.spendEnergy(buildCost)) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::ERROR, "MEDIATOR",
                                 "Insufficient energy to build '" + name + "' (needed " + std::to_string(buildCost) + ")"));
        }
        return false;
    }

    center_.addModule(std::move(module));
    return true;
}

bool StationMediator::getStatus(const int index) const {
    if (index == -1) {
        center_.printStatistics("Состояние космической станции");
        return true;
    }

    if (index < 0 || static_cast<size_t>(index) >= center_.getModuleCount()) {
        if (logger_) {
            logger_->log(LogEvent(LogLevel::ERROR, "MEDIATOR",
                                 "Invalid module index (" + std::to_string(index) + ")"));
        }
        return false;
    }

    center_.printModuleStatus(static_cast<size_t>(index));
    return true;
}

bool StationMediator::damageModule(const int index, const int amount) {
    Module* module = getValidModule(center_, logger_, index);
    if (!module) {
        return false;
    }
    notifyDamage(module->getId(), amount);
    return true;
}

bool StationMediator::listModules() const {
    std::ostringstream oss;
    oss << "Modules: ";

    const size_t count = center_.getModuleCount();
    if (count == 0) {
        oss << "none";
    } else {
        for (size_t i = 0; i < count; ++i) {
            if (i > 0) {
                oss << ", ";
            }
            const Module* mod = center_.getModuleAt(i);
            std::string statusToken = "inactive";
            if (mod->getState() == ModuleState::Emergency) {
                statusToken = "emergency";
            } else if (mod->getHealth() < 100) {
                statusToken = "damaged";
            } else if (mod->isActive()) {
                statusToken = "active";
            }
            oss << '[' << i << "] " << mod->getType() << ' ' << statusToken;
        }
    }

    if (logger_) {
        logger_->log(LogEvent(LogLevel::INFO, "STATION", oss.str()));
    }
    return true;
}