#include "Rendering/Libraries/LGoldenImagesLibrary.h"

#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Toml/Types/FTomlNode.h"

TResult<FGoldenImage> LGoldenImagesLibrary::Load(FStringView FilePath)
{
    const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(FilePath);
    ENGINE_RETURN_IF_ERROR(Text);
    return Parse(Text.GetValue(), FilePath);
}

TResult<FGoldenImage> LGoldenImagesLibrary::Parse(FStringView Text, FStringView FilePath)
{
    const TResult<FTomlNode> Parsed = FTomlNode::Parse(Text, FilePath);
    ENGINE_RETURN_IF_ERROR(Parsed);
    const FTomlNode Table = (*Parsed)["Golden"];
    if (!Table.IsTable())
    {
        return MakeError("'{}' has no [Golden] table.", FilePath);
    }
    // Every key the file may hold
    static constexpr FStringView Keys[] = {
        "Scene", "Frames", "Width", "Height", "Exec", "NeedsConsole", "Arguments", "Tolerance", "MaxDifferentPercent", "Probes",
        "ProbeTolerance"};
    for (const FString& Name : Table.GetKeys())
    {
        bool bKnown = false;
        for (const FStringView Candidate : Keys)
        {
            bKnown = bKnown || Candidate == Name;
        }
        if (!bKnown)
        {
            return MakeError("'{}' has the unknown key '{}'. A golden-image test takes Scene, Frames, Width, Height, "
                             "Exec, NeedsConsole, Arguments, Tolerance, MaxDifferentPercent, Probes and ProbeTolerance.",
                FilePath, Name);
        }
    }

    FGoldenImage Golden;
    Golden.Name = LPathLibrary::GetBaseFileName(FilePath);
    Golden.ReferencePath = LPathLibrary::Combine(LPathLibrary::GetDirectory(FilePath), FString::Format("{}.png", Golden.Name));
    const TOptional<FAssetId> SceneId = FAssetId::Parse(Table["Scene"].GetString().Get(FString()));
    if (!SceneId.IsSet())
    {
        return MakeError("'{}' needs Scene, the asset id of the scene to draw.", FilePath);
    }
    Golden.Scene = SceneId.GetValue();

    // A value that is not a whole number reads as -1, which none of the keys takes
    const auto ReadWhole = [&Table](FStringView Key, int64 Default)
    {
        const FTomlNode Node = Table[Key];
        return Node.IsValid() ? Node.GetInteger().Get(-1) : Default;
    };
    const int64 Frames = ReadWhole("Frames", static_cast<int64>(Golden.Frames));
    const int64 Width = ReadWhole("Width", Golden.Width);
    const int64 Height = ReadWhole("Height", Golden.Height);
    const int64 Tolerance = ReadWhole("Tolerance", Golden.Tolerance);
    if (Frames <= 0 || Width < 16 || Height < 16 || Width > 8192 || Height > 8192 || Tolerance < 0 || Tolerance > 255)
    {
        return MakeError("'{}': Frames must be positive, Width and Height from 16 to 8192, and Tolerance from 0 to 255, "
                         "all whole numbers without a point.",
            FilePath);
    }
    Golden.Frames = static_cast<uint64>(Frames);
    Golden.Width = static_cast<int32>(Width);
    Golden.Height = static_cast<int32>(Height);
    Golden.Tolerance = static_cast<int32>(Tolerance);
    Golden.MaxDifferentPercent = Table["MaxDifferentPercent"].GetFloat().Get(Golden.MaxDifferentPercent);
    Golden.Exec = Table["Exec"].GetString().Get(FString());
    Golden.bNeedsConsole = Table["NeedsConsole"].GetBool().Get(false);
    Golden.Arguments = Table["Arguments"].GetString().Get(FString());
    Golden.ProbeTolerance = Table["ProbeTolerance"].GetFloat().Get(Golden.ProbeTolerance);
    for (const FTomlNode& Probe : Table["Probes"].GetItems())
    {
        const TArray<FTomlNode> Pixel = Probe["Pixel"].GetItems();
        const int64 X = Pixel.Num() == 2 ? Pixel[0].GetInteger().Get(-1) : -1;
        const int64 Y = Pixel.Num() == 2 ? Pixel[1].GetInteger().Get(-1) : -1;
        const float Nits = Probe["Nits"].GetFloat().Get(-1.0f);
        if (X < 0 || Y < 0 || X >= Width || Y >= Height || Nits < 0.0f)
        {
            return MakeError("'{}': each probe is {{Pixel = [X, Y], Nits = N}}, with the pixel inside the picture "
                             "and N at least 0.",
                FilePath);
        }
        FGoldenProbe Wanted;
        Wanted.Pixel = FVector2(static_cast<float>(X), static_cast<float>(Y));
        Wanted.Nits = Nits;
        Golden.Probes.Add(Wanted);
    }
    return Golden;
}

TResult<FImageComparison> LGoldenImagesLibrary::Compare(
    const FImage& Actual, const FImage& Reference, int32 Tolerance, float MaxDifferentPercent)
{
    if (Actual.Format != EImageFormat::Rgba8 || Reference.Format != EImageFormat::Rgba8)
    {
        return MakeError("Pictures are compared as RGBA8 pixels, not as blocks.");
    }
    if (Actual.Width != Reference.Width || Actual.Height != Reference.Height)
    {
        return MakeError("The picture is {}x{} but the stored one is {}x{}.", Actual.Width, Actual.Height,
            Reference.Width, Reference.Height);
    }
    const int32 Count = Actual.Width * Actual.Height;
    if (Actual.Pixels.Num() != Count * 4 || Reference.Pixels.Num() != Count * 4)
    {
        return MakeError("A picture's pixels do not match its size.");
    }

    FImageComparison Comparison;
    Comparison.Difference.Width = Actual.Width;
    Comparison.Difference.Height = Actual.Height;
    Comparison.Difference.Pixels.SetNum(Count * 4);
    for (int32 Pixel = 0; Pixel < Count; ++Pixel)
    {
        const uint8* const A = &Actual.Pixels[Pixel * 4];
        const uint8* const B = &Reference.Pixels[Pixel * 4];
        int32 Largest = 0;
        for (int32 Channel = 0; Channel < 3; ++Channel)
        {
            Largest = LMathLibrary::Max(Largest, LMathLibrary::Abs(static_cast<int32>(A[Channel]) - static_cast<int32>(B[Channel])));
        }
        Comparison.LargestDifference = LMathLibrary::Max(Comparison.LargestDifference, Largest);
        uint8* const Out = &Comparison.Difference.Pixels[Pixel * 4];
        if (Largest > Tolerance)
        {
            ++Comparison.DifferentPixels;
            const uint8 Strength = static_cast<uint8>(LMathLibrary::Clamp(128 + Largest, 0, 255));
            Out[0] = Strength;
            Out[1] = 0;
            Out[2] = 0;
        }
        else
        {
            const uint8 Gray = static_cast<uint8>(
                (static_cast<int32>(B[0]) + static_cast<int32>(B[1]) + static_cast<int32>(B[2])) / 12);
            Out[0] = Gray;
            Out[1] = Gray;
            Out[2] = Gray;
        }
        Out[3] = 255;
    }
    Comparison.DifferentPercent =
        Count > 0 ? 100.0f * static_cast<float>(Comparison.DifferentPixels) / static_cast<float>(Count) : 0.0f;
    Comparison.bMatches = Comparison.DifferentPercent <= MaxDifferentPercent;
    return Comparison;
}
