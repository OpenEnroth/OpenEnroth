cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(MEDIA_AUDIO_SOURCES
        AudioPlayer.cpp
        AudioSamplePool.cpp
        MusicStream.cpp
        SoundList.cpp)

set(MEDIA_AUDIO_HEADERS
        AudioPlayer.h
        AudioSamplePool.h
        MusicStream.h
        SoundInfo.h
        SoundList.h)

add_library(media_audio STATIC ${MEDIA_AUDIO_SOURCES} ${MEDIA_AUDIO_HEADERS})
target_check_style(media_audio)
target_link_libraries(media_audio
        PUBLIC
        utility
        library_audio_interface
        library_snd
        application)
