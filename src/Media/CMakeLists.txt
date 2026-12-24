cmake_minimum_required(VERSION 3.27 FATAL_ERROR)

set(MEDIA_SOURCES
        AudioBaseDataSource.cpp
        AudioBufferDataSource.cpp
        FFmpegBlobIoContext.cpp
        FFmpegLogProxy.cpp
        FFmpegLogSource.cpp
        MediaPlayer.cpp)

set(MEDIA_HEADERS
        AudioBaseDataSource.h
        AudioBufferDataSource.h
        AudioDataSource.h
        FFmpegBlobIoContext.h
        FFmpegLogProxy.h
        FFmpegLogSource.h
        MediaPlayer.h
        Movie.h
        VideoDataSource.h)

add_library(media STATIC ${MEDIA_SOURCES} ${MEDIA_HEADERS})
target_link_libraries(media PRIVATE FFmpeg::avformat FFmpeg::avcodec FFmpeg::avutil FFmpeg::swscale FFmpeg::swresample)
target_link_libraries(media PUBLIC media_audio library_audio_interface library_logger library_vid utility application)

target_check_style(media)

add_subdirectory(Audio)

if(OE_BUILD_TESTS)
    set(TEST_MEDIA_SOURCES
            Tests/AudioDataSource_ut.cpp
            Tests/MusicStream_ut.cpp)

    set(TEST_MEDIA_HEADERS
            Tests/Mp3TestData.h)

    add_library(test_media OBJECT ${TEST_MEDIA_SOURCES} ${TEST_MEDIA_HEADERS})
    target_link_libraries(test_media PUBLIC testing_unit media library_audio_null library_binary library_image)

    target_check_style(test_media)

    target_link_libraries(OpenEnroth_GameTest PUBLIC test_media)
endif()
