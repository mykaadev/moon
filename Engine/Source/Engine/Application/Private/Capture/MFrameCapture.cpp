#include "Capture/MFrameCapture.h"

#include "Application/Data/FApplicationDesc.h"
#include "Application/MApplication.h"
#include "Application/MLoadWait.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Images/Data/FImage.h"
#include "Images/Library/FImageFile.h"
#include "Images/Library/FImages.h"
#include "Misc/Library/FSystem.h"
#include "Rendering/Library/FGoldenImages.h"
#include "Rendering/MGoldenProbes.h"
#include "Rendering/MRenderer.h"
#include "UI/MUIContext.h"

static constexpr FLogCategory LogApplication = FLogCategory("Application");

/** The frames a picture of a panel waits for the panel to come to the front */
static constexpr int32 MaxPanelWaitFrames = 3;

MFrameCapture::MFrameCapture(MApplication& InApplication, const FApplicationDesc& InDesc)
    : Application(InApplication), Desc(InDesc)
{
    if (Desc.Golden.IsSet() && !Desc.Golden->Probes.IsEmpty())
    {
        Probes = MakeUnique<MGoldenProbes>(Desc.Golden.GetValue());
    }
}

MFrameCapture::~MFrameCapture() = default;

void MFrameCapture::AddPicture(const FPictureRequest& Request, TFunction<void(TResult<void>)> OnSaved)
{
    FPicture Picture;
    Picture.Request = Request;
    Picture.OnSaved = MoveTemp(OnSaved);
    const FName Panel = FName::FromRuntime(Request.PanelId);
    if (!Request.PanelId.IsEmpty() && !Application.GetUI().IsPanelShown(Panel))
    {
        Picture.HiddenPanelId = FString(Application.GetUI().FindPanelInFrontOf(Panel).GetText());
        Application.GetUI().FocusPanel(Panel);
    }
    Pictures.Add(MoveTemp(Picture));
}

void MFrameCapture::SavePictures()
{
    // A new frame was drawn since the last read
    FrameRead.Reset();
    for (int32 Index = 0; Index < Pictures.Num();)
    {
        FPicture& Picture = Pictures[Index];

        // A panel brought to the front shows a frame or two later
        if (!Picture.Request.PanelId.IsEmpty() && !Application.GetUI().IsPanelShown(FName::FromRuntime(Picture.Request.PanelId))
            && Picture.FramesWaited < MaxPanelWaitFrames)
        {
            ++Picture.FramesWaited;
            ++Index;
            continue;
        }
        const TResult<FImage> Frame = ReadFrame();
        TResult<void> Saved = Frame.IsOk() ? SavePicture(Picture, Frame.GetValue()) : TResult<void>(Frame.GetError());
        if (Saved.IsOk())
        {
            FLog::Info(LogApplication, "Saved a picture to '{}'.", Picture.Request.Path);
        }
        else
        {
            FLog::Error(LogApplication, "{}", Saved.GetError().Message);
        }
        if (!Picture.HiddenPanelId.IsEmpty())
        {
            Application.GetUI().FocusPanel(FName::FromRuntime(Picture.HiddenPanelId));
        }
        if (Picture.OnSaved)
        {
            Picture.OnSaved(MoveTemp(Saved));
        }
        Pictures.RemoveAt(Index);
    }
}

TResult<FImage> MFrameCapture::ReadFrame()
{
    if (FrameRead.IsSet())
    {
        return FrameRead.GetValue();
    }
    TResult<FImage> Captured = Application.GetSubsystem<MRenderer>().CaptureFrame();
    ENGINE_RETURN_IF_ERROR(Captured);
    FrameRead = Captured.StealValue();
    return FrameRead.GetValue();
}

TResult<void> MFrameCapture::SavePicture(const FPicture& Picture, const FImage& Frame) const
{
    const FPictureRequest& Request = Picture.Request;
    if (const FString Folder = FPath::GetDirectory(Request.Path); !Folder.IsEmpty())
    {
        ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(Folder));
    }
    FVector2 Position = FVector2(0.0f, 0.0f);
    FVector2 Size = FVector2(static_cast<float>(Frame.Width), static_cast<float>(Frame.Height));
    if (!Request.PanelId.IsEmpty()
        && !Application.GetUI().FindPanelArea(FName::FromRuntime(Request.PanelId), Position, Size))
    {
        return MakeError("No picture of the panel '{}' was saved: it is not shown. Check its id in the Window menu.",
            Request.PanelId);
    }
    if (Request.AreaSize.IsSet())
    {
        Position += Request.AreaPosition;
        Size = Request.AreaSize.GetValue();
    }
    const TResult<FImage> Cropped = FImages::Crop(Frame, FMath::RoundToInt(Position.X), FMath::RoundToInt(Position.Y),
        FMath::RoundToInt(Size.X), FMath::RoundToInt(Size.Y));
    ENGINE_RETURN_IF_ERROR(Cropped);
    return SaveAndCompare(Request, Cropped.GetValue());
}

