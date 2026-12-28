#include "Rendering/Libraries/LParticleDrawsLibrary.h"

// The most emitters that one view draws: a particle keeps the number of its own in 16 bits
static constexpr int32 MostGroups = 65535;

// How many particles ahead of the one it copies Write asks the memory for
static constexpr int32 AskedAhead = 16;

TArray<int32> LParticleDrawsLibrary::FindSeen(const FDrawScene& Scene)
{
    const FSceneView& View = Scene.View;
    const FVector Forward = View.GetForward();
    TArray<int32> Seen;
    TArray<float> Away;
    Away.SetNum(View.Particles.Num());
    for (int32 Index = 0; Index < View.Particles.Num() && Seen.Num() < MostGroups; ++Index)
    {
        const FRenderParticles& Particles = View.Particles[Index];
        if (Particles.Each.IsValid() && !Particles.Each->IsEmpty()
            && IsSeen(Scene.ViewProjection, Particles.BoundsMin - View.Eye, Particles.BoundsMax - View.Eye))
        {
            Away[Index] = FVector::DotProduct(Particles.Place - View.Eye, Forward);
            Seen.Add(Index);
        }
    }
    Seen.StableSort([&Away](int32 Left, int32 Right) { return Away[Left] > Away[Right]; });
    return Seen;
}

int32 LParticleDrawsLibrary::Count(const FDrawScene& Scene, TArrayView<const int32> Seen)
{
    int32 Total = 0;
    for (const int32 Index : Seen)
    {
        Total += Scene.View.Particles[Index].Each->Num();
    }
    return Total;
}

void LParticleDrawsLibrary::Write(const FDrawScene& Scene, TArrayView<const int32> Seen, FRenderParticle* Out, FDrawParticleGroup* OutGroups)
{
    TArray<uint32> Order;
    TArray<uint32> Room;
    for (int32 Group = 0; Group < Seen.Num(); ++Group)
    {
        const FRenderParticles& Particles = Scene.View.Particles[Seen[Group]];
        FDrawParticleGroup Look;
        Look.Texture = Scene.ParticleTextures[Seen[Group]];
        Look.Columns = static_cast<uint32>(LMathLibrary::Max(Particles.Columns, 1));
        Look.Rows = static_cast<uint32>(LMathLibrary::Max(Particles.Rows, 1));
        Look.Looks = (Particles.bLit ? FDrawParticleGroup::Lit : 0) | (Particles.bAdds ? FDrawParticleGroup::Added : 0)
            | (Particles.bBlendsFrames ? FDrawParticleGroup::Blended : 0) | (Particles.bFaces ? FDrawParticleGroup::Facing : 0)
            | (Particles.bRibbon ? FDrawParticleGroup::Ribbon : 0);
        Look.Aspect = Particles.Aspect;
        Look.Brightness = Particles.Brightness;
        Look.Softness = Particles.Softness;
        Look.Lift = Particles.Lift;
        Look.Nearest = Particles.Nearest;
        OutGroups[Group] = Look;

        // Light that adds up is the same in any order, and the particles of a band know each other by their places. The memory written is slow to read, so nothing reads it back
        const TArray<FRenderParticle>& Each = *Particles.Each;
        const bool bInOrder = Particles.bAdds || Particles.bRibbon;
        if (!bInOrder)
        {
            SortByDistance(Each, Scene.View.GetForward(), Order, Room);
        }
        for (int32 Index = 0; Index < Each.Num(); ++Index)
        {
            // Sorted, they lie all over the memory, so those that come soon are asked for ahead
            if (!bInOrder && Index + AskedAhead < Each.Num())
            {
                __builtin_prefetch(&Each[static_cast<int32>(Order[Index + AskedAhead])]);
            }
            FRenderParticle Particle = Each[bInOrder ? Index : static_cast<int32>(Order[Index])];
            Particle.Group = static_cast<uint16>(Group);
            Out[Index] = Particle;
        }
        Out += Each.Num();
    }
}

bool LParticleDrawsLibrary::IsSeen(const FMatrix44& ViewProjection, const FVector& Min, const FVector& Max)
{
    // Out of the picture when every corner is past the same side of it
    int32 Past[5] = {};
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        const TStaticArray<float, 4> Clip = ViewProjection.TransformPointToClip(FVector(
            (Corner & 1) != 0 ? Max.X : Min.X, (Corner & 2) != 0 ? Max.Y : Min.Y, (Corner & 4) != 0 ? Max.Z : Min.Z));
        Past[0] += Clip[0] < -Clip[3] ? 1 : 0;
        Past[1] += Clip[0] > Clip[3] ? 1 : 0;
        Past[2] += Clip[1] < -Clip[3] ? 1 : 0;
        Past[3] += Clip[1] > Clip[3] ? 1 : 0;
        Past[4] += Clip[2] > Clip[3] ? 1 : 0;
    }
    for (const int32 Corners : Past)
    {
        if (Corners == 8)
        {
            return false;
        }
    }
    return true;
}

void LParticleDrawsLibrary::SortByDistance(
    TArrayView<const FRenderParticle> Particles, const FVector& Forward, TArray<uint32>& Out, TArray<uint32>& Room)
{
    // The distance in 65536 steps, sorted into 256 heaps by its low half and then by its high half
    const int32 Count = Particles.Num();
    TArray<uint16> Steps;
    Steps.SetNum(Count);
    Out.SetNum(Count);
    Room.SetNum(Count);
    float Near = 1.0e30f;
    float Far = -1.0e30f;
    for (const FRenderParticle& Particle : Particles)
    {
        const float Away = FVector::DotProduct(Particle.Position, Forward);
        Near = LMathLibrary::Min(Near, Away);
        Far = LMathLibrary::Max(Far, Away);
    }
    const float Scale = 65535.0f / LMathLibrary::Max(Far - Near, 1.0e-3f);
    int32 Heaps[2][257] = {};
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const uint16 Step = static_cast<uint16>(LMathLibrary::Clamp((Far - FVector::DotProduct(Particles[Index].Position, Forward)) * Scale, 0.0f, 65535.0f));
        Steps[Index] = Step;
        ++Heaps[0][(Step & 0xFF) + 1];
        ++Heaps[1][(Step >> 8) + 1];
    }
    for (int32 Heap = 0; Heap < 256; ++Heap)
    {
        Heaps[0][Heap + 1] += Heaps[0][Heap];
        Heaps[1][Heap + 1] += Heaps[1][Heap];
    }
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Room[Heaps[0][Steps[Index] & 0xFF]++] = static_cast<uint32>(Index);
    }
    for (int32 Place = 0; Place < Count; ++Place)
    {
        const uint32 Index = Room[Place];
        Out[Heaps[1][Steps[static_cast<int32>(Index)] >> 8]++] = Index;
    }
}
