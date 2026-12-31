#include "Audio/Mixer/Objects/MSoundMixer.h"

#include "Audio/Effects/Libraries/LReverbLibrary.h"
#include "Audio/Effects/Libraries/LSoundFiltersLibrary.h"
#include "Core/Misc/Libraries/LMemoryLibrary.h"

// How far a volume and a delay go to where they should be in one block. A delay that moves changes the tone, so it takes its time
static constexpr float VolumeShare = 0.5f;
static constexpr float DelayShare = 0.15f;

// From how much on a delay jumps, while its path is silent, instead of moving there, in seconds
static constexpr float FarDelay = 0.004f;

// As loud as nothing
static constexpr float Silent = 1.0e-4f;

// The loudest that the speakers get, and in how many seconds they are as loud as before after something louder
static constexpr float MostLoud = 0.97f;
static constexpr float LoudSeconds = 0.25f;

/** The next number from Count on that is a power of two, so a place in an array of that size is found without a division */
static int32 GetRound(int32 Count)
{
    int32 Round = 1;
    while (Round < Count)
    {
        Round *= 2;
    }
    return Round;
}

MSoundMixer::MSoundMixer(int32 Voices, float InRate)
    : Rate(InRate)
{
    // All of the memory at once, as the thread of the device must not wait for any
    for (FMixFrame& Frame : Frames)
    {
        Frame.Voices.SetNum(Voices);
    }
    Shown.SetNum(Voices);
    Runs.SetNum(Voices);
    const int32 Past = GetRound(static_cast<int32>(LongestBounce * Rate) + BlockSize + 2);
    for (FVoiceRun& Run : Runs)
    {
        Run.Past.SetNum(Past, 0.0f);
        Progress.Add(MakeUnique<TAtomic<uint64>>(0));
    }
    Buses.SetNum(MostBuses);
    RoomPast.SetNum(GetRound(static_cast<int32>(LongestEcho * Rate) + BlockSize + 2), 0.0f);
    RoomMemory.SetNum(LReverbLibrary::GetMemorySize(Rate), 0.0f);
}

void MSoundMixer::Show()
{
    FMixFrame& Frame = Frames[Back];
    for (int32 Place = 0; Place < Shown.Num(); ++Place)
    {
        FMixVoice& Last = Shown[Place];
        if (Frame.Voices[Place].Serial != 0 || Last.Serial == 0)
        {
            Last = Frame.Voices[Place];
            continue;
        }
        const FProgress Now = GetProgress(Place);
        if (Now.Serial == Last.Serial && Now.Time < 0.0f)
        {
            Last = FMixVoice();
        }
        Last.bEnds = true;
        Frame.Voices[Place] = Last;
    }
    Back = Shared.Exchange(Back | NewBit) & ~NewBit;
}

MSoundMixer::FProgress MSoundMixer::GetProgress(int32 Place) const
{
    const uint64 Told = Progress[Place]->Load();
    return FProgress(static_cast<uint32>(Told >> 32), LMathLibrary::BitCast<float>(static_cast<uint32>(Told)));
}

void MSoundMixer::Report(int32 Place, uint32 Serial, float Time)
{
    Progress[Place]->Store((static_cast<uint64>(Serial) << 32) | LMathLibrary::BitCast<uint32>(Time));
}

