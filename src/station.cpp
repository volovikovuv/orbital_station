#include "../include/station.h"
#include "../include/i_logger.h"
#include <algorithm>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <utility>

namespace {

bool parseStrictSize(const std::string& token, size_t& outValue) {
    if (token.empty() || token.front() == '-') {
        return false;
    }
    try {
        size_t pos = 0;
        const unsigned long long parsed = std::stoull(token, &pos);
        if (pos != token.size()) {
            return false;
        }
        outValue = static_cast<size_t>(parsed);
        return true;
    } catch (...) {
        return false;
    }
}

}

void Station::syncPositions() {
    for (size_t i = 0; i < modules_.size(); ++i) {
        modules_[i]->moveToIndex(static_cast<int>(i));
    }
}

Station::Station(const size_t maxModules) : maxModules_(maxModules), logger_(nullptr) {
    if (maxModules == 0) {
        throw std::invalid_argument("Ошибка: максимальное количество модулей должно быть больше нуля.");
    }
}

Station::Station(const Station& other) : maxModules_(other.maxModules_), logger_(nullptr) {
    modules_.reserve(other.modules_.size());
    for (const auto& module : other.modules_) {
        modules_.push_back(module->clone());
    }
    syncPositions();
}

Station& Station::operator=(const Station& other) {
    if (this != &other) {
        Station temp(other);
        std::swap(modules_, temp.modules_);
        std::swap(maxModules_, temp.maxModules_);
        setLogger(logger_);
    }
    return *this;
}

Station::Station(Station&& other) noexcept
    : modules_(std::move(other.modules_)),
      maxModules_(other.maxModules_),
      logger_(other.logger_) {
    other.maxModules_ = 0;
    other.logger_ = nullptr;
}

Station& Station::operator=(Station&& other) noexcept {
    if (this != &other) {
        modules_ = std::move(other.modules_);
        maxModules_ = other.maxModules_;
        logger_ = other.logger_;
        other.maxModules_ = 0;
        other.logger_ = nullptr;
    }
    return *this;
}

void Station::setLogger(ILogger* logger) {
    logger_ = logger;
    for (auto& module : modules_) {
        if (module) {
            module->setLogger(logger_);
        }
    }
}

void Station::addModule(std::unique_ptr<Module> module) {
    if (!module) {
        throw std::invalid_argument("Ошибка: передан пустой модуль.");
    }

    if (modules_.size() >= maxModules_) {
        throw std::length_error("Ошибка: превышен лимит модулей на станции.");
    }

    const std::string moduleType = module->getType();
    const std::string moduleName = module->getName();
    module->setLogger(logger_);

    modules_.push_back(std::move(module));
    syncPositions();

    if (logger_) {
        logger_->log(LogEvent(LogLevel::INFO, "STATION",
                              "New module " + moduleType + " '" + moduleName +
                              "' added at index " + std::to_string(modules_.size() - 1)));
    }
}

Module* Station::findById(const int id) {
    const auto iter = std::ranges::find_if(modules_,
        [id](const std::unique_ptr<Module>& module) {
            return module->getId() == id;
        });

    return (iter != modules_.end()) ? iter->get() : nullptr;
}

const Module* Station::findById(const int id) const {
    const auto iter = std::ranges::find_if(modules_,
        [id](const std::unique_ptr<Module>& module) {
            return module->getId() == id;
        });

    return (iter != modules_.end()) ? iter->get() : nullptr;
}

Module* Station::getModuleAt(const size_t index) const {
    if (index >= modules_.size()) {
        return nullptr;
    }
    return modules_[index].get();
}

size_t Station::getModuleCount() const {
    return modules_.size();
}

size_t Station::getMaxModules() const {
    return maxModules_;
}

void Station::removeById(const int id) {
    const auto iter = std::ranges::find_if(modules_,
        [id](const std::unique_ptr<Module>& module) {
            return module->getId() == id;
        });

    if (iter != modules_.end()) {
        modules_.erase(iter);
        syncPositions();
    }
}

void Station::removeByIndex(const size_t index) {
    if (index >= modules_.size()) {
        throw std::out_of_range("Ошибка: индекс выходит за границы вектора модулей.");
    }

    modules_.erase(modules_.begin() + static_cast<std::ptrdiff_t>(index));
    syncPositions();
}

