#include "AssetImport/Library/FCook.h"

#include "Assets/Library/FAssetFile.h"
#include "Assets/Library/FCookedFile.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Images/Library/FImages.h"
#include "Jobs/MJobSystem.h"
#include "Meshes/Library/FGltfFile.h"
#include "Misc/Library/FMemory.h"
#include "Partition/Library/FMeshClusters.h"

#include <bc7enc.h>

TResult<FCook::FReport> FCook::CookModel(FStringView SourcePath, FStringView Directory, MJobSystem& Jobs)
{
    ENGINE_TRACE_SCOPE("Cook.Model");
    const uint64 Start = FTrace::Now();
    FReport Report;
    Report.SourcePath = FString(SourcePath);
    TArray<uint8> Source;
    const TResult<uint64> Key = FCookedFile::ReadKey(SourcePath, &Source);
    ENGINE_RETURN_IF_ERROR(Key);
    Report.SourceBytes = Source.Num();
    const FString MeshPath = FCookedFile::GetPath(Directory, Key.GetValue(), "mesh");
    const FString ImagesPath = FCookedFile::GetPath(Directory, Key.GetValue(), "images");
    if (IsUpToDate(MeshPath, ImagesPath, Key.GetValue()))
    {
        Report.bUpToDate = true;
        Report.Milliseconds = static_cast<double>(FTrace::Now() - Start) / 1.0e6;
        return Report;
    }

    // Read exactly as a load from the source does, then compress the images it decoded
    const FMeshImportSettings Settings = FAssetFile::LoadMetaOf(SourcePath).MeshImport;
    TResult<FMeshData> Data = FGltfFile::Load(SourcePath, Settings.Scale);
    ENGINE_RETURN_IF_ERROR(Data);
    if (Settings.bSelene)
    {
        ENGINE_TRACE_SCOPE("Cook.Clusters");
        FMeshClusters::Cut(Data.GetValue(), &Jobs);
        Report.Clusters = Data.GetValue().Clusters.Num();
    }
    TArray<FString> Warnings;
    TResult<TArray<FImage>> Images = FGltfFile::LoadImages(SourcePath, Data.GetValue().Images, Warnings);
    ENGINE_RETURN_IF_ERROR(Images);
    ENGINE_RETURN_IF_ERROR(CompressImages(Images.GetValue(), SourcePath, Jobs));

    // Each file goes in whole or not at all, so a load never takes half of one
    const TArray<uint8> MeshBytes = FCookedFile::WriteMesh(Data.GetValue(), Key.GetValue());
    const TArray<uint8> ImageBytes = FCookedFile::WriteImages(Images.GetValue(), Warnings, Key.GetValue());
    ENGINE_RETURN_IF_ERROR(FFileSystem::WriteBinaryFile(MeshPath, MeshBytes));
    ENGINE_RETURN_IF_ERROR(FFileSystem::WriteBinaryFile(ImagesPath, ImageBytes));
    Report.CookedBytes = MeshBytes.Num() + ImageBytes.Num();
    Report.Milliseconds = static_cast<double>(FTrace::Now() - Start) / 1.0e6;
    return Report;
}