void MSoundMixer::Mix(float* Out, int32 Count)
{
    if ((Shared.Load() & NewBit) != 0)
    {
        Front = Shared.Exchange(Front) & ~NewBit;
    }
    const FMixFrame& Frame = Frames[Front];
    const int32 BusCount = LMathLibrary::Min(Frame.Buses.Num(), MostBuses);
    for (int32 First = 0; First < Count; First += BlockSize)
    {
        const int32 Part = LMathLibrary::Min(Count - First, BlockSize);
        LMemoryLibrary::Zero(Room, sizeof(Room));
        LMemoryLibrary::Zero(&Master, sizeof(Master));
        for (int32 Bus = 0; Bus < BusCount; ++Bus)
        {
            LMemoryLibrary::Zero(&Buses[Bus], sizeof(FSides));
        }
        for (int32 Place = 0; Place < Runs.Num(); ++Place)
        {
            if (Frame.Voices[Place].Serial != 0)
            {
                MixVoice(Frame, Place, Part);
            }
        }
        for (int32 Bus = 0; Bus < BusCount; ++Bus)
        {
            FSides& Sides = Buses[Bus];
            if (const FMixChain* const Chain = Frame.Buses[Bus].Chain.Get())
            {
                const FSoundBlock Block = FSoundBlock(Sides.Left, Sides.Right, Part, Rate);
                for (int32 Index = 0; Index < Chain->Effects.Num(); ++Index)
                {
                    Chain->Effects[Index].Get()->Process(Block, *Chain->Memories[Index]);
                }
            }
            const float From = BusVolumes[Bus];
            const float Step = (Frame.Buses[Bus].Volume - From) / static_cast<float>(Part);
            for (int32 Index = 0; Index < Part; ++Index)
            {
                const float Now = From + Step * static_cast<float>(Index + 1);
                Master.Left[Index] += Sides.Left[Index] * Now;
                Master.Right[Index] += Sides.Right[Index] * Now;
            }
            BusVolumes[Bus] = Frame.Buses[Bus].Volume;
        }
        MixRoom(Frame, Part);

        // What would be too loud for the speakers makes all of it softer for a moment, instead of crackling
        const float Step = (Frame.Volume - Volume) / static_cast<float>(Part);
        const float Fall = LMathLibrary::Exp(-1.0f / (LoudSeconds * Rate));
        for (int32 Index = 0; Index < Part; ++Index)
        {
            Volume += Step;
            const float Left = Master.Left[Index] * Volume;
            const float Right = Master.Right[Index] * Volume;
            Loudest = LMathLibrary::Max(Loudest * Fall, LMathLibrary::Max(LMathLibrary::Abs(Left), LMathLibrary::Abs(Right)));
            const float Fits = Loudest > MostLoud ? MostLoud / Loudest : 1.0f;
            Out[(First + Index) * 2] = Left * Fits;
            Out[(First + Index) * 2 + 1] = Right * Fits;
        }
        Volume = Frame.Volume;
    }
}

void MSoundMixer::MixVoice(const FMixFrame& Frame, int32 Place, int32 Count)
{
    const FMixVoice& Voice = Frame.Voices[Place];
    FVoiceRun& Run = Runs[Place];
    const bool bStarts = Run.Serial != Voice.Serial;
    if (bStarts)
    {
        Run.Serial = Voice.Serial;
        Run.Position = static_cast<double>(Voice.Start) * Voice.Rate;
        Run.Quiet = 0;
        Run.Volume = Voice.bRises ? 0.0f : 1.0f;
        if (Voice.bPlaced)
        {
            LMemoryLibrary::Zero(Run.Past.GetData(), static_cast<size_t>(Run.Past.Num()) * sizeof(float));
        }
    }
    else if (Run.Quiet < 0)
    {
        return;
    }
    const float Wanted = Voice.bEnds || Voice.bPaused ? 0.0f : 1.0f;
    if (Wanted == 0.0f && Run.Volume <= 0.0f)
    {
        // Held, or over
        if (Voice.bEnds)
        {
            Run.Quiet = -1;
            Report(Place, Run.Serial, -1.0f);
        }
        return;
    }

    // The samples as they were recorded, at the rate of the device
    FSides Sound;
    const float Step = Voice.Rate / Rate * Voice.Pitch;
    const bool bGoesOn = Read(Voice, Run, Step, Count, Sound);
    const float VolumeStep = (Wanted - Run.Volume) / static_cast<float>(Count);
    if (VolumeStep != 0.0f)
    {
        for (int32 Index = 0; Index < Count; ++Index)
        {
            Run.Volume += VolumeStep;
            Sound.Left[Index] *= Run.Volume;
            Sound.Right[Index] *= Run.Volume;
        }
        Run.Volume = Wanted;
    }

    FSides& Bus = Buses[LMathLibrary::Clamp(Voice.Bus, 0, MostBuses - 1)];
    int32 Tail = 0;
    if (!Voice.bPlaced)
    {
        for (int32 Side = 0; Side < 2; ++Side)
        {
            FPathRun& Ear = Run.Ears[Side];
            const float To = Side == 0 ? Voice.Ears[0].Left : Voice.Ears[1].Right;
            float& Now = Side == 0 ? Ear.Left : Ear.Right;
            Now = bStarts ? To : Now;
            const float EarStep = (To - Now) / static_cast<float>(Count);
            const float* const In = Side == 0 ? Sound.Left : Sound.Right;
            float* const Into = Side == 0 ? Bus.Left : Bus.Right;
            for (int32 Index = 0; Index < Count; ++Index)
            {
                Now += EarStep;
                Into[Index] += In[Index] * Now;
            }
        }
    }
    else
    {
        // It comes from one place, so both of its sides are one
        const int32 Mask = Run.Past.Num() - 1;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            Run.Past[(Run.Place + Index) & Mask] = (Sound.Left[Index] + Sound.Right[Index]) * 0.5f;
        }
        Run.Place = (Run.Place + Count) & Mask;
        for (int32 Side = 0; Side < 2; ++Side)
        {
            AddPath(Voice.Ears[Side], Run.Ears[Side], Run.Past, Run.Place, Count, bStarts, Bus);
        }
        for (int32 Index = 0; Index < FMixVoice::MostBounces; ++Index)
        {
            AddPath(Voice.Bounces[Index], Run.Bounces[Index], Run.Past, Run.Place, Count, bStarts, Bus);
        }
        Tail = static_cast<int32>(LongestBounce * Rate);

        // The volume of the bus is in what the room gets, as the room has none
        const float To = Voice.Room * Frame.Buses[Voice.Bus].Volume;
        Run.Room = bStarts ? To : Run.Room;
        const float RoomStep = (To - Run.Room) / static_cast<float>(Count);
        if (To > 0.0f || Run.Room > 0.0f)
        {
            const int32 From = Run.Place - Count;
            for (int32 Index = 0; Index < Count; ++Index)
            {
                Run.Room += RoomStep;
                Room[Index] += Run.Past[(From + Index) & Mask] * Run.Room;
            }
            RoomRings = static_cast<int64>((LMathLibrary::Max(Frame.Decay, LongestEcho) + 0.5f) * Rate);
        }
        Run.Room = To;
    }

    // What it left in the air is heard to its end
    Run.Quiet = bGoesOn ? 0 : Run.Quiet + Count;
    const bool bOver = !bGoesOn && Run.Quiet > Tail;
    Report(Place, Run.Serial, bOver ? -1.0f : static_cast<float>(Run.Position / Voice.Rate));
    Run.Quiet = bOver ? -1 : Run.Quiet;
}