void Station::moveModule(const size_t fromIndex, const size_t toIndex) {
    if (fromIndex >= modules_.size() || toIndex >= modules_.size()) {
        throw std::out_of_range("Ошибка: индекс выходит за границы вектора.");
    }

    if (fromIndex == toIndex) {
        return;
    }

    auto moduleToMove = std::move(modules_[fromIndex]);
    const std::string movedType = moduleToMove->getType();

    modules_.erase(modules_.begin() + static_cast<std::ptrdiff_t>(fromIndex));
    modules_.insert(modules_.begin() + static_cast<std::ptrdiff_t>(toIndex), std::move(moduleToMove));
    syncPositions();

    if (logger_) {
        logger_->log(LogEvent(LogLevel::INFO, "MODULE:" + movedType,
                              "Moved from index " + std::to_string(fromIndex) +
                              " to index " + std::to_string(toIndex)));
    }
}

void Station::sortByEfficiency() {
    std::ranges::sort(modules_.begin(), modules_.end(),
        [](const std::unique_ptr<Module>& a, const std::unique_ptr<Module>& b) {
            return a->getEfficiency() > b->getEfficiency();
        });
    syncPositions();
}

bool Station::parse(const std::string& data) {
    const std::string prefix = "Station{";
    if (data.size() <= prefix.size() + 1 ||
        data.compare(0, prefix.size(), prefix) != 0 ||
        data.back() != '}') {
        return false;
    }

    const std::string body = data.substr(prefix.size(), data.size() - prefix.size() - 1);
    const std::string modulesTag = ";modules=[";
    const size_t modulesPos = body.find(modulesTag);
    if (modulesPos == std::string::npos || body.back() != ']') {
        return false;
    }

    const std::string headerPart = body.substr(0, modulesPos);
    const std::string modulesPart = body.substr(
        modulesPos + modulesTag.size(),
        body.size() - (modulesPos + modulesTag.size()) - 1
    );

    std::unordered_map<std::string, std::string> fields;
    std::istringstream iss(headerPart);
    std::string pair;

    while (std::getline(iss, pair, ';')) {
        const size_t eqPos = pair.find('=');
        if (eqPos == std::string::npos || eqPos == 0) {
            return false;
        }
        fields[pair.substr(0, eqPos)] = pair.substr(eqPos + 1);
    }

    if (!fields.count("maxModules") || !fields.count("count")) {
        return false;
    }

    size_t parsedMax = 0;
    size_t parsedCount = 0;
    if (!parseStrictSize(fields["maxModules"], parsedMax) ||
        !parseStrictSize(fields["count"], parsedCount) ||
        parsedMax == 0 || parsedCount > parsedMax) {
        return false;
    }

    std::vector<std::unique_ptr<Module>> parsedModules;
    if (!modulesPart.empty()) {
        if (modulesPart.front() == '|' || modulesPart.back() == '|') {
            return false;
        }

        std::istringstream modStream(modulesPart);
        std::string modToken;
        while (std::getline(modStream, modToken, '|')) {
            auto mod = Module::parse(modToken);
            if (!mod) {
                return false;
            }
            parsedModules.push_back(std::move(mod));
        }
    }

    if (parsedModules.size() != parsedCount) {
        return false;
    }

    maxModules_ = parsedMax;
    modules_ = std::move(parsedModules);
    setLogger(logger_);
    syncPositions();
    return true;
}

StationIterator Station::begin() {
    return {modules_.begin(), modules_.end()};
}

StationIterator Station::end() {
    return {modules_.end(), modules_.end()};
}

ConstStationIterator Station::begin() const {
    return {modules_.begin(), modules_.end()};
}

ConstStationIterator Station::end() const {
    return {modules_.end(), modules_.end()};
}

StationIterator Station::getIterator() {
    return begin();
}

std::ostream& operator<<(std::ostream& os, const Station& station) {
    os << "Station{"
       << "maxModules=" << station.getMaxModules()
       << ";count=" << station.getModuleCount()
       << ";modules=[";

    const size_t count = station.getModuleCount();
    for (size_t i = 0; i < count; ++i) {
        if (i > 0) {
            os << '|';
        }
        if (const Module* mod = station.getModuleAt(i)) {
            os << *mod;
        }
    }

    os << "]}";
    return os;
}