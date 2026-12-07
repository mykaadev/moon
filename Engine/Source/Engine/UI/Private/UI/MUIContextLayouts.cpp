#include "UI/MUIContext.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/MCommandLine.h"
#include "UI/Data/FUIPanelState.h"
#include "UI/Library/FUIImGui.h"
#include "UI/Library/FUILayouts.h"
#include "UI/Widgets/SUI.h"

#include <imgui_internal.h>

static constexpr FLogCategory LogUI{"UI"};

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
            FocusPanel(Id);
        }
        SetPanelsVisible(true);
    }
}

void MUIContext::ApplyLayout(FStringView Name)
{
    TResult<FUILayout> Layout = FUILayouts::Find(Name, GetSavedLayoutDirectory());
    if (Layout.IsError())
    {
        Notify(EUINotify::Error, Layout.GetError().Message);
        return;
    }
    Layout->Name = FString(Name);
    Layout->bModified = false;
    PendingLayout = Layout.StealValue();
    LayoutName = FString(Name);
    bLayoutModified = false;
}

void MUIContext::ResetLayout()
{
    ApplyLayout(DefaultLayoutName);
}

TResult<void> MUIContext::SaveLayoutAs(FStringView Name)
{
    const FString Trimmed = FString(Name).TrimStartAndEnd();
    if (const TResult<void> Checked = FUILayouts::CheckName(Trimmed); Checked.IsError())
    {
        return Checked.GetError();
    }
    const FString Directory = GetSavedLayoutDirectory();
    if (Directory.IsEmpty())
    {
        return MakeError("This application does not keep layouts.");
    }

    FUILayout Layout = CaptureLayout();
    Layout.Name = Trimmed;
    Layout.bModified = false;
    if (const TResult<void> Saved = FUILayouts::Save(Layout, Directory); Saved.IsError())
    {
        return Saved.GetError();
    }
    LayoutName = Trimmed;
    bLayoutModified = false;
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
    if (!FUILayouts::IsPreset(LayoutName))
    {
        SaveLayoutName = LayoutName;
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
    LayoutName = Layout->Name;
    bLayoutModified = Layout->bModified;
    if (!Layout->Nodes.IsEmpty() || !Layout->Floating.IsEmpty())
    {
        PendingLayout = Layout.GetValue();
    }
    KnownLayout = Layout.StealValue();
    SavedPanelRevision = Panels.GetRevision();
    return {};
}

void MUIContext::UpdateLayoutModified()
{
    // Docking settles over the first frames after a build; the shape after that is the layout as chosen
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
        if (!bLayoutModified && FUILayouts::GetShape(CaptureLayout()) != LayoutBaseline)
        {
            bLayoutModified = true;
        }
    }
}

void MUIContext::DrawSaveLayoutDialog()
{
    static constexpr const char* DialogName = "Save Layout as";
    if (bSaveLayoutDialogRequested)
    {
        ImGui::OpenPopup(DialogName);
        bSaveLayoutDialogRequested = false;
        bSaveLayoutDialogOpen = true;
    }
    if (!bSaveLayoutDialogOpen)
    {
        return;
    }
    if (!SUI::BeginDialog(DialogName))
    {
        bSaveLayoutDialogOpen = false;
        return;
    }
    const EUIConfirm Choice = DrawSaveLayoutForm();
    if (Choice == EUIConfirm::Cancelled || (Choice == EUIConfirm::Confirmed && SaveTypedLayout()))
    {
        bSaveLayoutDialogOpen = false;
        SUI::CloseDialog();
    }
    SUI::EndDialog();
}

EUIConfirm MUIContext::DrawSaveLayoutForm()
{
    // A compact dialog: the title, the name (red with the reason when it cannot be saved), and the keys and buttons
    SUI::Heading("Save Layout as");
    if (ImGui::IsWindowAppearing())
    {
        ImGui::SetKeyboardFocusHere();
        SaveLayoutError.Clear();
    }
    SUI::SetNextWidth(SUI::Scaled(SUI::DialogWidth * 0.75f));
    if (SUI::TextField("LayoutName", SaveLayoutName, "Name", EUIFont::Text, SaveLayoutError.IsEmpty() ? EUITone::Normal : EUITone::Error))
    {
        SaveLayoutError.Clear();
    }
    if (!SaveLayoutError.IsEmpty())
    {
        SUI::TextInFont(SaveLayoutError, EUIFont::Small, EUITone::Error);
    }
    return SUI::DialogButtons("Save", EUIButton::Primary, true);
}

bool MUIContext::SaveTypedLayout()
{
    if (const TResult<void> Saved = SaveLayoutAs(SaveLayoutName); Saved.IsError())
    {
        SaveLayoutError = Saved.GetError().Message;
        return false;
    }
    const FString Path = FPath::ToDisplayPath(FUILayouts::GetFilePath(LayoutName, GetSavedLayoutDirectory()));
    Notify(EUINotify::Success, FString::Format("Saved '{}' to {}.", LayoutName, Path));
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
    bSettingsDirty = false;
    SecondsDirty = 0.0f;
    if (SettingsPath.IsEmpty())
    {
        return;
    }

    const FUILayout Layout = CaptureLayout();
    KnownLayout = Layout;
    if (const TResult<void> Saved = FUILayouts::WriteFile(Layout, SettingsPath); Saved.IsError())
    {
        FLog::Warning(LogUI, "{}", Saved.GetError().Message);
        return;
    }
    SavedPanelRevision = Panels.GetRevision();
}