TResult<FImage> FCook::EncodeBc7(const FImage& Image, MJobSystem& Jobs)
{
    ENGINE_TRACE_SCOPE("Cook.EncodeBc7");
    if (Image.Format != EImageFormat::Rgba8 || Image.Width <= 0 || Image.Height <= 0 || Image.MipCount < 1
        || Image.Pixels.Num() != FImages::GetByteCount(Image.Width, Image.Height, Image.MipCount))
    {
        return MakeError("only whole RGBA images can be compressed, not a {} image of {}x{} with {} sizes in {} bytes",
            FImages::GetFormatName(Image.Format), Image.Width, Image.Height, Image.MipCount, Image.Pixels.Num());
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
    Params.m_uber_level = FCookedFile::Bc7Level;

    FImage Encoded;
    Encoded.Width = Image.Width;
    Encoded.Height = Image.Height;
    Encoded.MipCount = Image.MipCount;
    Encoded.bSrgb = Image.bSrgb;
    Encoded.Format = EImageFormat::Bc7;
    Encoded.Pixels.SetNum(
        static_cast<int32>(FImages::GetByteCount(Image.Width, Image.Height, Image.MipCount, EImageFormat::Bc7)));
    int64 From = 0;
    int64 To = 0;
    for (int32 Mip = 0; Mip < Image.MipCount; ++Mip)
    {
        const int32 Width = FMath::Max(1, Image.Width >> Mip);
        const int32 Height = FMath::Max(1, Image.Height >> Mip);
        EncodeMip(Image.Pixels.GetData() + From, Width, Height, Encoded.Pixels.GetData() + To, Params, Jobs);
        From += static_cast<int64>(Width) * Height * 4;
        To += static_cast<int64>((Width + 3) / 4) * ((Height + 3) / 4) * 16;
    }
    return Encoded;
}

TResult<void> FCook::CompressImages(TArray<FImage>& Images, FStringView SourcePath, MJobSystem& Jobs)
{
    for (FImage& Image : Images)
    {
        if (Image.Width == 0 || Image.Format != EImageFormat::Rgba8)
        {
            continue;
        }
        TResult<FImage> Encoded = EncodeBc7(Image, Jobs);
        if (Encoded.IsError())
        {
            return MakeError("'{}' cannot be prepared for fast loading: {}", SourcePath, Encoded.GetError().Message);
        }
        Image = Encoded.StealValue();
    }
    return {};
}

void FCook::EncodeMip(const uint8* Pixels, int32 Width, int32 Height, uint8* Blocks,
    const bc7enc_compress_block_params& Params, MJobSystem& Jobs)
{
    // A row of blocks a batch; a block past the edge of a small size repeats its last pixels
    const int32 BlocksX = (Width + 3) / 4;
    const int32 BlocksY = (Height + 3) / 4;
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
                    FMemory::Copy(Block + Pixel * 4, Pixels + (static_cast<int64>(Y) * Width + X) * 4, 4);
                }
                uint8* const Target = Blocks + (static_cast<int64>(BlockY) * BlocksX + BlockX) * 16;
                bc7enc_compress_block(Target, Block, &Params);
            }
        }
    });
}

FString FCook::Describe(const FReport& Report)
{
    const FString Name = FPath::GetBaseFileName(Report.SourcePath);
    if (Report.bUpToDate)
    {
        return FString::Format("{}: up to date ({:.0f} ms)", Name, Report.Milliseconds);
    }
    const FString Clusters = Report.Clusters > 0 ? FString::Format(", in {} clusters", Report.Clusters) : FString();
    return FString::Format("{}: {:.2f} MB cooked to {:.2f} MB in {:.0f} ms{}", Name,
        static_cast<double>(Report.SourceBytes) / 1048576.0, static_cast<double>(Report.CookedBytes) / 1048576.0,
        Report.Milliseconds, Clusters);
}

bool FCook::IsUpToDate(FStringView MeshPath, FStringView ImagesPath, uint64 Key)
{
    // Both files must read back whole, so a damaged one is cooked again
    const TResult<TArray<uint8>> MeshBytes = FFileSystem::ReadBinaryFile(MeshPath);
    if (MeshBytes.IsError())
    {
        return false;
    }
    const TResult<TArray<uint8>> ImageBytes = FFileSystem::ReadBinaryFile(ImagesPath);
    if (ImageBytes.IsError())
    {
        return false;
    }
    TArray<FString> Warnings;
    return FCookedFile::ReadMesh(MeshBytes.GetValue(), Key).IsOk()
        && FCookedFile::ReadImages(ImageBytes.GetValue(), Key, Warnings).IsOk();
}