TResult<void> MFrameCapture::SaveAndCompare(const FPictureRequest& Picture, const FImage& Image)
{
    ENGINE_RETURN_IF_ERROR(FImageFile::SavePng(Picture.Path, Image));
    if (Picture.Reference.IsEmpty())
    {
        return {};
    }
    const TResult<FImage> Reference = FImageFile::Load(Picture.Reference);
    if (Reference.IsError())
    {
        return MakeError("There is no stored picture at '{}'. Copy '{}' there to accept it.", Picture.Reference, Picture.Path);
    }

    // As close as a golden-image test asks for unless it says otherwise
    const FGoldenImage Limits;
    const TResult<FImageComparison> Comparison =
        FGoldenImages::Compare(Image, Reference.GetValue(), Limits.Tolerance, Limits.MaxDifferentPercent);
    ENGINE_RETURN_IF_ERROR(Comparison);
    if (Comparison->bMatches)
    {
        return {};
    }
    const FString DifferencePath = FString::Format("{}.difference.png", Picture.Path);
    ENGINE_RETURN_IF_ERROR(FImageFile::SavePng(DifferencePath, Comparison->Difference));
    return MakeError("'{}' does not look like '{}': {:.3f}% of the pixels differ, more than {}%, at most by {}. The difference is at '{}'.",
        Picture.Path, Picture.Reference, Comparison->DifferentPercent, Limits.MaxDifferentPercent, Comparison->LargestDifference, DifferencePath);
}

void MFrameCapture::ReadProbes()
{
    if (Probes.IsValid())
    {
        Probes->Read(Application.GetSubsystem<MRenderer>());
    }
}

bool MFrameCapture::IsLastFrame(TOptional<MLoadWait>& LoadWait)
{
    if (!Desc.ExitAfterFrames.IsSet())
    {
        return false;
    }

    // The frames count from when the game's clock ran on after the first assets
    if (!LastFrame.IsSet())
    {
        if (LoadWait.IsSet() && !LoadWait->IsOver())
        {
            return false;
        }
        if (LoadWait.IsSet() && LoadWait->HasTimedOut() && Desc.Golden.IsSet())
        {
            Fail(FString::Format("Golden image {}: the first assets still load after {:.0f} seconds.", Desc.Golden->Name, LoadWait->GetSeconds()));
        }
        LastFrame = Desc.ExitAfterFrames.GetValue() + (LoadWait.IsSet() ? LoadWait->GetHeldFrames() : 0);

        // How many frames the assets took differs from run to run, and must not show in the picture
        Application.GetSubsystem<MRenderer>().RestartSmoothing();
    }
    if (Application.GetFrameCount() < LastFrame.GetValue())
    {
        return false;
    }
    if (!Desc.CapturesLastFrame())
    {
        return true;
    }

    // A saved frame waits for the assets with the game's clock held
    if (!bWaitedForSavedFrame)
    {
        bWaitedForSavedFrame = true;
        LoadWait.Emplace(FSystem::GetMonotonicNanoseconds());
        if (LoadWait->Update(Application.IsLoading(), FSystem::GetMonotonicNanoseconds()))
        {
            return false;
        }
    }
    if (!LoadWait->IsOver())
    {
        return false;
    }
    if (LoadWait->HasTimedOut() && Desc.Golden.IsSet())
    {
        Fail(FString::Format("Golden image {}: the assets of the saved frame still load after {:.0f} seconds.", Desc.Golden->Name, LoadWait->GetSeconds()));
    }
    if (!Probes.IsValid())
    {
        Capture();
        return true;
    }

    // The picture is captured once; then the probes are read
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
    const TResult<FImage> Captured = ReadFrame();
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
    // Keeps the captured frame so a changed look can be accepted by copying it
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
