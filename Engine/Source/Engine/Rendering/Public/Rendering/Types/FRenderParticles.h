#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FQuat.h"
#include "Core/Math/Types/FVector.h"

// One particle to draw, as the particles' shader reads it
struct FRenderParticle final
{
    /** Its middle, in the world */
    FVector Position;

    /** How tall it is, in centimeters */
    float Size = 1.0f;

    /** Its color, eight bits per channel, red lowest */
    uint32 Color = 0xFFFFFFFF;

    /** How far it is turned: 65536 is a whole turn */
    uint16 Turn = 0;

    /** Which picture of a sheet it shows, in 256ths, so that one can blend into the next */
    uint16 Frame = 0;

    /** Which way it is stretched, or the way it faces when its emitter has bFaces. Folded from a sphere onto a square; from -32767 to
     * 32767 */
    int16 AlongX = 0;
    int16 AlongY = 0;

    /** How much longer than its size it is along that way, in 256ths of its size. One that faces a way gets longer from bottom to top */
    uint16 Stretch = 0;

    /** Which of the drawn emitters it is of. The renderer writes it */
    uint16 Group = 0;

    /** Sets the way it is stretched or faces, of length 1 */
    void SetAlong(const FVector& Way)
    {
        const float Fold = 1.0f / LMathLibrary::Max(LMathLibrary::Abs(Way.X) + LMathLibrary::Abs(Way.Y) + LMathLibrary::Abs(Way.Z), 1.0e-6f);
        float X = Way.X * Fold;
        float Y = Way.Y * Fold;
        if (Way.Z < 0.0f)
        {
            const float Before = X;
            X = (1.0f - LMathLibrary::Abs(Y)) * (X >= 0.0f ? 1.0f : -1.0f);
            Y = (1.0f - LMathLibrary::Abs(Before)) * (Y >= 0.0f ? 1.0f : -1.0f);
        }
        AlongX = static_cast<int16>(X * 32767.0f);
        AlongY = static_cast<int16>(Y * 32767.0f);
    }

    /** For a particle of a ribbon: sets where on the texture it is, counted in whole textures, from 0 to 65535. It is kept in Turn and Frame */
    void SetPlaceAlong(float Place)
    {
        const uint32 Fixed = static_cast<uint32>(static_cast<double>(LMathLibrary::Clamp(Place, 0.0f, 65535.0f)) * 65536.0);
        Turn = static_cast<uint16>(Fixed & 0xFFFF);
        Frame = static_cast<uint16>(Fixed >> 16);
    }

    /** What SetPlaceAlong got */
    [[nodiscard]] float GetPlaceAlong() const { return static_cast<float>(Frame) + static_cast<float>(Turn) / 65536.0f; }

    /** The way it is stretched or faces, about of length 1 */
    [[nodiscard]] FVector GetAlong() const
    {
        FVector Way = FVector(static_cast<float>(AlongX) / 32767.0f, static_cast<float>(AlongY) / 32767.0f, 0.0f);
        Way.Z = 1.0f - LMathLibrary::Abs(Way.X) - LMathLibrary::Abs(Way.Y);
        const float Under = LMathLibrary::Max(-Way.Z, 0.0f);
        Way.X += Way.X >= 0.0f ? -Under : Under;
        Way.Y += Way.Y >= 0.0f ? -Under : Under;
        return Way.GetSafeNormal();
    }

    /** The right and up of its picture before it is turned, while it faces the way that SetAlong got. The shader has the same */
    void GetSides(FVector& OutRight, FVector& OutUp) const
    {
        const FVector Facing = GetAlong();
        const FVector Start = LMathLibrary::Abs(Facing.X) < 0.9f ? FVector(1.0f, 0.0f, 0.0f) : FVector(0.0f, 0.0f, 1.0f);
        OutUp = (Start - Facing * FVector::DotProduct(Start, Facing)).GetSafeNormal();
        OutRight = FVector::CrossProduct(Facing, OutUp);
    }

