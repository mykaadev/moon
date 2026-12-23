#include "UI/MUIContext.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/MCommandLine.h"
#include "UI/Data/FUIPanelState.h"
#include "UI/Library/FUIImGui.h"
#include "UI/Library/FUILayouts.h"
#include "UI/Widgets/SUI.h"

#include <imgui_internal.h>

static constexpr FLogCategory LogUI = FLogCategory("UI");

void MUIContext::ApplyCommandLine(const MCommandLine& CommandLine)
{
    if (const TOptional<FString> Layout = CommandLine.GetValue("Layout"))
    {
        ApplyLayout(Layout.GetValue());
        SetPanelsVisible(true);
    }
    if (const TOptional<FString> Shown = CommandLine.GetValue("ShowPanels"))
    {
        FUIPanelState State;
        State.Open = Shown.GetValue().Split(",", true);
        Panels.LoadState(State);
        for (const FString& Id : State.Open)
        {
            FocusPanel(FName::FromRuntime(Id));
        }
        SetPanelsVisible(true);
    }
}

void MUIContext::ApplyLayout(FStringView Name)
{
    TResult<FUILayout> Layout = FUILayouts::FindLayout(Name, GetSavedLayoutDirectory());
    if (Layout.IsError())
    {
        Notify(EUINotify::Error, Layout.GetError().Message);
        return;
    }
    PendingLayout = Layout.StealValue();
    CurrentLayout.Name = FString(Name);
    CurrentLayout.bModified = false;
}

void MUIContext::ResetLayout()
{
    ApplyLayout(DefaultLayoutName);
}

TResult<void> MUIContext::SaveLayoutAs(FStringView Name)
{
    const FString Trimmed = FString(Name).TrimStartAndEnd();
    ENGINE_RETURN_IF_ERROR(FUILayouts::CheckName(Trimmed));
    const FString Directory = GetSavedLayoutDirectory();
    if (Directory.IsEmpty())
    {
        return MakeError("This application does not keep layouts.");
    }

    FUILayout Layout = CaptureLayout();
    Layout.Name = Trimmed;
    Layout.bModified = false;
    ENGINE_RETURN_IF_ERROR(FUILayouts::Save(Layout, Directory));
    CurrentLayout.Name = Trimmed;
    CurrentLayout.bModified = false;
    LayoutBaseline = FUILayouts::GetShape(CaptureLayout());
    bSettingsDirty = true;
    return {};
}

TArray<FString> MUIContext::GetLayoutNames() const
{
    return FUILayouts::GetNames(GetSavedLayoutDirectory());
}

void MUIContext::OpenSaveLayoutDialog()
{
    bSaveLayoutDialogRequested = true;
    if (!FUILayouts::IsPreset(CurrentLayout.Name))
    {
        SaveLayoutName = CurrentLayout.Name;
        return;
    }
    const TArray<FString> Names = GetLayoutNames();
    int32 Number = 1;
    while (Names.Contains(FString::Format("My layout {}", Number)))
    {
        ++Number;
    }
    SaveLayoutName = FString::Format("My layout {}", Number);
}

TResult<void> MUIContext::SetSettingsFile(FStringView Path)
{
    SettingsPath = FString(Path);
    if (!FFileSystem::IsFile(Path))
    {
        SavedPanelRevision = Panels.GetRevision();
        return {};
    }

    TResult<FUILayout> Layout = FUILayouts::ReadFile(Path);
    if (Layout.IsError())
    {
        return MakeError("{} Delete the file to start with the default layout.", Layout.GetError().Message);
    }
    Panels.LoadState(Layout->Panels);
    if (!Layout->Nodes.IsEmpty() || !Layout->Floating.IsEmpty())
    {
        PendingLayout = Layout.GetValue();
    }
    CurrentLayout = Layout.StealValue();
    SavedPanelRevision = Panels.GetRevision();
    return {};
}

void MUIContext::UpdateLayoutModified()
{
    // Docking settles over the first frames after a build
    ++FramesSinceLayoutBuilt;
    ImGuiIO& Io = ImGui::GetIO();
    const bool bTreeChanged = Io.WantSaveIniSettings;
    Io.WantSaveIniSettings = false;
    if (FramesSinceLayoutBuilt < 3)
    {
        return;
    }
    if (LayoutBaseline.IsEmpty())
    {
        LayoutBaseline = FUILayouts::GetShape(CaptureLayout());
        return;
    }
    if (bTreeChanged || Panels.GetRevision() != SavedPanelRevision)
    {
        // Sizes are saved too, but they do not make the layout modified
        bSettingsDirty = true;
        if (!CurrentLayout.bModified && FUILayouts::GetShape(CaptureLayout()) != LayoutBaseline)
        {
            CurrentLayout.bModified = true;
        }
    }
}

bool MUIContext::SaveTypedLayout()
{
    if (const TResult<void> Saved = SaveLayoutAs(SaveLayoutName); Saved.IsError())
    {
        SaveLayoutError = Saved.GetError().Message;
        return false;
    }
    const FString Path = FPath::ToDisplayPath(FUILayouts::GetFilePath(CurrentLayout.Name, GetSavedLayoutDirectory()));
    Notify(EUINotify::Success, FString::Format("Saved '{}' to {}.", CurrentLayout.Name, Path));
    return true;
}

FString MUIContext::GetSavedLayoutDirectory() const
{
    if (SettingsPath.IsEmpty())
    {
        return FString();
    }
    return FPath::Combine(FPath::GetDirectory(SettingsPath), FPath::GetBaseFileName(SettingsPath));
}

void MUIContext::SaveSettings()
{
    if (bColorsDirty)
    {
        SaveUserColors();
    }

    // Also without a file, or when it cannot be written: the layout is looked at again only after a change
    bSettingsDirty = false;
    SecondsDirty = 0.0f;
    SavedPanelRevision = Panels.GetRevision();
    if (SettingsPath.IsEmpty())
    {
        return;
    }

    const FUILayout Layout = CaptureLayout();
    CurrentLayout = Layout;
    if (const TResult<void> Saved = FUILayouts::WriteFile(Layout, SettingsPath); Saved.IsError())
    {
        FLog::Warning(LogUI, "{}", Saved.GetError().Message);
    }
}
