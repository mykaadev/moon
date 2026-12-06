#include "Assets/Library/FCook.h"

#include "Assets/Library/FCookedFile.h"
#include "Assets/MAssetRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Images/Library/FImages.h"
#include "Jobs/MJobSystem.h"
#include "Meshes/Library/FGltfFile.h"

#include <bc7enc.h>
#include <cstring>

static constexpr FLogCategory LogCook{"Cook"};

TResult<FCook::FReport> FCook::CookModel(FStringView SourcePath, FStringView Directory, MJobSystem& Jobs)
{
    ENGINE_TRACE_SCOPE("Cook.Model");
    const uint64 Start = FTrace::Now();
    FReport Report{.SourcePath = FString(SourcePath)};
    const TResult<uint64> Key = FCookedFile::ReadKey(SourcePath);
    if (Key.IsError())
    {
        return Key.GetError();
    }
    const FString MeshPath = FCookedFile::GetPath(Directory, Key.GetValue(), "mesh");
    const FString ImagesPath = FCookedFile::GetPath(Directory, Key.GetValue(), "images");
    if (const TResult<TArray<uint8>> Source = FFileSystem::ReadBinaryFile(SourcePath); Source.IsOk())
    {
        Report.SourceBytes = Source.GetValue().Num();
    }
    if (FFileSystem::IsFile(MeshPath) && FFileSystem::IsFile(ImagesPath))
    {
        Report.bWasCooked = true;
        Report.Milliseconds = static_cast<double>(FTrace::Now() - Start) / 1.0e6;
        return Report;
    }

    // Read exactly as a load from the source does, then compress the images it decoded
    TResult<FMeshData> Data = FGltfFile::Load(SourcePath);
    if (Data.IsError())
    {
        return Data.GetError();
    }
    TArray<FString> Warnings;
    TResult<TArray<FImage>> Images = FGltfFile::LoadImages(SourcePath, Warnings);
    if (Images.IsError())
    {
        return Images.GetError();
    }
    for (FImage& Image : Images.GetValue())
    {
        if (Image.Width == 0 || Image.Format != EImageFormat::Rgba8)
        {
            continue;
        }
        TResult<FImage> Encoded = EncodeBc7(Image, Jobs);
        if (Encoded.IsError())
        {
            return MakeError("'{}' cannot be cooked: {}", SourcePath, Encoded.GetError().Message);
        }
        Image = Encoded.StealValue();
    }

    // Each file goes in whole or not at all, so a load never takes half of one
    const TArray<uint8> MeshBytes = FCookedFile::WriteMesh(Data.GetValue(), Key.GetValue());
    const TArray<uint8> ImageBytes = FCookedFile::WriteImages(Images.GetValue(), Warnings, Key.GetValue());
    if (const TResult<void> Made = FFileSystem::CreateDirectories(FPath::GetDirectory(MeshPath)); Made.IsError())
    {
        return Made.GetError();
    }
    if (const TResult<void> Written = FFileSystem::WriteBinaryFile(MeshPath, MeshBytes); Written.IsError())
    {
        return Written.GetError();
    }
    if (const TResult<void> Written = FFileSystem::WriteBinaryFile(ImagesPath, ImageBytes); Written.IsError())
    {
        return Written.GetError();
    }
    Report.CookedBytes = MeshBytes.Num() + ImageBytes.Num();
    Report.Milliseconds = static_cast<double>(FTrace::Now() - Start) / 1.0e6;
    return Report;
}

TResult<TArray<FCook::FReport>> FCook::CookProject(const MAssetRegistry& Assets, MJobSystem& Jobs)
{
    const FString Directory = FCookedFile::GetDirectory(Assets.GetContentDirectory());
    TArray<FReport> Reports;
    for (const FAssetEntry& Entry : Assets.GetEntries())
    {
        if (Entry.Type != EAssetType::Mesh || !FCookedFile::CanCook(Entry.SourcePath))
        {
            continue;
        }
        TResult<FReport> Report = CookModel(Entry.SourcePath, Directory, Jobs);
        if (Report.IsError())
        {
            return Report.GetError();
        }
        FLog::Info(LogCook, "{}", Describe(Report.GetValue()));
        Reports.Add(Report.StealValue());
    }
    return Reports;
}

