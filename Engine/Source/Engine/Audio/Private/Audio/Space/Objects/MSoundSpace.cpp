#include "Audio/Space/Objects/MSoundSpace.h"

#include "Audio/Components/CSoundSurfaceComponent.h"
#include "Audio/Libraries/LAudioSpaceLibrary.h"
#include "Audio/Mixer/Types/FMixFrame.h"
#include "Audio/Types/FSoundSettings.h"
#include "World/Objects/MWorld.h"

// How far from a surface a line starts or ends, so that it does not meet it, in centimeters
static constexpr float Skin = 2.0f;

// A wall of this thickness lets through what its surface says, in centimeters
static constexpr float WallThickness = 20.0f;

// How far around a sound one looks for what covers only a part of it, in centimeters
static constexpr float SoundSize = 50.0f;

/** The tone that is Share of the way from Low to High. The ear hears steps of tones, not amounts */
static float BlendTones(float Low, float High, float Share)
{
    return Low * LMathLibrary::Pow(High / Low, LMathLibrary::Clamp(Share, 0.0f, 1.0f));
}

/** True when Entity is Other, or one above or below it */
static bool IsSame(FEntity Entity, FEntity Other)
{
    if (!Entity.IsValid() || !Other.IsValid())
    {
        return false;
    }
    for (FEntity Up = Entity; Up.IsValid(); Up = Up.GetParent())
    {
        if (Up == Other)
        {
            return true;
        }
    }
    for (FEntity Up = Other; Up.IsValid(); Up = Up.GetParent())
    {
        if (Up == Entity)
        {
            return true;
        }
    }
    return false;
}

FVector MSoundSpace::Flatten(const FVector& Place) const
{
    return Listener.Plane.bFlat ? Listener.Plane.FromPlane(Listener.Plane.ToPlane(Place)) : Place;
}

TOptional<FSolidHit> MSoundSpace::Find(const FVector& From, const FVector& To, FEntity Mine) const
{
    // What makes the sound and who hears it do not count, so a line goes on behind them
    static constexpr int32 MostOwn = 4;
    const FVector Way = (To - From).GetSafeNormal();
    FVector Start = From;
    for (int32 Try = 0; Try < MostOwn; ++Try)
    {
        ++Asked;
        const TOptional<FSolidHit> Hit = Solids->FindSolid(Start, To);
        if (!Hit.IsSet() || (!IsSame(Hit->Entity, Mine) && !IsSame(Hit->Entity, Hearer)))
        {
            return Hit;
        }
        Start = Hit->Point + Way * Skin;
        if (FVector::DotProduct(To - Start, Way) <= 0.0f)
        {
            break;
        }
    }
    return {};
}

CSoundSurfaceComponent MSoundSpace::GetSurface(FEntity Entity) const
{
    for (FEntity Up = Entity; Up.IsValid(); Up = Up.GetParent())
    {
        if (const CSoundSurfaceComponent* const Surface = Up.FindComponent<CSoundSurfaceComponent>())
        {
            return *Surface;
        }
    }
    CSoundSurfaceComponent Surface;
    Surface.Absorbs = Settings->WallsAbsorb;
    Surface.LetsThrough = Settings->WallsLetThrough;
    return Surface;
}

