#include "DeveloperTools/MFrameCapture.h"

#include "Application/Data/FApplicationDesc.h"
#include "Application/MApplication.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Images/Library/FImageFile.h"
#include "Platform/Library/FPlatformTime.h"
#include "Rendering/Library/FGoldenImages.h"
#include "Rendering/MGoldenProbes.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MRenderer.h"

static constexpr FLogCategory LogApplication{"Application"};

MFrameCapture::MFrameCapture(MApplication& InApplication, const FApplicationDesc& InDesc)
    : Application(InApplication), Desc(InDesc)
{
    if (Desc.Golden.IsSet() && !Desc.Golden->Probes.IsEmpty())
    {
        Probes = MakeUnique<MGoldenProbes>(Desc.Golden.GetValue());
    }
}

MFrameCapture::~MFrameCapture() = default;

void MFrameCapture::ReadProbes()
{
    if (Probes.IsValid())
    {
        Probes->Read(Application.GetRenderer());
    }
}

bool MFrameCapture::IsLastFrame()
{
    const bool bLastFrame = Desc.ExitAfterFrames.IsSet() && Application.GetFrameCount() >= Desc.ExitAfterFrames.GetValue();
    if (!bLastFrame || !Desc.CapturesLastFrame())
    {
        return bLastFrame;
    }

    // A saved frame waits for the assets, up to some frames more, so it is the same on every run
    if (Application.GetRenderAssets().IsLoading())
    {
        const uint64 Now = FPlatformTime::GetNanoseconds();
        if (WaitStartNanoseconds == 0)
        {
            WaitStartNanoseconds = Now;
        }
        if (Now - WaitStartNanoseconds < MaxWaitNanoseconds)
        {
            return false;
        }
        FLog::Warning(LogApplication, "The assets still load after {} seconds; the frame is saved without them.", MaxWaitNanoseconds / 1'000'000'000);
    }
    if (WaitStartNanoseconds != 0)
    {
        FLog::Info(LogApplication, "The saved frame waited {:.2f} seconds for the assets to load.", FPlatformTime::GetSecondsSince(WaitStartNanoseconds));
    }
    if (!Probes.IsValid())
    {
        Capture();
        return true;
    }

    // The picture is captured once; then the probes are read, each a frame or two after it is asked for
    if (!Probes->HasStarted())
    {
        Capture();
    }
    const EGoldenProbes State = Probes->Update(Application.GetFrameCount());
    if (State == EGoldenProbes::Failed)
    {
        Application.RequestExit(1);
    }
    return State != EGoldenProbes::Reading;
}

void MFrameCapture::Capture()
{
    const TResult<FImage> Captured = Application.GetRenderer().CaptureFrame();
    if (Captured.IsError())
    {
        Fail(Captured.GetError().Message);
        return;
    }
    if (!Desc.ScreenshotPath.IsEmpty())
    {
        if (const TResult<void> Saved = FImageFile::SavePng(Desc.ScreenshotPath, Captured.GetValue()); Saved.IsError())
        {
            Fail(Saved.GetError().Message);
        }
        else
        {
            FLog::Info(LogApplication, "Saved the last frame to '{}'.", Desc.ScreenshotPath);
        }
    }
    if (Desc.Golden.IsSet())
    {
        CompareWithGolden(Captured.GetValue());
    }
}

void MFrameCapture::CompareWithGolden(const FImage& Frame)
{
    // The captured frame is kept beside the difference, so a changed look can be accepted by copying it over the stored picture
    const FGoldenImage& Golden = Desc.Golden.GetValue();
    const FString ActualPath = FPath::Combine(Desc.GoldenOutputDirectory, FString::Format("{}.actual.png", Golden.Name));
    const FString DifferencePath = FPath::Combine(Desc.GoldenOutputDirectory, FString::Format("{}.difference.png", Golden.Name));
    if (const TResult<void> Created = FFileSystem::CreateDirectories(Desc.GoldenOutputDirectory); Created.IsError())
    {
        Fail(Created.GetError().Message);
    }
    else if (const TResult<void> Saved = FImageFile::SavePng(ActualPath, Frame); Saved.IsError())
    {
        Fail(Saved.GetError().Message);
    }
    const TResult<FImage> Reference = FImageFile::Load(Golden.ReferencePath);
    if (Reference.IsError())
    {
        Fail(FString::Format("Golden image {}: there is no stored picture at '{}'. The frame is at '{}'; copy it there to accept it.", Golden.Name, Golden.ReferencePath, ActualPath));
        return;
    }
    const TResult<FImageComparison> Comparison = FGoldenImages::Compare(Frame, Reference.GetValue(), Golden.Tolerance, Golden.MaxDifferentPercent);
    if (Comparison.IsError())
    {
        Fail(FString::Format("Golden image {}: {}", Golden.Name, Comparison.GetError().Message));
        return;
    }
    if (Comparison->bMatches)
    {
        FLog::Info(LogApplication, "Golden image {} matches: {:.3f}% of the pixels differ, at most by {}.", Golden.Name, Comparison->DifferentPercent, Comparison->LargestDifference);
        return;
    }
    if (const TResult<void> Saved = FImageFile::SavePng(DifferencePath, Comparison->Difference); Saved.IsError())
    {
        Fail(Saved.GetError().Message);
    }
    Fail(FString::Format("Golden image {} does not match: {:.3f}% of the pixels differ, more than {}%, at most by {}. The frame is at '{}' and the difference at '{}'.", Golden.Name,
        Comparison->DifferentPercent, Golden.MaxDifferentPercent, Comparison->LargestDifference, ActualPath, DifferencePath));
}

void MFrameCapture::Fail(FStringView Message)
{
    FLog::Error(LogApplication, "{}", Message);
    Application.RequestExit(1);
}
