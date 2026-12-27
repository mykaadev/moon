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

// Particles are pictures that face the camera
struct MSTRUCT(DisplayName("Sprite"), Tooltip("Pictures that face the camera")) FParticleSpriteLook final : public FParticleLook
{
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture), Tooltip("Empty for a soft round dot"))
    FAssetId Texture;

    MPROPERTY(EditAnywhere, Tooltip("Whether they shine themselves or the lights of the scene shine on them"))
    EParticleLight Light = EParticleLight::Own;

    MPROPERTY(EditAnywhere, EditCondition("Light == Own"), ClampMin(0.0f), Tooltip("1 is white on the screen, and more glows"))
    float Brightness = 1.0f;

    MPROPERTY(EditAnywhere, Tooltip("Whether they hide what is behind them or add their light to it"))
    EParticleBlend Blend = EParticleBlend::Cover;

    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("How far in front of a surface they fade, so that they do not cut into it"))
    float Softness = 10.0f;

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
};