void MSoundSpace::Update(MWorld& World, const FSoundListener& InListener, FEntity InHearer, const FSoundSettings& InSettings, int32 Rays,
    TArrayView<FSound* const> Sounds, float DeltaTime)
{
    ENGINE_TRACE_SCOPE("Sounds.Space");
    const bool bSamePlane = Listener.Plane == InListener.Plane;
    Listener = InListener;
    Hearer = InHearer;
    Settings = &InSettings;
    Solids = &World.GetSolids();
    Ears = Flatten(Listener.Place);
    Asked = 0;
    if (!InSettings.bWallsCount || World.GetSolids().IsEmpty())
    {
        Ways.Clear();
        Walls.Clear();
        Room = FSoundRoom();
        for (FSound* const Sound : Sounds)
        {
            Sound->Path = FSoundPath();
            Sound->bKnown = false;
        }
        return;
    }

    // All around at once in a new place, then a few ways at a time
    static constexpr float FarJump = 1000.0f;
    const bool bNew = Ways.IsEmpty() || !bSamePlane || (Ways[0].Point - Ears - Ways[0].Way * FVector::DotProduct(Ways[0].Point - Ears, Ways[0].Way)).Length() > FarJump;
    if (bNew)
    {
        Ways.SetNum(WayCount);
        NextWay = 0;
    }
    LookAround(bNew ? WayCount : LMathLibrary::Clamp(Rays / 4, 2, WayCount));
    Understand(bNew ? 1000.0f : DeltaTime);

    // New sounds at once, as many are short, then those whose turn it is
    static constexpr int32 MostNew = 8;
    int32 New = 0;
    for (FSound* const Sound : Sounds)
    {
        if (!Sound->bKnown && New < MostNew)
        {
            ++New;
            LookAt(*Sound);
            Sound->Path.Open = Sound->Open;
            Sound->Path.Cutoff = Sound->Cutoff;
        }
    }
    for (int32 Count = 0; Count < Sounds.Num() && Asked < Rays; ++Count)
    {
        NextSound = (NextSound + 1) % Sounds.Num();
        LookAt(*Sounds[NextSound]);
    }

    // Nothing jumps: a door that closes takes a moment to be heard
    static constexpr float SettleSeconds = 0.1f;
    const float Share = 1.0f - LMathLibrary::Exp(-DeltaTime / SettleSeconds);
    for (FSound* const Sound : Sounds)
    {
        Sound->Path.Open = LMathLibrary::Lerp(Sound->Path.Open, Sound->Open, Share);
        Sound->Path.Cutoff = BlendTones(Sound->Path.Cutoff, Sound->Cutoff, Share);
    }
    ENGINE_TRACE_COUNTER("Sounds.Rays", static_cast<double>(Asked));
}

void MSoundSpace::LookAround(int32 Count)
{
    for (int32 Done = 0; Done < Count; ++Done)
    {
        // Neighbors are not asked one after the other, so a few of them already know the whole place a little
        static constexpr int32 Stride = 27;
        const int32 Index = NextWay * Stride % WayCount;
        NextWay = (NextWay + 1) % WayCount;
        FWay& Way = Ways[Index];
        if (Listener.Plane.bFlat)
        {
            const float Angle = 2.0f * LMathLibrary::Pi * (static_cast<float>(Index) + 0.5f) / WayCount;
            Way.Way = Listener.Plane.FromPlane(FVector2(LMathLibrary::Cos(Angle), LMathLibrary::Sin(Angle)));
        }
        else
        {
            // Along a spiral from the top of a ball to its bottom, which covers it evenly
            static constexpr float GoldenAngle = 2.39996323f;
            const float Up = 1.0f - 2.0f * (static_cast<float>(Index) + 0.5f) / WayCount;
            const float Out = LMathLibrary::Sqrt(1.0f - Up * Up);
            const float Angle = GoldenAngle * static_cast<float>(Index);
            Way.Way = FVector(Out * LMathLibrary::Cos(Angle), Out * LMathLibrary::Sin(Angle), Up);
        }
        const TOptional<FSolidHit> Hit = Find(Ears, Ears + Way.Way * Sight, FEntity());
        Way.bHits = Hit.IsSet();
        Way.Point = Hit.IsSet() ? Hit->Point : Ears + Way.Way * Sight;
        Way.Normal = Hit.IsSet() ? Hit->Normal : -Way.Way;
        Way.Absorbs = Hit.IsSet() ? GetSurface(Hit->Entity).Absorbs : 1.0f;
    }
}

