#pragma once

#include <array>
#include <memory>
#include <string>
#include <map>
#include <tuple>
#include <vector>

#include <glad/gl.h> // NOLINT: this is not a C system include.
#include <glm/glm.hpp>

#include "Engine/Graphics/FrameLimiter.h"
#include "BaseRenderer.h"

#include "Library/Color/Colorf.h"
#include "Library/Geometry/Vec.h"

#include "OpenGLVertexBuffer.h"
#include "OpenGLShader.h"
#include "OpenGLShaderParams.h"

#include "Utility/Ptr.h"

class PlatformOpenGLContext;

class OpenGLRenderer : public BaseRenderer {
 public:
    OpenGLRenderer(
        std::shared_ptr<GameConfig> config,
        DecalBuilder *decal_builder,
        SpellFxRenderer *spellfx,
        Vis *vis
    );
    virtual ~OpenGLRenderer();

    virtual void Initialize() override;

    virtual RgbaImage ReadScreenPixels() override;
    virtual void ClearTarget() override;
    virtual void Present() override;

    virtual void BeginLines2D() override;
    virtual void EndLines2D() override;
    virtual void RasterLine2D(Pointi a, Pointi b, Color acolor, Color bcolor) override;

    virtual void BeginScene3D() override;

    virtual void DrawProjectile(float srcX, float srcY, float a3, float a4,
                                float dstX, float dstY, float a7, float a8,
                                Ptr<GraphicsImage> texture) override;

    virtual TextureRenderId CreateTexture(RgbaImageView image) override;
    virtual void DeleteTexture(TextureRenderId id) override;

    virtual void BeginScene2D() override;
    virtual void ScreenFade(Color color, float t) override;

    virtual void SetUIClipRect(const Recti &rect) override;
    virtual void ResetUIClipRect() override;
    virtual Recti uiClipRect() const override;

    virtual void DrawQuad2D(Ptr<GraphicsImage> texture, const Recti &srcRect, const Recti &dstRect, Color color, Pointi pixelOffset) override;
    virtual void DrawQuad2DScaled(Ptr<GraphicsImage> texture, const Recti &srcRect, Pointi position, Pointi pixelOffset) override;
    virtual void DrawImage(Ptr<GraphicsImage>, const Recti &rect, int paletteid = 0, Color colourmask = colorTable.White) override;
    virtual void DrawPainting(Ptr<GraphicsImage> image, const Recti &pixelRect, const Recti &sourceRect) override;
    virtual void blurRect(const Recti &rect) override;

    virtual void BlendTextures(int a2, int a3, Ptr<GraphicsImage> a4, Ptr<GraphicsImage> a5, int t,
                               int start_opacity, int end_opacity) override;

    virtual void BeginTextNew(Ptr<GraphicsImage> texture) override;
    virtual void EndTextNew() override;
    virtual void DrawTextNew(const Recti &srcRect, const Recti &dstRect, const TextColors &colors, Pointi pixelOffset) override;
    virtual void DrawTextScaled(const Recti &srcRect, Pointi position, const TextColors &colors, Pointi pixelOffset) override;

    virtual void DrawOutdoorBuildings() override;

    virtual void DrawOutdoorSky() override;
    virtual void DrawOutdoorTerrain() override;

    virtual RgbaImage MakeViewportScreenshot(int width, int height, const UiTransform &transform) override;
    virtual RgbaImage MakeFullScreenshot() override;

    virtual void BeginDecals() override;
    virtual void EndDecals() override;
    virtual void DrawDecal(Decal *pDecal, float z_bias) override;

    virtual void DrawIndoorFaces() override;

    virtual void ReleaseTerrain() override;
    virtual void ReleaseBSP() override;

    virtual void DrawTwodVerts() override;
    void DrawBillboards();

    virtual bool Reinitialize(bool firstInit) override;
    virtual bool ReloadShaders() override;

    virtual void flush2D() override;
    virtual void swapBuffers() override;

    virtual void beginOverlays() override;
    virtual void endOverlays() override;

 protected:
    virtual void DoRenderBillboards_D3D() override;

