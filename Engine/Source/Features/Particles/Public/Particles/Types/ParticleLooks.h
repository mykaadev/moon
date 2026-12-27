#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Particles/Types/FParticleLook.h"

// The looks that come with the engine

// Where the light of particles comes from
enum class EParticleLight : uint8
{
    Own,   // They shine themselves, such as fire and sparks
    Scene, // The lights of the scene shine on them, such as on smoke and dust
};

// How particles go over what is behind them
enum class EParticleBlend : uint8
{
    Cover, // They hide it, such as smoke
    Add,   // They add their light to it, such as sparks
};

// Which picture of a sheet a particle shows
enum class EParticlePictures : uint8
{
    OverLife,  // From the first to the last while it lives
    Random,    // One of them for all of its life
    PerSecond, // One after the other, over and over
};

// Which way the picture of a particle faces
enum class EParticleFaces : uint8
{
    Camera,  // The camera, such as smoke and sparks
    Up,      // The way that is up for the effect, so that it lies on the ground, such as a puddle or a scorch mark
    Way,     // The way it goes, such as a ring of air
    Tumbles, // It turns over and over as it falls, such as leaves and paper. Turn says how fast
};

// Which way the band along particles faces
enum class EParticleRibbonFaces : uint8
{
    Camera, // The camera, such as the trail of a rocket or a beam
    Up,     // The way that is up for the effect, so that it lies on the ground, such as the track of a tire
};

// Particles are pictures that face the camera, lie flat or tumble
struct MSTRUCT(DisplayName("Sprite"), Tooltip("Pictures that face the camera, lie flat or tumble")) FParticleSpriteLook final : public FParticleLook
{
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture), Tooltip("Empty for a soft round dot"))
    FAssetId Texture;

    MPROPERTY(EditAnywhere, Tooltip("Whether they shine themselves or the lights of the scene shine on them"))
    EParticleLight Light = EParticleLight::Own;

    MPROPERTY(EditAnywhere, EditCondition("Light == Own"), ClampMin(0.0f), Tooltip("1 is white on the screen, and more glows"))
    float Brightness = 1.0f;

    MPROPERTY(EditAnywhere, Tooltip("Whether they hide what is behind them or add their light to it"))
    EParticleBlend Blend = EParticleBlend::Cover;

    MPROPERTY(EditAnywhere, Tooltip("Camera for most, Up to lie on the ground, Way for the way they go, and Tumbles for leaves"))
    EParticleFaces Faces = EParticleFaces::Camera;

    MPROPERTY(EditAnywhere, EditCondition("Faces == Camera | Way | Tumbles"), ClampMin(0.0f), Units("cm"), Tooltip("How far in front of a surface they fade, so that they do not cut into it"))
    float Softness = 10.0f;

    MPROPERTY(EditAnywhere, EditCondition("Faces == Up"), ClampMin(0.1f), Units("cm"), Tooltip("How far into the ground they still show. More for uneven ground, less where feet should cover them"))
    float Lift = 3.0f;

    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("Leaves out those closer to the camera than this, such as rain in front of a camera high above"))
    float Nearest = 0.0f;

    MPROPERTY(EditAnywhere, DisplayName("Width"), ClampMin(0.01f), Tooltip("How wide they are for their height: 1 is square"))
    float Aspect = 1.0f;

    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("s"), Tooltip("Stretches them along their way, by as far as they go in this time. 0 does not"))
    float Stretch = 0.0f;

    MPROPERTY(EditAnywhere, DisplayName("Pictures Across"), ClampMin(1), ClampMax(16), Tooltip("How many pictures the texture has side by side"))
    int32 Columns = 1;

    MPROPERTY(EditAnywhere, DisplayName("Pictures Down"), ClampMin(1), ClampMax(16), Tooltip("How many rows of pictures the texture has"))
    int32 Rows = 1;

    MPROPERTY(EditAnywhere, Tooltip("Which of the pictures a particle shows"))
    EParticlePictures Pictures = EParticlePictures::OverLife;

    MPROPERTY(EditAnywhere, EditCondition("Pictures == PerSecond"), ClampMin(0.0f), Tooltip("How many pictures it shows each second"))
    float PicturesPerSecond = 12.0f;

    MPROPERTY(EditAnywhere, DisplayName("Blend Pictures"), EditCondition("Pictures == OverLife | PerSecond"), Tooltip("Each picture blends into the next"))
    bool bBlendPictures = false;

    void Describe(FRenderParticles& Out) const override;
    void Show(FParticleRange& Range) const override;