bool MSoundMixer::Read(const FMixVoice& Voice, FVoiceRun& Run, float Step, int32 Count, FSides& Into)
{
    static constexpr float Scale = 1.0f / 32768.0f;
    const int64 Frames = Voice.Frames;
    const int32 Channels = Voice.Channels;
    const int32 Second = Channels > 1 ? 1 : 0;
    const int16* const Samples = Voice.Samples;
    double Position = Run.Position;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        if (Position >= static_cast<double>(Frames))
        {
            if (!Voice.bLoop || Frames <= 0)
            {
                LMemoryLibrary::Zero(Into.Left + Index, static_cast<size_t>(Count - Index) * sizeof(float));
                LMemoryLibrary::Zero(Into.Right + Index, static_cast<size_t>(Count - Index) * sizeof(float));
                Run.Position = static_cast<double>(Frames);
                return false;
            }
            Position -= static_cast<double>(Frames) * static_cast<double>(static_cast<int64>(Position / static_cast<double>(Frames)));
        }

        // A curve through the four samples around the place, so that another speed does not sound rough
        const int64 At = static_cast<int64>(Position);
        const float Part = static_cast<float>(Position - static_cast<double>(At));
        const auto Get = [&](int64 Which)
        {
            Which = Voice.bLoop ? (Which < 0 ? Which + Frames : Which >= Frames ? Which - Frames : Which) : LMathLibrary::Clamp<int64>(Which, 0, Frames - 1);
            return LMathLibrary::Clamp<int64>(Which, 0, Frames - 1) * Channels;
        };
        const bool bInside = At > 0 && At + 2 < Frames;
        const int64 A = bInside ? (At - 1) * Channels : Get(At - 1);
        const int64 B = At * Channels;
        const int64 C = bInside ? (At + 1) * Channels : Get(At + 1);
        const int64 D = bInside ? (At + 2) * Channels : Get(At + 2);
        const auto Blend = [Samples, A, B, C, D, Part](int32 Channel)
        {
            const float P0 = Samples[A + Channel];
            const float P1 = Samples[B + Channel];
            const float P2 = Samples[C + Channel];
            const float P3 = Samples[D + Channel];
            const float Slope = (P2 - P0) * 0.5f;
            const float Bend = P0 - 2.5f * P1 + 2.0f * P2 - 0.5f * P3;
            const float Twist = (P3 - P0) * 0.5f + 1.5f * (P1 - P2);
            return (((Twist * Part + Bend) * Part + Slope) * Part + P1) * Scale;
        };
        Into.Left[Index] = Blend(0);
        Into.Right[Index] = Second != 0 ? Blend(1) : Into.Left[Index];
        Position += Step;
    }
    Run.Position = Position;
    return Voice.bLoop || Position < static_cast<double>(Frames);
}

