#include "Particles/Libraries/LParticleBandsLibrary.h"

// An end closer than this to the newest particle is not worth a piece, in centimeters
static constexpr float ShortestPiece = 0.01f;

// The most places between a particle and the next one of its band, as a particle keeps it in 16 bits
static constexpr int32 FarthestNext = 65535;

void LParticleBandsLibrary::Link(FEmitterRun& Run, const FParticleBand& Band, const FEmitterRun* From, const FVector& Place)
{
    ENGINE_TRACE_SCOPE("Effects.Link");

    // The particles are in the order in which they appeared, so each goes on to the next one of the same owner
    TArray<FRenderParticle>& Shown = *Run.Shown;
    FLinks Links;
    Links.Previous.SetNum(Run.Count, IndexNone);
    Links.Next.SetNum(Run.Count, IndexNone);
    Links.Band.SetNum(Run.Count, IndexNone);
    TArray<FEnds> Bands;
    TMap<uint32, int32> ByOwner;
    int32 Current = IndexNone;
    for (int32 Index = 0; Index < Run.Count; ++Index)
    {
        // One whose life just ended shows no more
        if (Shown[Index].Size <= 0.0f)
        {
            continue;
        }
        const uint32 Owner = Run.Owners[Index];
        if (Current == IndexNone || Bands[Current].Owner != Owner)
        {
            const int32 Before = Current;
            Current = Before != IndexNone ? Bands[Before].Then : IndexNone;
            if (Current == IndexNone || Bands[Current].Owner != Owner)
            {
                const int32* const Known = ByOwner.Find(Owner);
                Current = Known != nullptr ? *Known : Bands.Num();
                if (Known == nullptr)
                {
                    ByOwner.Add(Owner, Current);
                    FEnds& Ends = Bands.Emplace();
                    Ends.Owner = Owner;
                    Ends.First = Index;
                    Ends.Last = Index;
                }
                if (Before != IndexNone)
                {
                    Bands[Before].Then = Current;
                }
            }
        }
        FEnds& Ends = Bands[Current];
        Links.Band[Index] = Current;
        if (Ends.Last == Index)
        {
            Run.Lengths[Index] = LMathLibrary::Max(Run.Lengths[Index], 0.0f);
            continue;
        }
        if (Run.Lengths[Index] < 0.0f)
        {
            Run.Lengths[Index] = Run.Lengths[Ends.Last] + (Shown[Index].Position - Shown[Ends.Last].Position).Length();
        }
        Links.Previous[Index] = Ends.Last;
        Links.Next[Ends.Last] = Index;
        Ends.Last = Index;
    }

    // Else a trail would end some way behind what leaves it, and jump each time that it gets longer
    if (const int32* const Own = Run.bAppears ? ByOwner.Find(Run.Strand) : nullptr)
    {
        AddHead(Run, Bands, *Own, Links, Place);
    }
    for (int32 Index = 0; From != nullptr && Index < From->Count; ++Index)
    {
        if (const int32* const Known = From->Numbers[Index] < 1.0f ? ByOwner.Find(From->Ids[Index]) : nullptr)
        {
            AddHead(Run, Bands, *Known, Links, FVector(From->Numbers[2 * From->Room + Index], From->Numbers[3 * From->Room + Index], From->Numbers[4 * From->Room + Index]));
        }
    }

    // Now that all are known: which way the band goes at each, and where on the texture it is. In the order of the list, as memory is read fastest
    const auto GetLength = [&Run, &Links](int32 Index) { return Index < Run.Count ? Run.Lengths[Index] : Links.HeadLengths[Index - Run.Count]; };
    for (FEnds& Ends : Bands)
    {
        Ends.Start = Band.TextureLength > 0.0f ? 0.0f : GetLength(Ends.First);
        Ends.Whole = Band.TextureLength > 0.0f ? Band.TextureLength : LMathLibrary::Max(GetLength(Ends.Last) - Ends.Start, 1.0e-3f);
    }
    for (int32 Index = 0; Index < Shown.Num(); ++Index)
    {
        if (Links.Band[Index] == IndexNone)
        {
            continue;
        }
        const FEnds& Ends = Bands[Links.Band[Index]];
        FRenderParticle& Particle = Shown[Index];
        const int32 Before = Links.Previous[Index] != IndexNone ? Links.Previous[Index] : Index;
        const int32 Further = Links.Next[Index] != IndexNone ? Links.Next[Index] : Index;
        const FVector Way = (Shown[Further].Position - Shown[Before].Position).GetSafeNormal();
        Particle.SetPlaceAlong((GetLength(Index) - Ends.Start) / Ends.Whole);
        Particle.SetAlong(Run.Drawn.bFaces ? FVector::CrossProduct(Way, Particle.GetAlong()).GetSafeNormal() : Way);
        Particle.Stretch = static_cast<uint16>(Further - Index <= FarthestNext ? Further - Index : 0);
    }
}

void LParticleBandsLibrary::AddHead(FEmitterRun& Run, TArray<FEnds>& Bands, int32 Band, FLinks& Links, const FVector& Place)
{
    FEnds& Ends = Bands[Band];
    FRenderParticle Head = (*Run.Shown)[Ends.Last];
    const float Away = (Place - Head.Position).Length();
    if (Away < ShortestPiece)
    {
        return;
    }
    Head.Position = Place;
    Links.HeadLengths.Add(Run.Lengths[Ends.Last] + Away);
    const FVector Reach = FVector::One() * Head.Size;
    Run.Drawn.BoundsMin = FVector::Min(Run.Drawn.BoundsMin, Place - Reach);
    Run.Drawn.BoundsMax = FVector::Max(Run.Drawn.BoundsMax, Place + Reach);
    Links.Next[Ends.Last] = Run.Shown->Num();
    Links.Previous.Add(Ends.Last);
    Links.Next.Add(IndexNone);
    Links.Band.Add(Band);
    Ends.Last = Run.Shown->Num();
    Run.Shown->Add(Head);
}