private: // Functions
    /** Sets which way each particle faces, when not the camera */
    void Face(FParticleRange& Range) const;
};

// A band goes along the particles
struct MSTRUCT(DisplayName("Ribbon"), Tooltip("A band from each particle to the next, such as a trail, a beam or the track of a tire")) FParticleRibbonLook final : public FParticleLook
{
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture), Tooltip("Its left end lies at the oldest particle. Empty for a band with soft edges"))
    FAssetId Texture;

    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("How much of the band one texture covers, over and over. 0 stretches it over the whole band"))
    float TextureLength = 0.0f;

    MPROPERTY(EditAnywhere, Tooltip("Whether it shines itself or the lights of the scene shine on it"))
    EParticleLight Light = EParticleLight::Own;

    MPROPERTY(EditAnywhere, EditCondition("Light == Own"), ClampMin(0.0f), Tooltip("1 is white on the screen, and more glows"))
    float Brightness = 1.0f;

    MPROPERTY(EditAnywhere, Tooltip("Whether it hides what is behind it or adds its light to it"))
    EParticleBlend Blend = EParticleBlend::Cover;

    MPROPERTY(EditAnywhere, Tooltip("Camera for trails and beams, Up to lie on the ground"))
    EParticleRibbonFaces Faces = EParticleRibbonFaces::Camera;

    MPROPERTY(EditAnywhere, EditCondition("Faces == Camera"), ClampMin(0.0f), Units("cm"), Tooltip("How far in front of a surface it fades, so that it does not cut into it"))
    float Softness = 5.0f;

    MPROPERTY(EditAnywhere, EditCondition("Faces == Up"), ClampMin(0.1f), Units("cm"), Tooltip("How far into the ground it still shows. More for uneven ground, less where feet should cover it"))
    float Lift = 3.0f;

    void Describe(FRenderParticles& Out) const override;
    [[nodiscard]] TOptional<FParticleBand> GetBand() const override;
};

// How the mesh of a particle is turned
enum class EParticleMeshTurns : uint8
{
    Upright, // It stands as the effect does, or on the slope that it hit
    Way,     // Its front points the way it goes, such as an arrow
    Tumbles, // It turns over and over, such as stones and debris. Turn says how fast
};

// Each particle is a mesh
struct MSTRUCT(DisplayName("Mesh"), Tooltip("Each particle is a mesh, such as a stone or a piece of wood")) FParticleMeshLook final : public FParticleLook
{
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Mesh), Tooltip("What each of them is. The size of a particle is how long the longest side is"))
    FAssetId Mesh;

    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Material), Tooltip("Empty for the materials of the mesh"))
    FAssetId Material;

    MPROPERTY(EditAnywhere, Tooltip("Upright to stand, Way to point the way it goes, and Tumbles for stones and debris"))
    EParticleMeshTurns Turns = EParticleMeshTurns::Tumbles;

    MPROPERTY(EditAnywhere, ClampMin(0.0f), Tooltip("Multiplies the light that the material gives off"))
    float Glow = 1.0f;

    MPROPERTY(EditAnywhere, DisplayName("Cast Shadows"), Tooltip("Turn it off for many small ones, which is faster"))
    bool bCastShadows = true;

    void Describe(FRenderParticles& Out) const override;
    void Show(FParticleRange& Range) const override;
};
