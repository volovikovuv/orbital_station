cmake_minimum_required(VERSION 3.20)
project(orbital_station LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(orbital_station
        src/main.cpp
        include/module_attributes.h
        include/module.h
        include/module_hierarchy.h
        include/station_iterator.h
        include/station.h
        include/module_factory.h
        include/environment.h
        include/interaction_strategy.h
        include/external_object.h
        include/command_center.h
        src/module_attributes.cpp
        src/module.cpp
        src/module_hierarchy.cpp
        src/station.cpp
        src/module_factory.cpp
        src/station_iterator.cpp
        src/environment.cpp
        src/interaction_strategy.cpp
        src/external_object.cpp
        src/command_center.cpp
        include/station_facade.h
        include/command.h
        include/station_mediator.h
        include/command_handler.h
        src/station_mediator.cpp
        src/command.cpp
        src/station_facade.cpp
        src/command_handler.cpp
        include/i_logger.h
        include/i_log_formatter.h
        include/log_event.h
        include/loggers.h
        include/log_formatters.h
        include/logging_proxy.h
        src/log_event.cpp
        src/loggers.cpp
        src/log_formatters.cpp
        src/logging_proxy.cpp
)

target_include_directories(orbital_station PRIVATE include)

if(MSVC)
    target_compile_options(orbital_station PRIVATE /W4 /utf-8)
else()
    target_compile_options(orbital_station PRIVATE -Wall -Wextra -Wpedantic)
endif()