void MSoundSpace::Understand(float DeltaTime)
{
    // Where there is no wall, the place ends as far away as its other walls are, and nothing comes back
    TArray<float> Distances;
    for (const FWay& Way : Ways)
    {
        if (Way.bHits)
        {
            Distances.Add((Way.Point - Ears).Length());
        }
    }
    Distances.Sort();
    const float Usual = Distances.IsEmpty() ? 0.0f : Distances[Distances.Num() / 2];
    const float Closed = static_cast<float>(Distances.Num()) / WayCount;

    // Each way stands for a slice of the place: these add up to how large it is and how much wall it has
    static constexpr float Flattest = 0.15f;
    float Inside = 0.0f;
    float Wall = 0.0f;
    float Swallows = 0.0f;
    float SurfaceAbsorbs = 0.0f;
    Walls.Clear();
    TArray<FSoundEcho> Echoes;
    for (const FWay& Way : Ways)
    {
        const float Distance = Way.bHits ? (Way.Point - Ears).Length() : Usual;
        const float Facing = Way.bHits ? LMathLibrary::Max(-FVector::DotProduct(Way.Way, Way.Normal), 0.0f) : 1.0f;
        const float Slant = LMathLibrary::Max(Facing, Flattest);
        const float Area = Listener.Plane.bFlat ? Distance / Slant : Distance * Distance / Slant;
        Inside += Listener.Plane.bFlat ? Distance * Distance / 2.0f : Distance * Distance * Distance / 3.0f;
        Wall += Area;
        Swallows += Area * Way.Absorbs;
        SurfaceAbsorbs += Way.bHits ? Way.Absorbs : 0.0f;
        if (!Way.bHits)
        {
            continue;
        }

        // A wall that several ways met is one wall
        static constexpr int32 MostWalls = 8;
        static constexpr float SameWall = 30.0f;
        const auto IsKnown = [&Way](const FWall& Known)
        {
            return FVector::DotProduct(Known.Normal, Way.Normal) > 0.97f && LMathLibrary::Abs(FVector::DotProduct(Known.Normal, Way.Point - Known.Point)) < SameWall;
        };
        if (Walls.Num() < MostWalls && !Walls.ContainsByPredicate(IsKnown))
        {
            Walls.Emplace(Way.Point, Way.Normal, Way.Absorbs);
        }

        // One hears an echo on its own only when it comes a tenth of a second later, and only from a wall that faces the listener
        static constexpr float EchoDistance = 0.1f * LAudioSpaceLibrary::SoundSpeed / 2.0f;
        static constexpr float EchoFacing = 0.8f;
        if (Distance > EchoDistance && Facing > EchoFacing)
        {
            Echoes.Emplace(Way.Point, (1.0f - Way.Absorbs) * 0.6f * Facing * EchoDistance / Distance * Settings->Echoes);
        }
    }

    // The loudest echo of each side
    Echoes.Sort([](const FSoundEcho& A, const FSoundEcho& B) { return A.Strength > B.Strength; });
    Room.Echoes.Clear();
    for (const FSoundEcho& Echo : Echoes)
    {
        const FVector Way = (Echo.From - Ears).GetSafeNormal();
        const bool bSame = Room.Echoes.ContainsByPredicate([&](const FSoundEcho& Known)
        {
            return FVector::DotProduct((Known.From - Ears).GetSafeNormal(), Way) > 0.7f;
        });
        if (!bSame && Room.Echoes.Num() < FMixFrame::MostEchoes)
        {
            Room.Echoes.Add(Echo);
        }
    }

    // How far a sound goes from wall to wall, and what each wall takes, say how long it rings
    float Decay = 0.1f;
    float Amount = 0.0f;
    float Brightness = 0.5f;
    if (Wall > 0.0f && !Distances.IsEmpty())
    {
        static constexpr float Silence = 13.8f; // How often a sound halves by e until it is a thousandth
        const float Between = (Listener.Plane.bFlat ? LMathLibrary::Pi : 4.0f) * Inside / Wall;
        const float Taken = LMathLibrary::Clamp(Swallows / Wall, 0.02f, 0.98f);
        Decay = LMathLibrary::Clamp(Silence * Between / (LAudioSpaceLibrary::SoundSpeed * -LMathLibrary::Log(1.0f - Taken)), 0.1f, 10.0f);
        Amount = LMathLibrary::Clamp(0.4f * Closed * Closed * Closed * LMathLibrary::Min(LMathLibrary::Sqrt(Decay), 1.0f) * Settings->Rooms, 0.0f, 1.0f);
        Brightness = LMathLibrary::Lerp(0.8f, 0.2f, LMathLibrary::Clamp(SurfaceAbsorbs / static_cast<float>(Distances.Num()) / 0.6f, 0.0f, 1.0f));
    }
    static constexpr float SettleSeconds = 0.4f;
    const float Share = 1.0f - LMathLibrary::Exp(-DeltaTime / SettleSeconds);
    Room.Decay = LMathLibrary::Lerp(Room.Decay, Decay, Share);
    Room.Amount = LMathLibrary::Lerp(Room.Amount, Amount, Share);
    Room.Brightness = LMathLibrary::Lerp(Room.Brightness, Brightness, Share);
}

