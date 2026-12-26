#include "UI/Objects/MUIContext.h"

#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Types/FCommandLine.h"
#include "UI/Libraries/LUIImGuiLibrary.h"
#include "UI/Libraries/LUILayoutsLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Types/FUIPanelState.h"

#include <imgui_internal.h>

static constexpr FLogCategory LogUI = FLogCategory("UI");

void MUIContext::ApplyCommandLine(const FCommandLine& CommandLine)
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
    TResult<FUILayout> Layout = LUILayoutsLibrary::FindLayout(Name, GetSavedLayoutDirectory());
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
    ENGINE_RETURN_IF_ERROR(LUILayoutsLibrary::CheckName(Trimmed));
    const FString Directory = GetSavedLayoutDirectory();
    if (Directory.IsEmpty())
    {
        return MakeError("This application does not keep layouts.");
    }

    FUILayout Layout = CaptureLayout();
    Layout.Name = Trimmed;
    Layout.bModified = false;
    ENGINE_RETURN_IF_ERROR(LUILayoutsLibrary::Save(Layout, Directory));
    CurrentLayout.Name = Trimmed;
    CurrentLayout.bModified = false;
    LayoutBaseline = LUILayoutsLibrary::GetShape(CaptureLayout());
    bSettingsDirty = true;
    return {};
}

TArray<FString> MUIContext::GetLayoutNames() const
{
    return LUILayoutsLibrary::GetNames(GetSavedLayoutDirectory());
}

void MUIContext::OpenSaveLayoutDialog()
{
    bSaveLayoutDialogRequested = true;
    if (!LUILayoutsLibrary::IsPreset(CurrentLayout.Name))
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
    if (!LFileSystemLibrary::IsFile(Path))
    {
        SavedPanelRevision = Panels.GetRevision();
        return {};
    }

    TResult<FUILayout> Layout = LUILayoutsLibrary::ReadFile(Path);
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
        LayoutBaseline = LUILayoutsLibrary::GetShape(CaptureLayout());
        return;
    }
    if (bTreeChanged || Panels.GetRevision() != SavedPanelRevision)
    {
        // Sizes are saved too, but they do not make the layout modified
        bSettingsDirty = true;
        if (!CurrentLayout.bModified && LUILayoutsLibrary::GetShape(CaptureLayout()) != LayoutBaseline)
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
    const FString Path = LPathLibrary::ToDisplayPath(LUILayoutsLibrary::GetFilePath(CurrentLayout.Name, GetSavedLayoutDirectory()));
    Notify(EUINotify::Success, FString::Format("Saved '{}' to {}.", CurrentLayout.Name, Path));
    return true;
}

FString MUIContext::GetSavedLayoutDirectory() const
{
    if (SettingsPath.IsEmpty())
    {
        return FString();
    }
    return LPathLibrary::Combine(LPathLibrary::GetDirectory(SettingsPath), LPathLibrary::GetBaseFileName(SettingsPath));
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
    if (const TResult<void> Saved = LUILayoutsLibrary::WriteFile(Layout, SettingsPath); Saved.IsError())
    {
        LLogLibrary::Warning(LogUI, "{}", Saved.GetError().Message);
    }
}
