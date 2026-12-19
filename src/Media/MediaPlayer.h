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
class GraphicsImage;

class MPlayer {
 public:
    MPlayer();
    virtual ~MPlayer();

    void Initialize();
    void Unload();

    // TODO(Gerark) Remove this method once we move all the Video to be played in the Fsm
    void PlayFullscreenMovie(std::string_view pMovieName);

    void OpenHouseMovie(std::string_view pMovieName);

    /**
     * Decodes the house movie's next frame, restarting the movie when it ends.
     */
    void HouseMovieLoop();

    /**
     * @return                          Last decoded frame of the house movie, or null when no house movie plays.
     */
    [[nodiscard]] GraphicsImage *houseMovieFrame() const;

    /**
     * @return                          A still of the house movie shrunk and blurred, to fill the room around it when
     *                                  scaled up, or null when no house movie plays. It's made from the frame decoded
     *                                  last at the first call after `OpenHouseMovie()`, and kept while that movie
     *                                  plays.
     */
    [[nodiscard]] GraphicsImage *houseMovieBackdrop();

    bool IsMoviePlaying() const;
    bool StopMovie();

    std::unique_ptr<IMovie> loadFullScreenMovie(std::string_view pFilename);

 protected:
    std::unique_ptr<FFmpegLogProxy> logProxy;
    VidReader might_list;
    VidReader magic_list;
    std::string sInHouseMovie;
    Blob _houseMovieBuffer;
    std::unique_ptr<GraphicsImage> _houseMovieFrame;
    std::unique_ptr<GraphicsImage> _houseMovieBackdrop;

    Blob LoadMovie(std::string_view video_name);
};

extern MPlayer *pMediaPlayer;
extern PMovie pMovie_Track;