    /** How a mesh is turned whose up is the way that SetAlong got, and whose front is the top of the picture */
    [[nodiscard]] FQuat GetRotation() const
    {
        FVector Right;
        FVector Up;
        GetSides(Right, Up);
        const float Around = static_cast<float>(Turn) * (2.0f * LMathLibrary::Pi / 65536.0f);
        const float Cosine = LMathLibrary::Cos(Around);
        const float Sine = LMathLibrary::Sin(Around);
        return FQuat::FromAxes(Up * Cosine - Right * Sine, Right * Cosine + Up * Sine, GetAlong());
    }

    /** How far to turn it, in whole turns, for its top to point at Top as well as it can while it faces the way that SetAlong got */
    [[nodiscard]] float FindTurn(const FVector& Top) const
    {
        FVector Right;
        FVector Up;
        GetSides(Right, Up);
        return LMathLibrary::Atan2(-FVector::DotProduct(Top, Right), FVector::DotProduct(Top, Up)) / (2.0f * LMathLibrary::Pi);
    }
};
static_assert(sizeof(FRenderParticle) == 32, "The particles' shader reads 32 bytes per particle");

// What the particles of one emitter have when each is drawn as a mesh. A particle's Along is then the way that is up for its mesh, its Turn
// how far the mesh is turned around that, and its Size how long its longest side is
struct FRenderParticleMeshes final
{
    /** The mesh, and the material that takes the place of its own ones; empty for those */
    FAssetId Mesh;
    FAssetId Material;

    /** By particle: a number that it keeps for its life */
    TArray<uint32> Ids;

    /** Tells the emitter from all others of the world */
    uint32 Emitter = 0;

    /** Multiplies the light that the material gives off */
    float EmissiveScale = 1.0f;

    /** True when they cast shadows from the sun */
    bool bCastShadows = true;
};

// The particles of one emitter and how they look
struct FRenderParticles final
{
    /** The particles, shared by every view that shows them */
    TSharedPtr<const TArray<FRenderParticle>> Each;

    /** What they have when each is drawn as a mesh; null when they are pictures */
    TSharedPtr<FRenderParticleMeshes> Meshes;

    /** Where their effect is, in the world. Farther effects are drawn first, and those of one place in the order of the view */
    FVector Place;

    /** The box around them, in the world */
    FVector BoundsMin;
    FVector BoundsMax;

    /** The picture on each; empty for a soft round dot */
    FAssetId Texture;

    /** The same once it is loaded, which the world's renderer finds */
    const class ATextureAsset* Image = nullptr;

    /** How many pictures the texture has across and down */
    int32 Columns = 1;
    int32 Rows = 1;

    /** How wide a particle is for each centimeter of its height */
    float Aspect = 1.0f;

    /** True when each picture of the sheet blends into the next */
    bool bBlendsFrames = false;

    /** True when they add their light to what is behind, such as sparks; false when they cover it, such as smoke */
    bool bAdds = false;

    /** True when the scene lights them; false when they have a light of their own */
    bool bLit = false;

    /** How bright that light is: 1 is white on the screen, and more glows */
    float Brightness = 1.0f;

    /** How far in front of a surface they start to fade into it, in centimeters */
    float Softness = 0.0f;

    /** True when each faces the way that its SetAlong got; false when they face the eye */
    bool bFaces = false;

    /** True when a band goes from each particle to another one, as wide as they are. Stretch then says how many places further in Each that
     * one is, or 0 for the end of a band; Along is the way of the band there, or with bFaces the way across it; and SetPlaceAlong says
     * where on the texture it is */
    bool bRibbon = false;

    /** For those that lie on a surface: how far into it they still show, in centimeters, so that ground may be uneven. 0 for others */
    float Lift = 0.0f;

    /** Those closer to the eye than this are left out, in centimeters */
    float Nearest = 0.0f;

    /** Among 2D sprites, their place from the back to the front */
    int32 DrawOrder = 0;

    /** In a 2D scene, how thick the fog before them is. The renderer writes it */
    float Fog = 0.0f;
};