TResult<FImage> FCook::EncodeBc7(const FImage& Image, MJobSystem& Jobs)
{
    ENGINE_TRACE_SCOPE("Cook.EncodeBc7");
    if (Image.Format != EImageFormat::Rgba8 || Image.Width <= 0 || Image.Height <= 0 || Image.MipCount < 1 || Image.Pixels.Num() != FImages::GetByteCount(Image.Width, Image.Height, Image.MipCount))
    {
        return MakeError("only whole RGBA images can be compressed, not a {} image of {}x{} with {} sizes in {} bytes", FImages::GetFormatName(Image.Format), Image.Width, Image.Height, Image.MipCount, Image.Pixels.Num());
    }

    // The encoder's tables are made once, before any worker uses them
    static const bool bReady = []
    {
        bc7enc_compress_block_init();
        return true;
    }();
    (void)bReady;
    bc7enc_compress_block_params Params;
    bc7enc_compress_block_params_init(&Params);
    if (!Image.bSrgb)
    {
        bc7enc_compress_block_params_init_linear_weights(&Params);
    }
    Params.m_uber_level = 0;

    FImage Encoded{.Width = Image.Width, .Height = Image.Height, .MipCount = Image.MipCount, .bSrgb = Image.bSrgb, .Format = EImageFormat::Bc7, .Pixels = {}};
    Encoded.Pixels.SetNum(static_cast<int32>(FImages::GetByteCount(Image.Width, Image.Height, Image.MipCount, EImageFormat::Bc7)));
    int64 From = 0;
    int64 To = 0;
    for (int32 Mip = 0; Mip < Image.MipCount; ++Mip)
    {
        const int32 Width = FMath::Max(1, Image.Width >> Mip);
        const int32 Height = FMath::Max(1, Image.Height >> Mip);
        const int32 BlocksX = (Width + 3) / 4;
        const int32 BlocksY = (Height + 3) / 4;
        const uint8* const Pixels = Image.Pixels.GetData() + From;
        uint8* const Blocks = Encoded.Pixels.GetData() + To;

        // A row of blocks a batch; a block past the edge of a small size repeats its last pixels
        Jobs.ParallelFor(BlocksY, 4, [&](int32 Begin, int32 End, int32)
        {
            uint8 Block[16 * 4];
            for (int32 BlockY = Begin; BlockY < End; ++BlockY)
            {
                for (int32 BlockX = 0; BlockX < BlocksX; ++BlockX)
                {
                    for (int32 Pixel = 0; Pixel < 16; ++Pixel)
                    {
                        const int32 X = FMath::Min(BlockX * 4 + Pixel % 4, Width - 1);
                        const int32 Y = FMath::Min(BlockY * 4 + Pixel / 4, Height - 1);
                        std::memcpy(Block + Pixel * 4, Pixels + (static_cast<int64>(Y) * Width + X) * 4, 4);
                    }
                    bc7enc_compress_block(Blocks + (static_cast<int64>(BlockY) * BlocksX + BlockX) * 16, Block, &Params);
                }
            }
        });
        From += static_cast<int64>(Width) * Height * 4;
        To += static_cast<int64>(BlocksX) * BlocksY * 16;
    }
    return Encoded;
}

FString FCook::Describe(const FReport& Report)
{
    const FString Name = FPath::GetFileName(Report.SourcePath);
    if (Report.bWasCooked)
    {
        return FString::Format("{}: already cooked ({:.0f} ms)", Name, Report.Milliseconds);
    }
    return FString::Format("{}: {:.2f} MB cooked to {:.2f} MB in {:.0f} ms", Name, static_cast<double>(Report.SourceBytes) / 1048576.0, static_cast<double>(Report.CookedBytes) / 1048576.0, Report.Milliseconds);
}
