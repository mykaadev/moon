#include "Editor/Builds/Tools/MShareGameTool.h"

#include "Application/Objects/MApplication.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Editor/Builds/Libraries/LEditorBuildsLibrary.h"
#include "Editor/Builds/Libraries/LShareGameLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/Thumbnails/Libraries/LAssetThumbnailsLibrary.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"

// The side of the game's icon, in UI pixels
static constexpr float IconSize = 40.0f;

MShareGameTool::MShareGameTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FUIPanelDesc Panel(FEditorPanels::ShareGame, "Zip Project");
    Panel.Group = FUIPanelGroups::Editor;
    Panel.Icon = EUIIcon::Package;
    Panel.DefaultSize = FVector2(720.0f, 380.0f);
    Panel.Draw = [this]()
    {
        Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

void MShareGameTool::Draw()
{
    // The project file changes rarely, so the disk is asked once a second
    if (const double Now = Editor.GetApplication().GetRunSeconds(); Now >= NextReadSeconds)
    {
        NextReadSeconds = Now + 1.0;
        LShareGameLibrary::ReadProject(View, Editor);
    }
    LShareGameLibrary::ReadBuild(View, Editor);
    DrawGame();
    LUILibrary::Space(8.0f);
    DrawSteps(View.Steps);
    DrawErrors();
    LUILibrary::Space(8.0f);
    LUILibrary::CommandLine(View.CommandLine);
}

void MShareGameTool::DrawGame()
{
    if (const TSharedPtr<ATextureAsset> Icon = View.Icon.IsValid() ? LAssetThumbnailsLibrary::FindPicture(Editor, View.Icon) : nullptr; Icon.IsValid())
    {
        LUILibrary::Image(Icon->GetUITextureId(), FVector2(LUILibrary::Scaled(IconSize), LUILibrary::Scaled(IconSize)));
        LUILibrary::SameLine(10.0f);
    }
    LUILibrary::BeginGroup();
    LUILibrary::Heading(View.Title);
    LUILibrary::Text(View.Facts, EUITone::Faint);
    LUILibrary::EndGroup();

    // The buttons stand at the right edge
    const FStringView Main = View.bBuilding ? FStringView("Cancel Build") : FStringView("Zip Project");
    const float Gap = LUILibrary::GetItemSpacing().X;
    LUILibrary::SameLine();
    LUILibrary::AlignRight(LUILibrary::GetButtonWidth("Edit Name & Icon") + LUILibrary::GetButtonWidth("Show Zip") + LUILibrary::GetButtonWidth(Main) + Gap * 2.0f);
    if (LUILibrary::Button("Edit Name & Icon", EUIButton::Ghost))
    {
        Run("settings.open --section=General");
    }
    LUILibrary::Tooltip("Opens Settings > General.");
    LUILibrary::SameLine();
    {
        const MUIDisabledScope Disabled(!View.bShared || View.bBuilding);
        if (LUILibrary::Button("Show Zip", EUIButton::Secondary))
        {
            if (const TResult<void> Opened = LEditorBuildsLibrary::OpenShareFolder(Editor); Opened.IsError())
            {
                LUILibrary::Notify(EUINotify::Error, Opened.GetError().Message);
            }
        }
        LUILibrary::Tooltip("Opens the folder with the zip.");
    }
    LUILibrary::SameLine();
    if (LUILibrary::Button(Main, View.bBuilding ? EUIButton::Outline : EUIButton::Primary))
    {
        Run(View.bBuilding ? "build.cancel" : "build.share");
    }
    if (!View.bBuilding)
    {
        LUILibrary::Tooltip("Saves all, checks, builds, zips. Can take minutes.");
    }
}

void MShareGameTool::DrawSteps(const TArray<FShareStep>& Steps)
{
    static constexpr FUIColumn Columns[] = {FUIColumn::Fixed("Step", 90.0f), FUIColumn::Stretched("What"), FUIColumn::Fixed("Time", 60.0f)};
    if (!LUILibrary::BeginTable("ShareSteps", Columns, LUILibrary::GetTableHeight(Steps.Num()), true))
    {
        return;
    }
    for (const FShareStep& Step : Steps)
    {
        const bool bWaiting = Step.State == EShareState::Waiting;
        const bool bFailed = Step.State == EShareState::Failed;
        const bool bDone = Step.State == EShareState::Done;
        const FUIIcon Icon = bFailed ? EUIIcon::CircleX : (bDone ? EUIIcon::CircleCheck : (bWaiting ? EUIIcon::Ellipsis : EUIIcon::RefreshCw));
        const EUITone Tone = bFailed ? EUITone::Error : (bDone ? EUITone::Ok : (bWaiting ? EUITone::Quiet : EUITone::Accent));
        LUILibrary::TableRow();
        LUILibrary::TableColumn();
        LUILibrary::Icon(Icon, Tone);
        LUILibrary::SameLine(6.0f);
        LUILibrary::Text(Step.Name, bWaiting ? EUITone::Muted : EUITone::Normal);
        LUILibrary::TableColumn();
        LUILibrary::Text(Step.Note.IsEmpty() ? Step.Description : Step.Note, bFailed ? EUITone::Error : (bWaiting ? EUITone::Faint : EUITone::Muted));
        LUILibrary::TableColumn();
        if (!bWaiting)
        {
            LUILibrary::Text(FString::Format("{:.1f} s", Step.Seconds), EUITone::Faint);
        }
    }
    LUILibrary::EndTable();
}

void MShareGameTool::DrawErrors()
{
    if (View.Errors.IsEmpty())
    {
        return;
    }
    LUILibrary::Space(8.0f);
    for (const FString& Error : View.Errors)
    {
        LUILibrary::TextWrapped(Error, EUITone::Error);
    }
    if (View.Fix.IsEmpty())
    {
        return;
    }
    if (LUILibrary::Button("Show the Problem", EUIButton::Outline, EUIIcon::ExternalLink))
    {
        Run(View.Fix);
    }
    LUILibrary::Tooltip("Show the Problem\nOpens the place you need to fix before trying again.");
}

void MShareGameTool::Run(FStringView Line)
{
    if (const TResult<FCommandResult> Result = Editor.GetCommands().RunLine(Line, EChangeSource::Editor); Result.IsError())
    {
        LUILibrary::Notify(EUINotify::Warning, Result.GetError().Message);
    }
}
