#include "Application/Capture/Objects/MFrameCapture.h"

#include "Application/Objects/MApplication.h"
#include "Application/Objects/MLoadWait.h"
#include "Application/Types/FApplicationDesc.h"
#include "Assets/Images/Libraries/LImageFileLibrary.h"
#include "Assets/Images/Libraries/LImagesLibrary.h"
#include "Assets/Images/Types/FImage.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Rendering/Libraries/LGoldenImagesLibrary.h"
#include "Rendering/Objects/MGoldenProbes.h"
#include "Rendering/Objects/MRenderer.h"
#include "UI/Objects/MUIContext.h"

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

void MFrameCapture::AddPicture(const FPictureRequest& Request, TFunction<void(TResult<FImage>)> OnTaken)
{
    FPicture Picture;
    Picture.Request = Request;
    Picture.OnTaken = MoveTemp(OnTaken);
    const FName Panel = FName::FromRuntime(Request.PanelId);
    if (!Request.PanelId.IsEmpty() && !Application.GetUI().IsPanelShown(Panel))
    {
        Picture.HiddenPanelId = FString(Application.GetUI().FindPanelInFrontOf(Panel).GetText());
        Application.GetUI().FocusPanel(Panel);
    }
    Pictures.Add(MoveTemp(Picture));
}

void MFrameCapture::TakePictures()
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
        TResult<FImage> Taken = Frame.IsOk() ? CutPicture(Picture.Request, *Frame) : TResult<FImage>(Frame.GetError());
        if (!Picture.HiddenPanelId.IsEmpty())
        {
            Application.GetUI().FocusPanel(FName::FromRuntime(Picture.HiddenPanelId));
        }

        // What gets the picture may ask for another one
        const TFunction<void(TResult<FImage>)> OnTaken = MoveTemp(Picture.OnTaken);
        Pictures.RemoveAt(Index);
        OnTaken(MoveTemp(Taken));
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

TResult<FImage> MFrameCapture::CutPicture(const FPictureRequest& Request, const FImage& Frame) const
{
    FVector2 Position = FVector2(0.0f, 0.0f);
    FVector2 Size = FVector2(static_cast<float>(Frame.Width), static_cast<float>(Frame.Height));
    if (!Request.PanelId.IsEmpty()
        && !Application.GetUI().FindPanelArea(FName::FromRuntime(Request.PanelId), Position, Size))
    {
        return MakeError("There is no picture of the panel '{}': it is not shown. Check its id in the Window menu.",
            Request.PanelId);
    }
    if (Request.AreaSize.IsSet())
    {
        Position += Request.AreaPosition;
        Size = Request.AreaSize.GetValue();
    }
    return LImagesLibrary::Crop(Frame, LMathLibrary::RoundToInt(Position.X), LMathLibrary::RoundToInt(Position.Y),
        LMathLibrary::RoundToInt(Size.X), LMathLibrary::RoundToInt(Size.Y));
}

TResult<void> MFrameCapture::SavePicture(const FPictureRequest& Picture, const FImage& Image)
{
    if (const FString Folder = LPathLibrary::GetDirectory(Picture.Path); !Folder.IsEmpty())
    {
        ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::CreateDirectories(Folder));
    }
    ENGINE_RETURN_IF_ERROR(LImageFileLibrary::SavePng(Picture.Path, Image));
    if (Picture.Reference.IsEmpty())
    {
        return {};
    }
    const TResult<FImage> Reference = LImageFileLibrary::Load(Picture.Reference);
    if (Reference.IsError())
    {
        return MakeError("There is no stored picture at '{}'. Copy '{}' there to accept it.", Picture.Reference, Picture.Path);
    }

    // As close as a golden-image test asks for unless it says otherwise
    const FGoldenImage Limits;
    const TResult<FImageComparison> Comparison =
        LGoldenImagesLibrary::Compare(Image, Reference.GetValue(), Limits.Tolerance, Limits.MaxDifferentPercent);
    ENGINE_RETURN_IF_ERROR(Comparison);
    if (Comparison->bMatches)
    {
        return {};
    }
    const FString DifferencePath = FString::Format("{}.difference.png", Picture.Path);
    ENGINE_RETURN_IF_ERROR(LImageFileLibrary::SavePng(DifferencePath, Comparison->Difference));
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
        LoadWait.Emplace(LSystemLibrary::GetMonotonicNanoseconds());
        if (LoadWait->Update(Application.IsLoading(), LSystemLibrary::GetMonotonicNanoseconds()))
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
        if (const TResult<void> Saved = LImageFileLibrary::SavePng(Desc.ScreenshotPath, Captured.GetValue()); Saved.IsError())
        {
            Fail(Saved.GetError().Message);
        }
        else
        {
            LLogLibrary::Info(LogApplication, "Saved the last frame to '{}'.", Desc.ScreenshotPath);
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
    const FString ActualPath = LPathLibrary::Combine(Desc.GoldenOutputDirectory, FString::Format("{}.actual.png", Golden.Name));
    const FString DifferencePath = LPathLibrary::Combine(Desc.GoldenOutputDirectory, FString::Format("{}.difference.png", Golden.Name));
    if (const TResult<void> Created = LFileSystemLibrary::CreateDirectories(Desc.GoldenOutputDirectory); Created.IsError())
    {
        Fail(Created.GetError().Message);
    }
    else if (const TResult<void> Saved = LImageFileLibrary::SavePng(ActualPath, Frame); Saved.IsError())
    {
        Fail(Saved.GetError().Message);
    }
    const TResult<FImage> Reference = LImageFileLibrary::Load(Golden.ReferencePath);
    if (Reference.IsError())
    {
        Fail(FString::Format("Golden image {}: there is no stored picture at '{}'. The frame is at '{}'; copy it there to accept it.", Golden.Name, Golden.ReferencePath, ActualPath));
        return;
    }
    const TResult<FImageComparison> Comparison = LGoldenImagesLibrary::Compare(Frame, Reference.GetValue(), Golden.Tolerance, Golden.MaxDifferentPercent);
    if (Comparison.IsError())
    {
        Fail(FString::Format("Golden image {}: {}", Golden.Name, Comparison.GetError().Message));
        return;
    }
    if (Comparison->bMatches)
    {
        LLogLibrary::Info(LogApplication, "Golden image {} matches: {:.3f}% of the pixels differ, at most by {}.", Golden.Name, Comparison->DifferentPercent, Comparison->LargestDifference);
        return;
    }
    if (const TResult<void> Saved = LImageFileLibrary::SavePng(DifferencePath, Comparison->Difference); Saved.IsError())
    {
        Fail(Saved.GetError().Message);
    }
    Fail(FString::Format("Golden image {} does not match: {:.3f}% of the pixels differ, more than {}%, at most by {}. The frame is at '{}' and the difference at '{}'.", Golden.Name,
        Comparison->DifferentPercent, Golden.MaxDifferentPercent, Comparison->LargestDifference, ActualPath, DifferencePath));
}

void MFrameCapture::Fail(FStringView Message)
{
    LLogLibrary::Error(LogApplication, "{}", Message);
    Application.RequestExit(1);
}
