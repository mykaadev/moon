#include "Rendering/Library/FGoldenImages.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"

#include <toml.hpp>

#include <optional>
#include <string>

TResult<FGoldenImage> FGoldenImages::Load(FStringView FilePath)
{
    const TResult<FString> Text = FFileSystem::ReadTextFile(FilePath);
    ENGINE_RETURN_IF_ERROR(Text);
    return Parse(Text.GetValue(), FilePath);
}

TResult<FGoldenImage> FGoldenImages::Parse(FStringView Text, FStringView FilePath)
{
    const toml::parse_result Parsed = toml::parse(std::string(Text.ToStdView()), std::string(FilePath.ToStdView()));
    if (!Parsed)
    {
        return MakeError("{}:{}: {}.", FilePath, Parsed.error().source().begin.line, Parsed.error().description());
    }
    const toml::table* const Table = Parsed.table()["Golden"].as_table();
    if (Table == nullptr)
    {
        return MakeError("'{}' has no [Golden] table.", FilePath);
    }
    // Every key the file may hold
    static constexpr FStringView Keys[] = {
        "Scene", "Frames", "Width", "Height", "Exec", "NeedsConsole", "Arguments", "Tolerance", "MaxDifferentPercent", "Probes",
        "ProbeTolerance"};
    for (const auto& [Key, Node] : *Table)
    {
        const FStringView Name(Key.str().data(), static_cast<int32>(Key.str().size()));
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
    Golden.Name = FPath::GetBaseFileName(FilePath);
    Golden.ReferencePath = FPath::Combine(FPath::GetDirectory(FilePath), FString::Format("{}.png", Golden.Name));
    const std::optional<std::string> Scene = (*Table)["Scene"].value<std::string>();
    const TOptional<FAssetId> SceneId = Scene ? FAssetId::Parse(FStringView(Scene->c_str())) : TOptional<FAssetId>();
    if (!SceneId.IsSet())
    {
        return MakeError("'{}' needs Scene, the asset id of the scene to draw.", FilePath);
    }
    Golden.Scene = SceneId.GetValue();
    const int64 Frames = (*Table)["Frames"].value_or(static_cast<int64>(Golden.Frames));
    const int64 Width = (*Table)["Width"].value_or(static_cast<int64>(Golden.Width));
    const int64 Height = (*Table)["Height"].value_or(static_cast<int64>(Golden.Height));
    const int64 Tolerance = (*Table)["Tolerance"].value_or(static_cast<int64>(Golden.Tolerance));
    if (Frames <= 0 || Width < 16 || Height < 16 || Width > 8192 || Height > 8192 || Tolerance < 0 || Tolerance > 255)
    {
        return MakeError(
            "'{}': Frames must be positive, Width and Height from 16 to 8192, and Tolerance from 0 to 255.", FilePath);
    }
    Golden.Frames = static_cast<uint64>(Frames);
    Golden.Width = static_cast<int32>(Width);
    Golden.Height = static_cast<int32>(Height);
    Golden.Tolerance = static_cast<int32>(Tolerance);
    Golden.MaxDifferentPercent =
        static_cast<float>((*Table)["MaxDifferentPercent"].value_or(static_cast<double>(Golden.MaxDifferentPercent)));
    Golden.Exec = FString((*Table)["Exec"].value_or(std::string()).c_str());
    Golden.bNeedsConsole = (*Table)["NeedsConsole"].value_or(false);
    Golden.Arguments = FString((*Table)["Arguments"].value_or(std::string()).c_str());
    Golden.ProbeTolerance =
        static_cast<float>((*Table)["ProbeTolerance"].value_or(static_cast<double>(Golden.ProbeTolerance)));
    if (const toml::array* const Probes = (*Table)["Probes"].as_array())
    {
        for (const toml::node& Node : *Probes)
        {
            const toml::table* const Probe = Node.as_table();
            const toml::array* const Pixel = Probe != nullptr ? (*Probe)["Pixel"].as_array() : nullptr;
            const bool bPair = Pixel != nullptr && Pixel->size() == 2;
            const std::optional<double> Nits = Probe != nullptr ? (*Probe)["Nits"].value<double>() : std::nullopt;
            const std::optional<int64> X = bPair ? (*Pixel)[0].value<int64>() : std::nullopt;
            const std::optional<int64> Y = bPair ? (*Pixel)[1].value<int64>() : std::nullopt;
            if (!X || !Y || !Nits || *X < 0 || *Y < 0 || *X >= Width || *Y >= Height || *Nits < 0.0)
            {
                return MakeError("'{}': each probe is {{Pixel = [X, Y], Nits = N}}, with the pixel inside the picture "
                                 "and N at least 0.",
                    FilePath);
            }
            FGoldenProbe Wanted;
            Wanted.Pixel = FVector2(static_cast<float>(*X), static_cast<float>(*Y));
            Wanted.Nits = static_cast<float>(*Nits);
            Golden.Probes.Add(Wanted);
        }
    }
    return Golden;
}

TResult<FImageComparison> FGoldenImages::Compare(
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
            Largest = FMath::Max(Largest, FMath::Abs(static_cast<int32>(A[Channel]) - static_cast<int32>(B[Channel])));
        }
        Comparison.LargestDifference = FMath::Max(Comparison.LargestDifference, Largest);
        uint8* const Out = &Comparison.Difference.Pixels[Pixel * 4];
        if (Largest > Tolerance)
        {
            ++Comparison.DifferentPixels;
            const uint8 Strength = static_cast<uint8>(FMath::Clamp(128 + Largest, 0, 255));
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
