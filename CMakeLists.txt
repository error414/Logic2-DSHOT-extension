cmake_minimum_required(VERSION 3.13)

project(DShotAnalyzer)

add_definitions(-DLOGIC2)

if(MSVC)
    # "needs to have dll-interface": harmless, the analyzer class is only used through the C entry points.
    add_compile_options(/wd4251)
endif()

# enable generation of compile_commands.json, helpful for IDEs to locate include files.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# custom CMake Modules are located in the cmake directory.
set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} ${CMAKE_CURRENT_SOURCE_DIR}/cmake)

include(ExternalAnalyzerSDK)

set(SOURCES
    src/DShotProtocol.h
    src/DShotAnalyzer.cpp
    src/DShotAnalyzer.h
    src/DShotAnalyzerResults.cpp
    src/DShotAnalyzerResults.h
    src/DShotAnalyzerSettings.cpp
    src/DShotAnalyzerSettings.h
    src/DShotSimulationDataGenerator.cpp
    src/DShotSimulationDataGenerator.h
)

add_analyzer_plugin(${PROJECT_NAME} SOURCES ${SOURCES})