    void DrawIndoorSky(int uFaceID);
    void DrawOutdoorSkyPolygon(int numVertices, Ptr<GraphicsImage> texture, int dimmingLevel);
    void DrawIndoorSkyPolygon(int uNumVertices, Ptr<GraphicsImage> texture, int dimmingLevel);
    void DrawForcePerVerts();

    void SetFogParametersGL();

    void ensurePaletteTexture();

    void _initImGui();
    void _shutdownImGui();

    FrameLimiter _frameLimiter;

    // these are the view and projection matrices for submission to shaders
    glm::mat4 projmat = glm::mat4x4(1);
    glm::mat4 viewmat = glm::mat4x4(1);
    void _set_3d_projection_matrix();
    void _set_3d_modelview_matrix();
    void _set_ortho_projection(bool gameviewport = false);
    void clearFrame();

    /**
     * Clears the window around the interface once a frame. The interface isn't cleared, as vanilla screens draw over
     * what the last frame left there.
     */
    void clearBarsOnce();

    /**
     * Frees the upscaled parts of textures that weren't drawn for `UNUSED_PART_FRAMES` frames, and counts the frame.
     */
    void freeUnusedUpscaledParts();

    struct UpscaledTexture {
        GLuint id = 0;
        Sizei size;
        bool part = false; // Whether it's a part of its texture. Parts come and go with what's drawn.
        int lastUsedFrame = 0;
    };

    static constexpr int UNUSED_PART_FRAMES = 60; // Upscaled parts not drawn for longer are freed.

    void drawQuad2DUpscaled(Ptr<GraphicsImage> texture, const Recti &srcRect, const Recti &dstRect, Color color, Pointi pixelOffset);

    /**
     * @param texture                   Texture to upscale.
     * @param sourceRect                Part of the texture to upscale, xBR doesn't look outside it.
     * @param parity                    Parity of the unit position of the part's top left corner, per axis.
     * @return                          The part upscaled 1.5x with xBR for the given parity, made on first use. Its
     *                                  pixel X has its center at `(X + 0.75 - 0.5 * parity.x) / 1.5` in the part.
     *                                  Every interface pixel samples the same global grid that way, so pieces of a
     *                                  frame meet without seams wherever they are.
     */
    UpscaledTexture upscaledTexture(Ptr<GraphicsImage> texture, const Recti &sourceRect, Pointi parity);

    /**
     * Draws a single triangle that covers the viewport, for shaders that do all their work per fragment.
     */
    void drawViewportTriangle();

    /**
     * Makes the frame's framebuffers the size of the window if they aren't, and binds the one that's drawn into. Every
     * frame is drawn into it, see `presentFrame()`. It's multisampled with the window's sample count, which a driver
     * can force, and resolved into `_frameTexture` before anything reads the frame.
     */
    void bindFrameFramebuffer();

    /**
     * @return                          The framebuffer that the frame is drawn into.
     */
    [[nodiscard]] GLuint frameDrawFramebuffer() const {
        return _frameMultisampledFramebuffer ? _frameMultisampledFramebuffer : _frameFramebuffer;
    }

    /**
     * Resolves a multisampled frame into `_frameFramebuffer`, which reads then see. Does nothing for a single-sampled
     * frame.
     */
    void resolveFrame();

    /**
     * Copies the frame to the window, texel for pixel. The window's framebuffer may be of another format.
     */
    void presentFrame();
    void _set_ortho_modelview();

    Recti clipRect;

    OpenGLShader terrainshader;
    OpenGLShader outbuildshader;
    OpenGLShader bspshader;
    OpenGLShader textshader;
    OpenGLShader lineshader;
    OpenGLShader twodshader;
    OpenGLShader billbshader;
    OpenGLShader decalshader;
    OpenGLShader forcepershader;
    OpenGLShader xbrshader;
    OpenGLShader paintingshader;
    OpenGLShader blurshader;
    OpenGLShader copyshader;

