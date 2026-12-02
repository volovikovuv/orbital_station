#include "../include/station_facade.h"
#include "../include/log_formatters.h"
#include "../include/loggers.h"
#include <iostream>
#include <sstream>
#include <utility>

namespace {

std::string trimWhitespace(const std::string& input) {
    const size_t first = input.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return "";
    }
    const size_t last = input.find_last_not_of(" \t\r\n");
    return input.substr(first, last - first + 1);
}

bool isLoggerConfigCommand(const std::string& trimmedCmd) {
    std::istringstream iss(trimmedCmd);
    std::string keyword;
    if (!(iss >> keyword)) {
        return false;
    }
    return keyword == "set_logger" || keyword == "set_format";
}

}

void StationFacade::initHandlerChain() {
    handlerChain_ = std::make_unique<ActivateHandler>(*this);
    Handler* current = handlerChain_.get();

    current = current->setNext(std::make_unique<DeactivateHandler>(*this));
    current = current->setNext(std::make_unique<MoveHandler>(*this));
    current = current->setNext(std::make_unique<RepairHandler>(*this));
    current = current->setNext(std::make_unique<EnergyHandler>(*this));
    current = current->setNext(std::make_unique<ResearchHandler>(*this));
    current = current->setNext(std::make_unique<BuildHandler>(*this));
    current = current->setNext(std::make_unique<StatusHandler>(*this));
    current = current->setNext(std::make_unique<SetLoggerHandler>(*this));
    current = current->setNext(std::make_unique<SetFormatHandler>(*this));
    current = current->setNext(std::make_unique<DamageHandler>(*this));
    current = current->setNext(std::make_unique<ListModulesHandler>(*this));
    current = current->setNext(std::make_unique<HelpHandler>(*this));
    current->setNext(std::make_unique<ExitHandler>(*this));
}

StationFacade::StationFacade(StationMediator& mediator)
    : mediator_(mediator),
      logger_(std::make_unique<LoggingProxy>(
          std::make_unique<ConsoleLogger>(),
          std::make_unique<TextFormatter>())) {
    mediator_.setLogger(logger_.get());
    initHandlerChain();
}

StationFacade::~StationFacade() {
    mediator_.setLogger(nullptr);
}

bool StationFacade::activateModule(const int index) {
    return mediator_.activateModule(index);
}

bool StationFacade::deactivateModule(const int index) {
    return mediator_.deactivateModule(index);
}

bool StationFacade::moveModule(const int fromIndex, const int toIndex) {
    return mediator_.moveModule(fromIndex, toIndex);
}

bool StationFacade::repairModule(const int index) {
    return mediator_.repairModule(index);
}

bool StationFacade::distributeEnergy(const int index, const int percent) {
    return mediator_.distributeEnergy(index, percent);
}

bool StationFacade::startResearch(const int index) {
    return mediator_.startResearch(index);
}

bool StationFacade::buildModule(const std::string& type, const std::string& name) {
    return mediator_.buildModule(type, name);
}

bool StationFacade::getStatus(const int index) const {
    return mediator_.getStatus(index);
}

bool StationFacade::setLogger(const std::string& type) {
    if (!logger_ || !logger_->setLoggerFromString(type)) {
        std::cerr << "Ошибка: не удалось установить логгер '" << type << "'.\n";
        return false;
    }
    return true;
}

bool StationFacade::setFormat(const std::string& type) {
    if (!logger_ || !logger_->setFormatterFromString(type)) {
        std::cerr << "Ошибка: неизвестный формат логов '" << type << "'.\n";
        return false;
    }
    return true;
}

bool StationFacade::damageModule(const int index, const int amount) {
    return mediator_.damageModule(index, amount);
}

bool StationFacade::listModules() const {
    return mediator_.listModules();
}

void StationFacade::executeCommand(std::unique_ptr<Command> cmd) {
    if (cmd) {
        cmd->execute();
    }
}

bool StationFacade::processInput(const std::string& input) {
    const std::string trimmed = trimWhitespace(input);
    if (trimmed.empty()) {
        return false;
    }

    if (logger_ && !isLoggerConfigCommand(trimmed)) {
        logger_->log(LogEvent(LogLevel::INFO, "USER", trimmed));
    }

    if (handlerChain_ && handlerChain_->handle(trimmed)) {
        return true;
    }

    if (logger_) {
        logger_->log(LogEvent(LogLevel::ERROR, "USER",
                              "Unknown command '" + trimmed + "'. Type 'help' for available commands."));
    }
    return false;
}

void StationFacade::requestExit() {
    exitRequested_ = true;
}

bool StationFacade::isExitRequested() const {
    return exitRequested_;
}