void MSoundSpace::LookAt(FSound& Sound)
{
    const bool bNew = !Sound.bKnown;
    const FVector From = Flatten(Sound.Place);
    const FVector Straight = From - Ears;
    const float Length = Straight.Length();
    if (Length > Sound.Reach.Far * 1.1f)
    {
        return;
    }
    Sound.bKnown = true;
    Sound.Open = 1.0f;
    Sound.Cutoff = HighestTone;
    Sound.Path.From.Reset();
    if (Length < 1.0f)
    {
        Sound.Path.Bounces.Clear();
        return;
    }

    // The straight way, and beside it, as half a sound shows around the edge of a wall
    const FVector Around = FVector(SoundSize, SoundSize, SoundSize);
    if (Solids->MayHaveSolid(FVector::Min(Ears, From) - Around, FVector::Max(Ears, From) + Around))
    {
        const FVector Way = Straight / Length;
        const FVector Side = Listener.Plane.bFlat
            ? Listener.Plane.FromPlane(FVector2(-Listener.Plane.ToPlane(Way).Y, Listener.Plane.ToPlane(Way).X))
            : FVector::CrossProduct(LMathLibrary::Abs(Way.Z) < 0.9f ? FVector::Up() : FVector::Right(), Way).GetSafeNormal();
        const FVector Sides[] = {Side, -Side, FVector::CrossProduct(Way, Side), -FVector::CrossProduct(Way, Side)};
        const int32 SideCount = Listener.Plane.bFlat ? 2 : 4;
        const TOptional<FSolidHit> Near = Find(Ears, From, Sound.Entity);
        float Clear = 0.0f;
        for (int32 Index = 0; Index < SideCount; ++Index)
        {
            const FVector Beside = From + Sides[Index] * LMathLibrary::Min(SoundSize, Length * 0.25f);
            Clear += IsClear(Ears, Beside, Sound.Entity) ? 1.0f / static_cast<float>(SideCount) : 0.0f;
        }
        Sound.Open = Near.IsSet() ? 0.5f * Clear : 0.7f + 0.3f * Clear;
        if (Near.IsSet())
        {
            // The back of the wall says how thick it is
            const TOptional<FSolidHit> Far = Find(From, Ears, Sound.Entity);
            const float Thick = Far.IsSet() ? (Far->Point - Near->Point).Length() : WallThickness;
            const float Through = LMathLibrary::Pow(LMathLibrary::Clamp(GetSurface(Near->Entity).LetsThrough, 0.0f, 1.0f),
                LMathLibrary::Clamp(Thick / WallThickness, 0.5f, 3.0f));
            Sound.Cutoff = BlendTones(BlendTones(250.0f, HighestTone, Through), HighestTone, Sound.Open);
            Sound.Open += (1.0f - Sound.Open) * Through;
        }
        if (Near.IsSet() && Clear < 1.0f)
        {
            FindCorner(Sound, From, bNew);
        }
        else
        {
            Sound.Corner.Reset();
        }
    }
    else
    {
        Sound.Corner.Reset();
    }
    FindBounces(Sound, From);
}

