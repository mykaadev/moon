#include "Builds/UI/SShareGamePanel.h"

#include "Application/MApplication.h"
#include "Builds/Library/FEditorBuilds.h"
#include "Builds/Library/FShareGame.h"
#include "Commands/MCommands.h"
#include "MEditor.h"
#include "Rendering/MTexture.h"
#include "Thumbnails/Library/FAssetThumbnails.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUIScopes.h"

// The side of the game's icon, in UI pixels
static constexpr float IconSize = 40.0f;

SShareGamePanel::SShareGamePanel(MEditor& InEditor)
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

void SShareGamePanel::Draw()
{
    // The project file changes rarely, so the disk is asked once a second
    if (const double Now = Editor.GetApplication().GetRunSeconds(); Now >= NextReadSeconds)
    {
        NextReadSeconds = Now + 1.0;
        FShareGame::ReadProject(View, Editor);
    }
    FShareGame::ReadBuild(View, Editor);
    DrawGame();
    SUI::Space(8.0f);
    DrawSteps(View.Steps);
    DrawErrors();
    SUI::Space(8.0f);
    SUI::CommandLine(View.CommandLine);
}

void SShareGamePanel::DrawGame()
{
    if (const TSharedPtr<MTexture> Icon = View.Icon.IsValid() ? FAssetThumbnails::FindPicture(Editor, View.Icon) : nullptr; Icon.IsValid())
    {
        SUI::Image(Icon->GetUITextureId(), FVector2(SUI::Scaled(IconSize), SUI::Scaled(IconSize)));
        SUI::SameLine(10.0f);
    }
    SUI::BeginGroup();
    SUI::Heading(View.Title);
    SUI::Text(View.Facts, EUITone::Faint);
    SUI::EndGroup();

    // The buttons stand at the right edge
    const FStringView Main = View.bBuilding ? FStringView("Cancel Build") : FStringView("Zip Project");
    const float Gap = SUI::GetItemSpacing().X;
    SUI::SameLine();
    SUI::AlignRight(SUI::GetButtonWidth("Edit Name & Icon") + SUI::GetButtonWidth("Show Zip") + SUI::GetButtonWidth(Main) + Gap * 2.0f);
    if (SUI::Button("Edit Name & Icon", EUIButton::Ghost))
    {
        Run("settings.open --section=General");
    }
    SUI::Tooltip("Opens Settings > General.");
    SUI::SameLine();
    {
        const SUIDisabledScope Disabled(!View.bShared || View.bBuilding);
        if (SUI::Button("Show Zip", EUIButton::Secondary))
        {
            if (const TResult<void> Opened = FEditorBuilds::OpenShareFolder(Editor); Opened.IsError())
            {
                SUI::Notify(EUINotify::Error, Opened.GetError().Message);
            }
        }
        SUI::Tooltip("Opens the folder with the zip.");
    }
    SUI::SameLine();
    if (SUI::Button(Main, View.bBuilding ? EUIButton::Outline : EUIButton::Primary))
    {
        Run(View.bBuilding ? "build.cancel" : "build.share");
    }
    if (!View.bBuilding)
    {
        SUI::Tooltip("Saves all, checks, builds, zips. Can take minutes.");
    }
}

void SShareGamePanel::DrawSteps(const TArray<FShareStep>& Steps)
{
    static constexpr FUIColumn Columns[] = {FUIColumn::Fixed("Step", 90.0f), FUIColumn::Stretched("What"), FUIColumn::Fixed("Time", 60.0f)};
    if (!SUI::BeginTable("ShareSteps", Columns, SUI::GetTableHeight(Steps.Num()), true))
    {
        return;
    }
    for (const FShareStep& Step : Steps)
    {
        const bool bWaiting = Step.State == EShareState::Waiting;
        const bool bFailed = Step.State == EShareState::Failed;
        const bool bDone = Step.State == EShareState::Done;
        const EUIIcon Icon = bFailed ? EUIIcon::CircleX : (bDone ? EUIIcon::CircleCheck : (bWaiting ? EUIIcon::Ellipsis : EUIIcon::RefreshCw));
        const EUITone Tone = bFailed ? EUITone::Error : (bDone ? EUITone::Ok : (bWaiting ? EUITone::Quiet : EUITone::Accent));
        SUI::TableRow();
        SUI::TableColumn();
        SUI::Icon(Icon, Tone);
        SUI::SameLine(6.0f);
        SUI::Text(Step.Name, bWaiting ? EUITone::Muted : EUITone::Normal);
        SUI::TableColumn();
        SUI::Text(Step.Note.IsEmpty() ? Step.Description : Step.Note, bFailed ? EUITone::Error : (bWaiting ? EUITone::Faint : EUITone::Muted));
        SUI::TableColumn();
        if (!bWaiting)
        {
            SUI::Text(FString::Format("{:.1f} s", Step.Seconds), EUITone::Faint);
        }
    }
    SUI::EndTable();
}

void SShareGamePanel::DrawErrors()
{
    if (View.Errors.IsEmpty())
    {
        return;
    }
    SUI::Space(8.0f);
    for (const FString& Error : View.Errors)
    {
        SUI::TextWrapped(Error, EUITone::Error);
    }
    if (View.Fix.IsEmpty())
    {
        return;
    }
    if (SUI::Button("Show the Problem", EUIButton::Outline, EUIIcon::ExternalLink))
    {
        Run(View.Fix);
    }
    SUI::Tooltip("Show the Problem\nOpens the place you need to fix before trying again.");
}

void SShareGamePanel::Run(FStringView Line)
{
    if (const TResult<FCommandResult> Result = Editor.GetCommands().RunLine(Line, EChangeSource::Editor); Result.IsError())
    {
        SUI::Notify(EUINotify::Warning, Result.GetError().Message);
    }
}