void MSoundMixer::AddPath(
    const FMixPath& Path, FPathRun& Run, TArrayView<const float> Past, int32 End, int32 Count, bool bStarts, FSides& Into) const
{
    const float Share = LSoundFiltersLibrary::GetShare(Path.Cutoff, Rate);
    if (bStarts)
    {
        Run = FPathRun(Path.Delay, Path.Left, Path.Right, Share);
    }
    const bool bQuiet = Run.Left + Run.Right < Silent;
    if (bQuiet && Path.Left + Path.Right < Silent)
    {
        Run.Left = Run.Right = 0.0f;
        return;
    }

    // One that has to jump falls silent first
    const bool bJumps = LMathLibrary::Abs(Path.Delay - Run.Delay) > FarDelay;
    if (bJumps && bQuiet)
    {
        Run.Delay = Path.Delay;
        Run.Kept[0] = Run.Kept[1] = 0.0f;
    }
    const bool bFalls = bJumps && !bQuiet;
    const float ToLeft = Run.Left + ((bFalls ? 0.0f : Path.Left) - Run.Left) * VolumeShare;
    const float ToRight = Run.Right + ((bFalls ? 0.0f : Path.Right) - Run.Right) * VolumeShare;
    const float ToDelay = bFalls ? Run.Delay : Run.Delay + (Path.Delay - Run.Delay) * DelayShare;
    const float Each = 1.0f / static_cast<float>(Count);
    const float LeftStep = (ToLeft - Run.Left) * Each;
    const float RightStep = (ToRight - Run.Right) * Each;
    const float DelayStep = (ToDelay - Run.Delay) * Rate * Each;
    Run.Share += (Share - Run.Share) * VolumeShare;

    // Counted back from the end of what was written, where a delay of 0 is the sample of now
    const int32 Mask = Past.Num() - 1;
    const float Longest = static_cast<float>(Past.Num() - BlockSize - 2);
    float Delay = LMathLibrary::Clamp(Run.Delay * Rate, 0.0f, Longest);
    float Left = Run.Left;
    float Right = Run.Right;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const float Whole = static_cast<float>(static_cast<int32>(Delay));
        const float Part = Delay - Whole;
        const int32 At = End - Count + Index - static_cast<int32>(Whole);
        const float Sample = Past[At & Mask] + (Past[(At - 1) & Mask] - Past[At & Mask]) * Part;
        const float Heard = LSoundFiltersLibrary::Smooth(LSoundFiltersLibrary::Smooth(Sample, Run.Share, Run.Kept[0]), Run.Share, Run.Kept[1]);
        Left += LeftStep;
        Right += RightStep;
        Into.Left[Index] += Heard * Left;
        Into.Right[Index] += Heard * Right;
        Delay += DelayStep;
    }
    Run.Left = bFalls && ToLeft + ToRight < Silent * 10.0f ? 0.0f : ToLeft;
    Run.Right = bFalls && ToLeft + ToRight < Silent * 10.0f ? 0.0f : ToRight;
    Run.Delay = ToDelay;
}

void MSoundMixer::MixRoom(const FMixFrame& Frame, int32 Count)
{
    if (RoomRings <= 0)
    {
        return;
    }
    RoomRings -= Count;
    const int32 Mask = RoomPast.Num() - 1;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        RoomPast[(RoomPlace + Index) & Mask] = Room[Index];
    }
    RoomPlace = (RoomPlace + Count) & Mask;
    for (int32 Index = 0; Index < FMixFrame::MostEchoes; ++Index)
    {
        AddPath(Frame.Echoes[Index], Echoes[Index], RoomPast, RoomPlace, Count, false, Master);
    }
    const float Step = (Frame.RoomVolume - RoomVolume) / static_cast<float>(Count);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        RoomVolume += Step;
        Room[Index] *= RoomVolume;
    }
    RoomVolume = Frame.RoomVolume;
    LReverbLibrary::Add(Room, Frame.Decay, Frame.Brightness, 1.0f, FSoundBlock(Master.Left, Master.Right, Count, Rate), RoomMemory);
}