    GLuint _emptyVertexArray = 0;
    GLuint _upscaleFramebuffer = 0;
    static constexpr int BLUR_LEVELS = 4; // The copy of a blurred rectangle, then each halving of it, see `blurRect()`.
    std::array<GLuint, BLUR_LEVELS> _blurTextures = {}; // Up to the level the blur runs at, the others are 0.
    std::array<GLuint, BLUR_LEVELS> _blurFramebuffers = {};
    GLuint _blurPassTexture = 0; // The blur's first pass, at the size of the level it runs at.
    GLuint _blurPassFramebuffer = 0;
    Sizei _blurSize; // Size in pixels of the rectangle the blur's textures are made for.
    int _blurLevel = -1; // Level the blur's textures are made for.
    GLuint _frameTexture = 0;
    GLuint _frameDepthStencil = 0;
    GLuint _frameFramebuffer = 0;
    GLuint _frameMultisampledColor = 0;
    GLuint _frameMultisampledDepthStencil = 0;
    GLuint _frameMultisampledFramebuffer = 0; // Drawn into when the window is multisampled, 0 otherwise.
    GLint _frameSamples = -1; // Samples of the window's framebuffer, -1 until asked.
    Sizei _frameSize; // Size of the frame's framebuffers, the window's.
    std::map<std::tuple<GLuint, int, int, int, int, int, int>, UpscaledTexture> _upscaledTextures; // By source texture, rectangle and parity.
    std::vector<LineVertex> _lineQuadVertices; // 2D lines drawn as quads, at scales other than 1x.
    bool _barsCleared = false; // Whether the window around the interface was cleared this frame.
    int _frameNumber = 0;

    // terrain shader
    OpenGLVertexBuffer<ShaderVertex> _terrainBuffer;
    std::array<ShaderVertex, 127 * 127 * 6> _terrainVertices;
    // all terrain textures are square
    GLuint terraintextures[8]{};
    unsigned int numterraintexloaded[8]{};
    unsigned int terraintexturesizes[8]{};
    std::map<std::string, int> terraintexmap;

    // outside building shader
    std::array<OpenGLVertexBuffer<ShaderVertex>, 16> _outbuildBuffers;
    std::array<std::vector<ShaderVertex>, 16> _outbuildVertices;
    GLuint outbuildtextures[16]{};
    unsigned int numoutbuildtexloaded[16]{};
    unsigned int outbuildtexturewidths[16]{};
    unsigned int outbuildtextureheights[16]{};
    std::map<std::string, int> outbuildtexmap;

    // indoors bsp shader
    std::array<OpenGLVertexBuffer<ShaderVertex>, 16> _bspBuffers;
    std::array<std::vector<ShaderVertex>, 16> _bspVertices;
    GLuint bsptextures[16]{};
    unsigned int bsptexloaded[16]{};
    unsigned int bsptexturewidths[16]{};
    unsigned int bsptextureheights[16]{};
    std::map<std::string, int> bsptexmap;

    // TODO(captainurist): reserve the buffers here, then adjust the flush checks to use reserved size?

    // line shader
    OpenGLVertexBuffer<LineVertex> _lineBuffer;
    std::vector<LineVertex> _lineVertices;

    // forced perspective shader
    OpenGLVertexBuffer<ForcePerVertex> _forcePerBuffer;
    std::vector<ForcePerVertex> _forcePerVertices;

    // two d shader
    OpenGLVertexBuffer<TwoDVertex> _twodBuffer;
    std::vector<TwoDVertex> _twodVertices;

    // text shader
    OpenGLVertexBuffer<TextVertex> _textBuffer;
    std::vector<TextVertex> _textVertices;
    GLuint _textTexture{};
    Sizei _textAtlasSize;

    // billboards shader
    OpenGLVertexBuffer<BillboardVertex> _billboardBuffer;
    std::vector<BillboardVertex> _billboardVertices;
    GLuint paltex2D{};

    // decal shader
    OpenGLVertexBuffer<DecalVertex> _decalBuffer;
    std::vector<DecalVertex> _decalVertices;

    FogUniforms fog;

    float gamma = 0;

    std::vector<GLuint> _texturesForDeletion;
};


