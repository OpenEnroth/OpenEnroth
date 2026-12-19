# MM8 game behaviour tests. They run on the plain GameTest API, start from a new game or from the saves in test/Data, and need no other checkout.
target_sources(OpenEnroth_GameTest PRIVATE
        GameTests_MM8ActorBuffs.cpp
        GameTests_MM8Merchant.cpp
        GameTests_MM8Reputation.cpp
        GameTests_MM8Mistform.cpp
        GameTests_MM8_Seed.cpp
        GameTests_MM8MapLoop.cpp
        LodView.h
        GameTests_MM8_6500.cpp
        GameTests_MM8_Coverage.cpp
        GameTests_MM8_Game.cpp
        GameTests_MM8_Racial9679.cpp
        GameTests_MM8_SaveFixtures.cpp
        GameTests_MM8_Walls9442.cpp
        GameTests_MM8_Walls9480.cpp
        GameTests_MM8_Walls9509.cpp
        GameTests_MM8_Walls9611.cpp
        GameTests_MM8_Walls9625.cpp
        GameTests_MM8_Walls9647.cpp
        GameTests_SpellSweep.cpp)
target_link_libraries(OpenEnroth_GameTest PUBLIC library_json)
