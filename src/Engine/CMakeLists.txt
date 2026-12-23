cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(ENGINE_SOURCES
        AssetsManager.cpp
        AttackList.cpp
        Benchmark/JsonQuote.cpp
        Benchmark/MapView.cpp
        Benchmark/RunRecord.cpp
        Benchmark/Sha256.cpp
        Benchmark/StoryLadder.cpp
        Conditions.cpp
        Engine.cpp
        EngineGlobals.cpp
        EngineIocContainer.cpp
        GameType.cpp
        GpuHints.cpp
        Interaction.cpp
        Localization.cpp
        MapEnums.cpp
        Party.cpp
        PartyEnums.cpp
        PartyMM8Roster.cpp
        PartyStep.cpp
        PartyPlacement.cpp
        PriceCalculator.cpp
        SaveLoad.cpp
        SpellFxRenderer.cpp
        Timer.cpp
        mm7_data.cpp
        mm7text_ru.cpp
        stru314.cpp
        Seasons.cpp)

set(ENGINE_HEADERS
        ArenaEnumFunctions.h
        ArenaEnums.h
        AssetsManager.h
        AttackList.h
        Benchmark/JsonQuote.h
        Benchmark/MapView.h
        Benchmark/RunRecord.h
        Benchmark/Sha256.h
        Benchmark/StoryLadder.h
        Conditions.h
        Engine.h
        EngineCallObserver.h
        EngineEnums.h
        EngineGlobals.h
        EngineIocContainer.h
        GameType.h
        HitMap.h
        Interaction.h
        Localization.h
        LocalizationEnums.h
        LocationInfo.h
        MapEnumFunctions.h
        MapEnums.h
        Party.h
        PartyEnums.h
        PartyMM8Roster.h
        PartySlots.h
        PartyStep.h
        PartyPlacement.h
        Pid.h
        PriceCalculator.h
        SaveLoad.h
        SpawnPoint.h
        SpellFxRenderer.h
        Timer.h
        mm7_data.h
        mm7text_ru.h
        stru314.h
        Seasons.h)

add_library(engine STATIC ${ENGINE_SOURCES} ${ENGINE_HEADERS})
target_check_style(engine)

target_link_libraries(engine
        PUBLIC
        engine_data
        engine_graphics
        engine_graphics_renderer
        engine_objects
        engine_serialization
        engine_spells
        engine_tables
        engine_turn_engine
        engine_events
        engine_random
        engine_resources
        core_time
        library_compression
        library_logger
        library_serialization
        library_color
        library_lod_formats
        library_buildinfo
        library_json
        library_filesystem_embedded
        library_filesystem_merging
        library_filesystem_masking
        library_filesystem_native
        library_filesystem_lowercase
        library_filesystem_proxy
        resources
        utility)

target_compile_definitions(engine PRIVATE
        PROJECT_VERSION="${PROJECT_VERSION}"
        OE_BUILD_COMPILER="${CMAKE_CXX_COMPILER_ID}"
        OE_BUILD_PLATFORM="${OE_BUILD_PLATFORM}"
        OE_BUILD_ARCHITECTURE="${OE_BUILD_ARCHITECTURE}")

if(OE_BUILD_TESTS)
    set(TEST_ENGINE_SOURCES
            Benchmark/Tests/GameDataManifest_ut.cpp
            Benchmark/Tests/JsonQuote_ut.cpp
            Benchmark/Tests/MapView_ut.cpp
            Benchmark/Tests/Sha256_ut.cpp
            Benchmark/Tests/StoryLadder_ut.cpp
            Tests/GameType_ut.cpp
            Tests/ItemIdIdentityCheckAllowlist_ut.cpp
            Tests/MapInfo_ut.cpp
            Tests/Mm7TextRu_ut.cpp
            Tests/Party_ut.cpp
            Tests/Seasons_ut.cpp)

    add_library(test_engine OBJECT ${TEST_ENGINE_SOURCES})
    target_link_libraries(test_engine PUBLIC testing_unit engine)

    # Lets ItemIdIdentityCheckAllowlist_ut.cpp (a source-scanning test) find repo files
    # by path without a --test-path-style CLI flag, mirroring OpenEnroth_GameTest's own
    # MM8_REPO_ROOT_DIR.
    target_compile_definitions(test_engine PRIVATE MM8_REPO_ROOT_DIR="${PROJECT_SOURCE_DIR}")

    target_check_style(test_engine)

    target_link_libraries(OpenEnroth_UnitTest PUBLIC test_engine)
endif()

add_subdirectory(Data)
add_subdirectory(Components)
add_subdirectory(Evt)
add_subdirectory(Graphics)
add_subdirectory(Objects)
add_subdirectory(Random)
add_subdirectory(Resources)
add_subdirectory(Snapshots)
add_subdirectory(Spells)
add_subdirectory(Tables)
add_subdirectory(TurnEngine)
