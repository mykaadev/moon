#include "Sandbox/Subsystems/SRockMakerSubsystem.h"

#include "Assets/Meshes/Libraries/LMeshClustersLibrary.h"
#include "Assets/Meshes/Types/FMeshData.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "ProceduralContent/Noise/Libraries/LNoiseLibrary.h"
#include "World/Objects/MSession.h"

void SRockMakerSubsystem::Initialize(MSession& Session)
{
    Loader = Session.FindSubsystem<MAssetLoader>();
    Jobs = Session.FindSubsystem<MJobSystem>();
}

FAssetId SRockMakerSubsystem::GetRock(int32 Side) const
{
    const FAssetId Rock = FAssetId::FromHash(HashCombine(0x526F636B4669656Cull, static_cast<uint64>(Side)));
    if (Loader != nullptr && !Loader->FindMeshData(Rock).IsValid())
    {
        FMeshData Data = MakeRock(Side);
        LMeshClustersLibrary::Cut(Data, Jobs);
        Loader->AddMeshData(Rock, MoveTemp(Data));
    }
    return Rock;
}

FMeshData SRockMakerSubsystem::MakeRock(int32 Side)
{
    FMeshData Data;
    const int32 Corners = Side + 1;
    for (int32 Index = 0; Index < 6 * Corners * Corners; ++Index)
    {
        // A point on a side of a cube, moved onto the ball; tangents spread the points evenly. Where two sides meet,
        // both must get the same numbers to the last bit, or the rock would come apart there when it gets simpler
        const int32 Face = Index / (Corners * Corners);
        const float U = GetSpread(Index % Corners, Side);
        const float V = GetSpread(Index / Corners % Corners, Side);
        const float Out = Face % 2 == 0 ? 1.0f : -1.0f;
        const FVector Places[] = {FVector(Out, U * Out, V), FVector(V, Out, U * Out), FVector(U * Out, V, Out)};
        const FVector Way = Places[Face / 2] / LMathLibrary::Sqrt(1.0f + (U * U + V * V));

        // The surface's slope, from two points close by
        const FVector First = FVector::CrossProduct(LMathLibrary::Abs(Way.Z) < 0.9f ? FVector::Up() : FVector(1.0f, 0.0f, 0.0f), Way).GetSafeNormal();
        const FVector Second = FVector::CrossProduct(Way, First);
        FMeshVertex Vertex;
        Vertex.Position = GetSurface(Way);
        const FVector Along = GetSurface((Way + First * 0.002f).GetSafeNormal()) - Vertex.Position;
        const FVector Up = GetSurface((Way + Second * 0.002f).GetSafeNormal()) - Vertex.Position;
        Vertex.Normal = FVector::CrossProduct(Along, Up).GetSafeNormal();
        Vertex.TextureCoordinate = FVector2(U, V);
        Data.Vertices.Add(Vertex);
    }
    for (int32 Index = 0; Index < 6 * Side * Side; ++Index)
    {
        const int32 Face = Index / (Side * Side);
        const uint32 At = static_cast<uint32>(Face * Corners * Corners + Index / Side % Side * Corners + Index % Side);
        const uint32 Next = At + static_cast<uint32>(Corners);
        Data.Indices.Append({At, Next, At + 1, Next + 1, At + 1, Next});
    }
    FMeshSection Section;
    Section.IndexCount = static_cast<uint32>(Data.Indices.Num());
    Data.Sections.Add(Section);
    FMeshMaterial Stone;
    Stone.BaseColor = FLinearColor(0.3f, 0.27f, 0.23f, 1.0f);
    Stone.Roughness = 0.9f;
    Data.Materials.Add(Stone);
    return Data;
}

float SRockMakerSubsystem::GetSpread(int32 Index, int32 Side)
{
    // Whole numbers first, so that both ends and both halves mirror each other exactly
    if (Index == 0 || Index == Side)
    {
        return Index == 0 ? -1.0f : 1.0f;
    }
    return LMathLibrary::Tan(static_cast<float>(2 * Index - Side) / static_cast<float>(Side) * LMathLibrary::Pi * 0.25f);
}

FVector SRockMakerSubsystem::GetSurface(const FVector& Way)
{
    // Ridges where the noise turns, each octave less than half as large and twice as fine
    float Height = 0.0f;
    float Share = 0.3f;
    float Finer = 1.3f;
    for (int32 Octave = 0; Octave < 8; ++Octave)
    {
        Height += Share * (0.5f - 2.0f * LMathLibrary::Abs(LNoiseLibrary::Gradient(static_cast<uint64>(Octave + 1), Way * Finer)));
        Share *= 0.4f;
        Finer *= 2.07f;
    }
    return Way * (Radius * (1.0f + Height));
}
