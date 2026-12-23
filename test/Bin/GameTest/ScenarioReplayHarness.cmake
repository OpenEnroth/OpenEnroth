# The scenario replay of the comparison harness (tools/comparison-harness/README.md), built into OpenEnroth_GameTest.
# Included by test/Bin/GameTest/CMakeLists.txt, which includes every *.cmake file next to it.

set(RECASTNAVIGATION_DIR ${CMAKE_SOURCE_DIR}/thirdparty/recastnavigation)
if(NOT TARGET recastnavigation AND NOT EXISTS ${RECASTNAVIGATION_DIR}/Recast/Include/Recast.h)
    # The walk planner needs Recast/Detour (zlib). A tree without it builds everything else.
    message(STATUS "The scenario replay tests are not built: thirdparty/recastnavigation is missing.")
    return()
endif()

if(NOT TARGET recastnavigation)
    file(GLOB RECASTNAVIGATION_SOURCES
            ${RECASTNAVIGATION_DIR}/Recast/Source/*.cpp
            ${RECASTNAVIGATION_DIR}/Detour/Source/*.cpp)
    add_library(recastnavigation STATIC ${RECASTNAVIGATION_SOURCES})
    target_include_directories(recastnavigation PUBLIC
            ${RECASTNAVIGATION_DIR}/Recast/Include
            ${RECASTNAVIGATION_DIR}/Detour/Include)
    if(MSVC)
        target_compile_options(recastnavigation PRIVATE /w)
    else()
        target_compile_options(recastnavigation PRIVATE -w -Wno-error)
    endif()
    # The planner's filter derives from dtQueryFilter (NavMeshPlanner.cpp).
    target_compile_definitions(recastnavigation PUBLIC DT_VIRTUAL_QUERYFILTER=1)
endif()

# ReplayCore/ holds the scenario parser, the navmesh planner and the rest of the replay with the header they share.
target_sources(OpenEnroth_GameTest PRIVATE
        ArcomageHarness.h
        GameTests_ScenarioReplay.cpp
        ScenarioReplayDev.h
        ScenarioReplayDevVerbs.cpp
        ScenarioReplayDriver.cpp
        ScenarioReplayWalker.cpp
        ReplayCore/NavMeshPlanner.cpp
        ReplayCore/NavMeshPlanner.h
        ReplayCore/ScenarioReplay.h
        ReplayCore/ScenarioReplayPlanning.cpp
        ReplayCore/ScenarioReplaySituation.cpp
        ReplayCore/ScenarioReplayState.cpp
        ReplayCore/ScenarioReplayVerbs.cpp
        ReplayCore/ScenarioReplayView.cpp
        ReplayCore/ScenarioYaml.cpp
        ReplayCore/ScenarioYaml.h)
# ReplayCore/ includes GameTestCommon.h, which sits in this directory.
target_include_directories(OpenEnroth_GameTest PRIVATE ${CMAKE_CURRENT_LIST_DIR} ${CMAKE_CURRENT_LIST_DIR}/ReplayCore)
target_link_libraries(OpenEnroth_GameTest PUBLIC library_json recastnavigation)
