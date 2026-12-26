cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(LIBRARY_AUDIO_INTERFACE_HEADERS
        AudioAttenuation.h
        AudioBuffer.h
        AudioContext.h
        AudioEnums.h
        AudioSource.h)

add_library(library_audio_interface INTERFACE ${LIBRARY_AUDIO_INTERFACE_HEADERS})
target_check_style(library_audio_interface)
target_link_libraries(library_audio_interface INTERFACE library_geometry library_pcm)