void MSoundSpace::FindCorner(FSound& Sound, const FVector& From, bool bNew) const
{
    const auto GetLength = [&](const FVector& Corner) { return (Corner - Ears).Length() + (From - Corner).Length(); };
    if (Sound.Corner.IsSet() && (!IsClear(Ears, *Sound.Corner, Sound.Entity) || !IsClear(*Sound.Corner, From, Sound.Entity)))
    {
        Sound.Corner.Reset();
    }
    float Shortest = Sound.Corner.IsSet() ? GetLength(*Sound.Corner) : Sound.Reach.Far;

    // The places that the listener sees are known. The one from which the sound is seen too, on the shortest way, is the open door
    const int32 Tries = bNew ? 2 * WayCount : 6;
    const int32 MostLines = bNew ? 24 : 3;
    for (int32 Try = 0, Lines = 0; Try < Tries && Lines < MostLines; ++Try)
    {
        const FWay& Way = Ways[Sound.NextWay / 2 % WayCount];
        const float Part = Sound.NextWay % 2 == 0 ? 0.95f : 0.5f;
        Sound.NextWay = (Sound.NextWay + 1) % (2 * WayCount);
        const float Far = LMathLibrary::Min((Way.Point - Ears).Length() - Skin, Sound.Reach.Far);
        const FVector Corner = Ears + Way.Way * LMathLibrary::Max(Far * Part, 0.0f);
        if (GetLength(Corner) >= Shortest)
        {
            continue;
        }
        ++Lines;
        if (IsClear(Corner, From, Sound.Entity) && IsClear(Ears, Corner, Sound.Entity))
        {
            Sound.Corner = Corner;
            Shortest = GetLength(Corner);
        }
    }
    if (!Sound.Corner.IsSet())
    {
        return;
    }

    // Closer to the straight way each time, until it is at the edge that is really in the way
    const FVector Straight = (From - Ears).GetSafeNormal();
    for (int32 Step = bNew ? 6 : 1; Step > 0; --Step)
    {
        const FVector Corner = *Sound.Corner;
        const FVector Beside = Ears + Straight * FVector::DotProduct(Corner - Ears, Straight);
        const FVector Closer = Corner + (Beside - Corner) * 0.3f;
        if (IsClear(Ears, Closer, Sound.Entity) && IsClear(Closer, From, Sound.Entity))
        {
            Sound.Corner = Closer;
        }
    }

    // The more it has to bend, the less of its high tones follow. It comes this way when that is louder than through the wall
    const FVector Corner = *Sound.Corner;
    const float Length = GetLength(Corner);
    const float Bend = LMathLibrary::Acos(LMathLibrary::Clamp(FVector::DotProduct((Corner - Ears).GetSafeNormal(), (From - Corner).GetSafeNormal()), -1.0f, 1.0f));
    const float Open = LMathLibrary::Lerp(1.0f, 0.3f, Bend / LMathLibrary::Pi);
    const float Direct = Sound.Open * LAudioSpaceLibrary::GetAttenuation((From - Ears).Length(), Sound.Reach);
    if (Open * LAudioSpaceLibrary::GetAttenuation(Length, Sound.Reach) > Direct)
    {
        Sound.Open = Open;
        Sound.Cutoff = BlendTones(HighestTone, 1500.0f, Bend / (LMathLibrary::Pi * 0.5f));
        Sound.Path.From = Corner;
        Sound.Path.Length = Length;
    }
}

void MSoundSpace::FindBounces(FSound& Sound, const FVector& From) const
{
    Sound.Path.Bounces.Clear();
    for (const FWall& Wall : Walls)
    {
        const float Before = FVector::DotProduct(From - Wall.Point, Wall.Normal);
        const float EarsBefore = FVector::DotProduct(Ears - Wall.Point, Wall.Normal);
        if (Before < Skin || EarsBefore < Skin)
        {
            continue;
        }

        // The wall is a mirror. The sound behind it is heard where the line to it meets the wall, if the wall is there
        const FVector Mirrored = From - Wall.Normal * (2.0f * Before);
        const FVector Meets = Ears + (Mirrored - Ears) * (EarsBefore / (EarsBefore + Before));
        if ((Mirrored - Ears).Length() > Sound.Reach.Far)
        {
            continue;
        }
        const TOptional<FSolidHit> Hit = Find(Ears, Meets - Wall.Normal * (2.0f * Skin), Sound.Entity);
        static constexpr float SameWall = 30.0f;
        if (Hit.IsSet() && (Hit->Point - Meets).Length() < SameWall && IsClear(Meets + Wall.Normal * (2.0f * Skin), From, Sound.Entity))
        {
            Sound.Path.Bounces.Emplace(Mirrored, 0.8f * (1.0f - Wall.Absorbs));
        }
    }
    Sound.Path.Bounces.Sort([this](const FSoundBounce& A, const FSoundBounce& B)
    {
        return A.Strength / LMathLibrary::Max((A.From - Ears).LengthSquared(), 1.0f) > B.Strength / LMathLibrary::Max((B.From - Ears).LengthSquared(), 1.0f);
    });
    if (Sound.Path.Bounces.Num() > FMixVoice::MostBounces)
    {
        Sound.Path.Bounces.SetNum(FMixVoice::MostBounces);
    }
}
