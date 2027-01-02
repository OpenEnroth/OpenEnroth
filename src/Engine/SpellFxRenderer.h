#pragma once

#include <array>
#include <memory>
#include <cstdint>

#include "Engine/Spells/SpellEnums.h"

#include "Core/Time/Duration.h"

#include "Library/Color/ColorTable.h"
#include "Library/Geometry/Point.h"
#include "Library/Geometry/Vec.h"
#include "Library/Layout/ArtScale.h"

#include "Utility/Ptr.h"

class Actor;
class GraphicsImage;
class ParticleEngine;
struct SpriteObject;

struct SpellFX_Billboard {
    /**
     * @offset 0x4775B1
     */
    inline SpellFX_Billboard() {
        uNumVertices = 0;
    }

    /**
     * @offset 0x4775C4
     */
    virtual ~SpellFX_Billboard();

    int SpellFXNearClipAdjust(float a2);
    int SpellFXFarClipAdjust(float a2);
    int SpellFXViewTransform();
    bool SpellFXViewClip();
    int SpellFXProject();

    /**
     * @offset 0x47829F
     */
    void drawSphere(Vec3f center, float radius, Color color);

    // billboard quad vertex
    struct local_01 {
        Vec3f pos;
        Color diffuse;
    };

    // spellfx verts
    int uNumVertices = 0;
    local_01 field_14[5]{}; // world coords of verts
    local_01 field_64[5]{}; // view coords
    local_01 field_B4[5]{}; // clipped view coords
    local_01 field_104[5]{}; // projected billboard coords
};

struct PlayerBuffAnim {
    int16_t bRender = false;
    int16_t field_2 = 0;
    Duration uSpellAnimTimeElapsed;
    Duration uSpellAnimTime;
    int uSpellIconID = 0;
};

struct ProjectileAnim {
    float srcX = 0;
    float srcY = 0;
    float srcZ = 0;
    float dstX = 0;
    float dstY = 0;
    float dstZ = 0;
    GraphicsImage *texture = nullptr; // int uTextureID;
};

struct stru6_stru2 {
    // int field_0;
    float flt_0_x = 0;
    float flt_4_y = 0;
    float flt_8_z = 0;
    int field_C = 0;
};

struct SpellFxRenderer {
    /**
     * @offset 0x4A7155
     */
    explicit inline SpellFxRenderer(std::shared_ptr<ParticleEngine> particle_engine) {
        this->particle_engine = particle_engine;

        _spellFXSphereInstance = new SpellFX_Billboard();
        //_spellFXSphereInstance->Initialize(colorTable.OrangeyRed);
    }

    /**
     * @offset 0x4A71DC
     */
    ~SpellFxRenderer() {
        delete _spellFXSphereInstance;
        _spellFXSphereInstance = nullptr;
    }

    void DoAddProjectile(float srcX, float srcY, float srcZ, float dstX,
                         float dstY, float dstZ, Ptr<GraphicsImage>);
    void DrawProjectiles();

    /**
     * Leaves a trail of particles behind a flying spell or projectile. Can be called in every frame,
     * `SpriteObject::_ticksPerParticle` limits how often it adds particles.
     *
     * @param object                    Flying spell or projectile.
     * @param color                     Color of the particles.
     * @param texture                   Texture of the particles.
     * @offset 0x4A73AA
     */
    void addTrailParticles(SpriteObject *object, Color color, Ptr<GraphicsImage> texture);

    /**
     * Throws particles from an object in random directions, like when a Fire Bolt hits.
     *
     * @param object                    Object that the particles come from.
     * @param color                     Color of the particles.
     * @param texture                   Texture of the particles.
     * @offset 0x4A75CC
     */
    void addImpactParticles(SpriteObject *object, Color color, Ptr<GraphicsImage> texture);

    /**
     * Draws the sphere of an exploding fireball, which grows until the explosion is over, and throws sparks from it.
     *
     * @param object                    Exploding fireball.
     * @offset 0x4A7688
     */
    void drawFireballExplosion(SpriteObject *object);

    /**
     * Draws the sphere of an Implosion spell, which shrinks down to nothing.
     *
     * @param object                    Implosion spell.
     * @offset 0x4A77FD
     */
    void drawImplosion(SpriteObject *object);

