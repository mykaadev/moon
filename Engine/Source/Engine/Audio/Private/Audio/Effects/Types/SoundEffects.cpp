#include "Audio/Effects/Types/SoundEffects.h"

#include "Audio/Effects/Libraries/LReverbLibrary.h"
#include "Audio/Effects/Libraries/LSoundFiltersLibrary.h"

// The longest delay of an echo, in seconds
static constexpr float LongestEcho = 2.0f;

int32 FEchoEffect::GetMemorySize(float Rate) const
{
    // Two filters and the place where it writes come first
    return 3 + 2 * (static_cast<int32>(LongestEcho * Rate) + 1);
}

void FEchoEffect::Process(const FSoundBlock& Block, TArrayView<float> Memory) const
{
    const int32 Length = (Memory.Num() - 3) / 2;
    const int32 Back = LMathLibrary::Clamp(static_cast<int32>(Delay * Block.Rate), 1, Length - 1);
    const float Share = LSoundFiltersLibrary::GetShare(Muffle, Block.Rate);
    int32 Place = static_cast<int32>(Memory[2]);
    float* const Sides[2] = {Block.Left, Block.Right};
    for (int32 Frame = 0; Frame < Block.Count; ++Frame)
    {
        const int32 From = Place >= Back ? Place - Back : Place - Back + Length;
        for (int32 Side = 0; Side < 2; ++Side)
        {
            float* const Kept = Memory.GetData() + 3 + Side * Length;
            const float Echo = LSoundFiltersLibrary::Smooth(Kept[From], Share, Memory[Side]);
            Kept[Place] = Sides[Side][Frame] + Echo * Repeats;
            Sides[Side][Frame] += Echo * Amount;
        }
        Place = Place + 1 < Length ? Place + 1 : 0;
    }
    Memory[2] = static_cast<float>(Place);
}

int32 FReverbEffect::GetMemorySize(float Rate) const
{
    return LReverbLibrary::GetMemorySize(Rate);
}

void FReverbEffect::Process(const FSoundBlock& Block, TArrayView<float> Memory) const
{
    static constexpr int32 MostAtOnce = 256;
    float Middle[MostAtOnce];
    for (int32 First = 0; First < Block.Count; First += MostAtOnce)
    {
        FSoundBlock Part = Block;
        Part.Left += First;
        Part.Right += First;
        Part.Count = LMathLibrary::Min(Block.Count - First, MostAtOnce);
        for (int32 Frame = 0; Frame < Part.Count; ++Frame)
        {
            Middle[Frame] = (Part.Left[Frame] + Part.Right[Frame]) * 0.5f;
        }
        LReverbLibrary::Add(Middle, Decay, Brightness, Amount, Part, Memory);
    }
}

void FMuffleEffect::Process(const FSoundBlock& Block, TArrayView<float> Memory) const
{
    const float Share = LSoundFiltersLibrary::GetShare(Above, Block.Rate);
    for (int32 Frame = 0; Frame < Block.Count; ++Frame)
    {
        float& Left = Block.Left[Frame];
        float& Right = Block.Right[Frame];
        Left = LSoundFiltersLibrary::Smooth(LSoundFiltersLibrary::Smooth(Left, Share, Memory[0]), Share, Memory[1]);
        Right = LSoundFiltersLibrary::Smooth(LSoundFiltersLibrary::Smooth(Right, Share, Memory[2]), Share, Memory[3]);
    }
}

void FRadioEffect::Process(const FSoundBlock& Block, TArrayView<float> Memory) const
{
    const float High = LSoundFiltersLibrary::GetShare(Above, Block.Rate);
    const float Low = LSoundFiltersLibrary::GetShare(Below, Block.Rate);
    const float Push = 1.0f + Drive * 15.0f;
    float* const Sides[2] = {Block.Left, Block.Right};
    for (int32 Side = 0; Side < 2; ++Side)
    {
        float* const Kept = Memory.GetData() + Side * 4;
        for (int32 Frame = 0; Frame < Block.Count; ++Frame)
        {
            float Sample = Sides[Side][Frame];
            Sample -= LSoundFiltersLibrary::Smooth(Sample, Low, Kept[0]);
            Sample -= LSoundFiltersLibrary::Smooth(Sample, Low, Kept[1]);

            // What is too loud for the small speaker is cut off softly
            const float Pushed = Sample * Push;
            Sample = Pushed / (1.0f + LMathLibrary::Abs(Pushed)) / LMathLibrary::Sqrt(Push);
            Sample = LSoundFiltersLibrary::Smooth(LSoundFiltersLibrary::Smooth(Sample, High, Kept[2]), High, Kept[3]);
            Sides[Side][Frame] = Sample * 2.0f;
        }
    }
}
