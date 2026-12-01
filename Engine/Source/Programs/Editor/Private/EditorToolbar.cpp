#include "EditorToolbar.h"

#include "Application/Application.h"
#include "Editor.h"
#include "UI/UI.h"
#include "UI/UIContext.h"

SEditorToolbar::SEditorToolbar(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SEditorToolbar::Draw()
{
    if (!SUI::BeginMainMenuBar())
    {
        return;
    }

    // Moon and the project
    SUI::Icon(EUIIcon::Moon, EUITone::Accent);
    SUI::SameLine(6.0f);
    SUI::TextInFont("Moon", EUIFont::Strong);
    SUI::SameLine(6.0f);
    SUI::Text(Editor.GetProjectName(), EUITone::Faint);
    SUI::SameLine(10.0f);

    if (SUI::BeginMenu("File"))
    {
        if (SUI::MenuItem("Quit"))
        {
            Editor.GetApplication().RequestExit();
        }
        SUI::EndMenu();
    }
    if (SUI::BeginMenu("Entity"))
    {
        if (SUI::MenuItem("Add Empty Entity"))
        {
            Editor.AddEntity(Editor.GetViewCenter());
        }
        if (SUI::MenuItem("Delete", "", false, Editor.GetSelection().IsValid()))
        {
            Editor.DestroySelection();
        }
        SUI::EndMenu();
    }
    if (SUI::BeginMenu("Window"))
    {
        SUI::PanelMenuItems();
        SUI::LayoutMenuItems();
        SUI::EndMenu();
    }

    DrawPlayControls();

    // At the end: the profiler and the layout in use
    SUI::SameLine();
    SUI::AlignRight(SUI::GetButtonWidth("Insights", EUIIcon::History) + SUI::GetItemSpacing().X + SUI::Scaled(150.0f));
    if (SUI::Button("Insights", EUIButton::Outline, EUIIcon::History))
    {
        Editor.GetApplication().GetUI().FocusPanel("Debug.Insights");
    }
    SUI::Tooltip("Open the profiler");
    SUI::SameLine();
    SUI::LayoutStatus();
    SUI::EndMainMenuBar();
}

void SEditorToolbar::DrawPlayControls()
{
    const bool bPlaying = Editor.IsPlaying();
    const bool bPaused = Editor.IsPaused();
    const FStringView PlayLabel = bPlaying && !bPaused ? FStringView("Pause") : (bPaused ? FStringView("Resume") : FStringView("Play"));
    const EUIIcon PlayIcon = bPlaying && !bPaused ? EUIIcon::Pause : EUIIcon::Play;

    // The group sits in the middle of the bar
    const float PlayWidth = FMath::Max(SUI::GetButtonWidth(PlayLabel, PlayIcon), SUI::Scaled(66.0f));
    const float IconWidth = SUI::GetFieldHeight();
    const float GroupWidth = PlayWidth + IconWidth * 2.0f + SUI::GetItemSpacing().X * 2.0f + SUI::Scaled(8.0f);
    SUI::SameLine();
    SUI::AlignCenter(GroupWidth);

    const FUIColors& Colors = SUI::GetStyle().Colors;
    SUI::BeginFramedGroup();
    if (SUI::ToolButton(PlayLabel, PlayIcon, bPlaying ? EUITone::Warning : EUITone::Ok, PlayWidth))
    {
        if (bPlaying)
        {
            Editor.TogglePause();
        }
        else
        {
            Editor.Play();
        }
    }
    SUI::Tooltip(bPlaying ? (bPaused ? "Let the game run again" : "Pause the game") : "Play the game in the viewport, in a world of its own");
    SUI::SameLine(2.0f);
    {
        const SUIDisabledScope Disabled(!bPaused);
        if (SUI::ToolButton("", EUIIcon::Step, EUITone::Normal))
        {
            Editor.Step();
        }
    }
    SUI::Tooltip("Step one frame");
    SUI::SameLine(2.0f);
    {
        const SUIDisabledScope Disabled(!bPlaying);
        if (SUI::ToolButton("", EUIIcon::Stop, EUITone::Error))
        {
            Editor.Stop();
        }
    }
    SUI::Tooltip("Stop and discard the play world");
    SUI::EndFramedGroup(Colors.Field, bPlaying ? FColor::FromHex(0x6B5326) : Colors.LineSoft);
}