    /**
     * Throws copies of an object's sprite in random directions, like when Mind Blast hits.
     *
     * @param object                    Object that the copies come from.
     * @offset 0x4A7948
     */
    void addSpriteImpactParticles(SpriteObject *object);
    bool AddMobileLight(SpriteObject *a1, Color uDiffuse,
                        int uRadius);

    /**
     * Throws a ring of eight particles up and away from an object, like when Sparks pop.
     *
     * @param object                    Object that the particles come from.
     * @param color                     Color of the particles.
     * @param texture                   Texture of the particles.
     * @param speed                     Speed of the particles in units per second, both away from the object and up.
     * @offset 0x4A7A66
     */
    void addRingParticles(SpriteObject *object, Color color, Ptr<GraphicsImage> texture, float speed);

    /**
     * Leaves copies of a flying Stun spell's sprite behind it.
     *
     * @param object                    Stun spell.
     * @offset 0x4A7C07
     */
    void addStunParticles(SpriteObject *object);
    void AddProjectile(SpriteObject *a2, int a3, Ptr<GraphicsImage>);
    void resetProjectiles();
    /**
     * @offset 0x4A7E89
     */
    void sparklesOnActorAfterItCastsBuff(Actor *pActor, Color uDiffuse);
    /**
     * Adds one rising fire particle, the kind burning decorations and fire trails emit.
     *
     * @param pos                       World position of the particle.
     */
    void addFireParticle(Vec3f pos);

    /**
     * Throws gray dust up where a summoned actor rises from the ground.
     *
     * @param x                         X coordinate of the actor.
     * @param y                         Y coordinate of the actor.
     * @param z                         Z coordinate of the ground.
     * @offset 0x4A7F74
     */
    void addDustParticles(int x, int y, int z);

    // void _4A80DC_implosion_particle_sw(SpriteObject *a2);

    /**
     * Draws the particles, lights, spheres and beams of an object, like the trail of a Fire Bolt.
     *
     * @param object                    Object to draw the effects of.
     * @return                          Whether the sprite of a spell, a projectile or a trap has to be drawn too. Says
     *                                  nothing about other objects, which always need their sprite.
     * @offset 0x4A81CA
     */
    bool drawEffects(SpriteObject *object);

    void SetPlayerBuffAnim(SpellId uSpellID, uint16_t uPlayerID);
    void resetPlayerBuffAnims();
    void SetPartyBuffAnim(SpellId uSpellID);

    /**
     * Lets a color build up over the view and fade again, like when Turn Undead is cast.
     *
     * @param color                     Color to show.
     * @param duration                  Time until the color is gone again.
     * @offset 0x4A8BDF
     */
    void fadeScreen(Color color, Duration duration);

    /**
     * Starts the animation of Prismatic Light over the view.
     *
     * @offset 0x4A8BFC
     */
    void startPrismaticLight();

    /**
     * Passes the time of the screen fade, of Prismatic Light, and of the buff animations over the portraits.
     *
     * @param dt                        Time that passed.
     */
    void passTime(Duration dt);

    void RenderSpecialEffects();

    /**
     * Draws the buff animation over a character's portrait, if there is one.
     *
     * @param characterIndex            Index of the character.
     * @param art                       Where the animation goes.
     */
    void drawCharacterBuffAnim(int characterIndex, const ArtScale &art);
    void loadEffectBitmaps();

    int field_0 = 0; // count of have many stored in array_4
    stru6_stru2 array_4[32]; // stores source position

    int field_204 = 0; // fireball sphere tally

    std::array<PlayerBuffAnim, 4> pCharacterBuffs;
    std::array<ProjectileAnim, 32> pProjectiles;
    int uNumProjectiles = 0;
    SpellFX_Billboard *_spellFXSphereInstance = nullptr;
    int field_5D0 = 0;
    Duration uAnimLength;
    Duration uFadeTime;
    Duration uFadeLength;
    Color uFadeColor;
    std::shared_ptr<GraphicsImage> effpar01; // unsigned int effpar01; // trail fire
    std::shared_ptr<GraphicsImage> effpar02; // unsigned int effpar02;
    std::shared_ptr<GraphicsImage> effpar03; // unsigned int effpar03; // trail particle
    unsigned int _unused_uSpriteID_sp57c = 0;
    int field_5F4 = 0;

    std::shared_ptr<ParticleEngine> particle_engine = nullptr;
};
