#pragma once

#include <string>
#include <memory>

#include "Library/Vid/VidReader.h"

#include "Media/Movie.h"

// MOVIE_3DOLogo  "3dologo"
// MOVIE_NWCLogo  "new world logo"
// MOVIE_JVC      "jvc"
// MOVIE_Intro    "Intro"
// MOVIE_Emerald  "Intro Post"
// MOVIE_Death    "losegame"
// MOVIE_Outro    "end_seq1"

class VideoList;
class FFmpegLogProxy;
class AudioContext;

class MPlayer {
 public:
    /**
     * @param audioContext              Audio context the engine plays sound effects through, or `nullptr` if it plays
     *                                  all audio through OpenAL. Movies are silent with a context.
     */
    explicit MPlayer(AudioContext *audioContext);
    virtual ~MPlayer();

    void Initialize();
    void Unload();

    // TODO(Gerark) Remove this method once we move all the Video to be played in the Fsm
    void PlayFullscreenMovie(std::string_view pMovieName);

    void OpenHouseMovie(std::string_view pMovieName);
    void HouseMovieLoop();

    bool IsMoviePlaying() const;
    bool StopMovie();

    std::unique_ptr<IMovie> loadFullScreenMovie(std::string_view pFilename);

 protected:
    std::unique_ptr<FFmpegLogProxy> logProxy;
    VidReader might_list;
    VidReader magic_list;
    std::string sInHouseMovie;

    Blob LoadMovie(std::string_view video_name);
};

extern std::unique_ptr<MPlayer> pMediaPlayer;
extern PMovie pMovie_Track;
