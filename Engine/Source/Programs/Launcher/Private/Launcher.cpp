#include "Launcher.h"

#include "Application/Application.h"
#include "FileSystem/FileSystem.h"
#include "FileSystem/Path.h"
#include "Platform/PlatformPaths.h"
#include "ProjectDescriptor.h"

#include <imgui.h>

#include <cfloat>
#include <cstring>

static constexpr FLogCategory LogLauncher{"Launcher"};

MLauncher::MLauncher(FStringView InEngineDirectory, FStringView InSettingsPath)
    : EngineDirectory(InEngineDirectory), SettingsPath(InSettingsPath)
{
}

void MLauncher::OnStart(MApplication& /*Application*/)
{
    if (!SettingsPath.IsEmpty())
    {
        Settings = FLauncherSettings::Load(SettingsPath);
    }
    if (Settings.RecentProjects.IsEmpty())
    {
        AddProjectsNextToEngine();
    }
    RefreshRecentProjects();

    const TResult<TArray<FProjectTemplate>> FoundTemplates = FProjectTemplate::FindAll(FPath::Combine(EngineDirectory, "Templates"));
    if (FoundTemplates.IsOk())
    {
        Templates = FoundTemplates.GetValue();
    }
    else
    {
        ShowMessage(FoundTemplates.GetError().Message, true);
    }

    CopyToBuffer(GetDefaultNewProjectFolder(), NewProjectFolder);
    FLog::Info(LogLauncher, "The engine folder is '{}'.", EngineDirectory);
}

void MLauncher::OnUpdate(MApplication& Application, float /*DeltaTime*/)
{
    TakeDialogResults();
    if (OpenTask.IsValid())
    {
        OpenTask->Update();
    }
    DrawWindow(Application);
}

void MLauncher::OnShutdown(MApplication& /*Application*/)
{
    if (IsBuilding())
    {
        OpenTask->Cancel();
    }
}

void MLauncher::DrawWindow(MApplication& Application)
{
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(Viewport->WorkPos);
    ImGui::SetNextWindowSize(Viewport->WorkSize);

    const ImGuiWindowFlags WindowFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove
        | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("Project Browser", nullptr, WindowFlags);

    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.6f);
    ImGui::TextUnformatted("Project Browser");
    ImGui::PopFont();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("Engine: %s", EngineDirectory.GetCStr());
    ImGui::PopTextWrapPos();
    ImGui::Spacing();

    // Side by side in wide windows; stacked in narrow ones
    const ImVec2 Available = ImGui::GetContentRegionAvail();
    const bool bWide = Available.x >= WideLayoutMinWidth * ImGui::GetStyle().FontScaleDpi;

    if (bWide)
    {
        const float TopHeight = Available.y * 0.6f;
        ImGui::BeginChild("ProjectList", ImVec2(Available.x * 0.56f, TopHeight), ImGuiChildFlags_Borders);
        DrawProjectList(Application);
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("NewProject", ImVec2(0.0f, TopHeight), ImGuiChildFlags_Borders);
        DrawNewProject(Application);
        ImGui::EndChild();
    }
    else
    {
        ImGui::BeginChild("ProjectList", ImVec2(0.0f, Available.y * 0.34f), ImGuiChildFlags_Borders);
        DrawProjectList(Application);
        ImGui::EndChild();
        ImGui::BeginChild("NewProject", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);
        DrawNewProject(Application);
        ImGui::EndChild();
    }

    ImGui::BeginChild("Output", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
    DrawOutput();
    ImGui::EndChild();

    ImGui::End();
}

void MLauncher::DrawProjectList(MApplication& Application)
{
    ImGui::SeparatorText("Projects");

    // Room for up to two rows of buttons below the list
    const float ButtonsHeight = ImGui::GetFrameHeightWithSpacing() * 2.0f;
    ImGui::BeginChild("Rows", ImVec2(0.0f, -ButtonsHeight));
    if (RecentProjects.IsEmpty())
    {
        ImGui::TextWrapped("No projects yet. Create one, or open an existing .project file.");
    }
    for (int32 Index = 0; Index < RecentProjects.Num(); ++Index)
    {
        const FRecentProject& Project = RecentProjects[Index];
        const FString Label = Project.bExists
            ? FString::Format("{}\n{}", Project.Name, Project.File)
            : FString::Format("{} (missing)\n{}", Project.Name, Project.File);

        ImGui::PushID(Index);
        if (ImGui::Selectable(Label.GetCStr(), Index == SelectedProject, ImGuiSelectableFlags_AllowDoubleClick))
        {
            SelectedProject = Index;
            if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && Project.bExists)
            {
                OpenProject(Project.File);
            }
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
        {
            ImGui::SetTooltip("%s", Project.File.GetCStr());
        }
        ImGui::PopID();
    }
    ImGui::EndChild();

    const bool bHasSelection = RecentProjects.IsValidIndex(SelectedProject);
    const bool bSelectionExists = bHasSelection && RecentProjects[SelectedProject].bExists;
    const float RowRight = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;

    ImGui::BeginDisabled(!bSelectionExists || IsBuilding());
    if (ImGui::Button("Open"))
    {
        OpenProject(RecentProjects[SelectedProject].File);
    }
    ImGui::EndDisabled();

    SameLineIfFits("Remove from List", RowRight);
    ImGui::BeginDisabled(!bHasSelection);
    if (ImGui::Button("Remove from List"))
    {
        Settings.RemoveRecentProject(RecentProjects[SelectedProject].File);
        SaveSettings();
        RefreshRecentProjects();
        SelectedProject = IndexNone;
    }
    ImGui::EndDisabled();

    SameLineIfFits("Open Other...", RowRight);
    ImGui::BeginDisabled(OpenProjectDialog.IsOpen() || IsBuilding());
    if (ImGui::Button("Open Other..."))
    {
        OpenProjectDialog.OpenFile(Application, "Project files", FProjectDescriptor::FileExtension, GetDefaultNewProjectFolder());
    }
    ImGui::EndDisabled();
}

void MLauncher::DrawNewProject(MApplication& Application)
{
    ImGui::SeparatorText("New Project");

    if (Templates.IsEmpty())
    {
        ImGui::TextWrapped("No templates found in %s/Templates.", EngineDirectory.GetCStr());
        return;
    }

    ImGui::TextUnformatted("Template");
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##Template", Templates[SelectedTemplate].Name.GetCStr()))
    {
        for (int32 Index = 0; Index < Templates.Num(); ++Index)
        {
            if (ImGui::Selectable(Templates[Index].Name.GetCStr(), Index == SelectedTemplate))
            {
                SelectedTemplate = Index;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", Templates[SelectedTemplate].Description.GetCStr());
    ImGui::PopTextWrapPos();
    ImGui::Spacing();

    ImGui::TextUnformatted("Name");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##Name", "MyGame", NewProjectName.GetData(), static_cast<size_t>(NewProjectName.Num()));

    ImGui::TextUnformatted("Folder");
    const ImGuiStyle& Style = ImGui::GetStyle();
    const float BrowseWidth = ImGui::CalcTextSize("Browse...").x + Style.FramePadding.x * 2.0f;
    ImGui::SetNextItemWidth(-(BrowseWidth + Style.ItemInnerSpacing.x));
    ImGui::InputText("##Folder", NewProjectFolder.GetData(), static_cast<size_t>(NewProjectFolder.Num()));
    ImGui::SameLine(0.0f, Style.ItemInnerSpacing.x);
    ImGui::BeginDisabled(ChooseFolderDialog.IsOpen());
    if (ImGui::Button("Browse..."))
    {
        ChooseFolderDialog.OpenFolder(Application, FStringView(NewProjectFolder.GetData()));
    }
    ImGui::EndDisabled();

    const FStringView Name(NewProjectName.GetData());
    const FStringView Folder(NewProjectFolder.GetData());
    const TResult<void> NameCheck = FProjectDescriptor::ValidateName(Name);

    ImGui::PushTextWrapPos(0.0f);
    if (!Name.IsEmpty() && NameCheck.IsError())
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ErrorColor);
        ImGui::TextUnformatted(NameCheck.GetError().Message.GetCStr());
        ImGui::PopStyleColor();
    }
    else if (!Name.IsEmpty())
    {
        ImGui::TextDisabled("Creates %s", FPath::Combine(Folder, Name).GetCStr());
    }
    ImGui::PopTextWrapPos();

    ImGui::Spacing();
    ImGui::BeginDisabled(NameCheck.IsError() || Folder.IsEmpty() || IsBuilding());
    if (ImGui::Button("Create Project"))
    {
        CreateProject();
    }
    ImGui::EndDisabled();
}

void MLauncher::DrawOutput()
{
    ImGui::SeparatorText("Output");

    static constexpr const char* Configurations[] = {"Debug", "Development", "Shipping"};
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Build configuration");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::CalcTextSize("Development").x + ImGui::GetFrameHeight() * 2.0f);
    ImGui::BeginDisabled(IsBuilding());
    if (ImGui::BeginCombo("##Configuration", Settings.BuildConfiguration.GetCStr()))
    {
        for (const char* const Configuration : Configurations)
        {
            if (ImGui::Selectable(Configuration, Settings.BuildConfiguration == Configuration))
            {
                Settings.BuildConfiguration = Configuration;
                SaveSettings();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();

    if (IsBuilding())
    {
        ImGui::SameLine();
        if (ImGui::Button("Cancel Build"))
        {
            OpenTask->Cancel();
        }
    }

    ImGui::PushTextWrapPos(0.0f);
    if (!Message.IsEmpty())
    {
        ImGui::PushStyleColor(ImGuiCol_Text, bMessageIsError ? ErrorColor : SuccessColor);
        ImGui::TextUnformatted(Message.GetCStr());
        ImGui::PopStyleColor();
    }
    if (OpenTask.IsValid())
    {
        ImGui::TextUnformatted(OpenTask->GetStatus().GetCStr());
    }
    ImGui::PopTextWrapPos();

    ImGui::BeginChild("Log", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
    ImGui::PushTextWrapPos(0.0f);
    if (OpenTask.IsValid())
    {
        const FString& Log = OpenTask->GetLog();
        ImGui::TextUnformatted(Log.begin(), Log.end());
        if (Log.Len() != LastLogLength)
        {
            ImGui::SetScrollHereY(1.0f);
            LastLogLength = Log.Len();
        }
    }
    else
    {
        ImGui::TextDisabled("Opening a project builds it first; the build output appears here.");
    }
    ImGui::PopTextWrapPos();
    ImGui::EndChild();
}

void MLauncher::SameLineIfFits(const char* NextButtonLabel, float RowRight)
{
    const ImGuiStyle& Style = ImGui::GetStyle();
    const float NextWidth = ImGui::CalcTextSize(NextButtonLabel).x + Style.FramePadding.x * 2.0f;
    if (ImGui::GetItemRectMax().x + Style.ItemSpacing.x + NextWidth <= RowRight)
    {
        ImGui::SameLine();
    }
}

void MLauncher::OpenProject(FStringView ProjectFile)
{
    if (IsBuilding())
    {
        return;
    }

    TResult<TUniquePtr<MOpenProjectTask>> Task = MOpenProjectTask::Create(EngineDirectory, ProjectFile, Settings.BuildConfiguration);
    if (Task.IsError())
    {
        ShowMessage(Task.GetError().Message, true);
        return;
    }

    OpenTask = Task.StealValue();
    LastLogLength = 0;
    Message.Clear();

    Settings.AddRecentProject(ProjectFile);
    SaveSettings();
    RefreshRecentProjects();
    SelectedProject = 0;
}

void MLauncher::CreateProject()
{
    const FString Name(FStringView(NewProjectName.GetData()));
    const FString Folder = FPath::Normalize(FStringView(NewProjectFolder.GetData()));

    const TResult<FString> ProjectFile = Templates[SelectedTemplate].CreateProject(Name, Folder, EngineDirectory);
    if (ProjectFile.IsError())
    {
        ShowMessage(ProjectFile.GetError().Message, true);
        return;
    }

    Settings.AddRecentProject(ProjectFile.GetValue());
    Settings.LastNewProjectFolder = Folder;
    SaveSettings();
    RefreshRecentProjects();
    SelectedProject = 0;
    NewProjectName.Fill('\0');

    ShowMessage(FString::Format("Created '{}'. Select it and press Open to build and run it.", ProjectFile.GetValue()), false);
}

void MLauncher::AddProjectsNextToEngine()
{
    const FString ProjectsFolder = FPath::Normalize(FPath::Combine(EngineDirectory, "../Projects"));
    const TResult<TArray<FString>> Folders = FFileSystem::ListDirectories(ProjectsFolder);
    if (Folders.IsError())
    {
        return;
    }

    for (const FString& Folder : Folders.GetValue())
    {
        const FString ProjectFile = FPath::Combine(Folder, FString::Format("{}.{}", FPath::GetFileName(Folder), FProjectDescriptor::FileExtension));
        if (FFileSystem::IsFile(ProjectFile))
        {
            Settings.AddRecentProject(ProjectFile);
        }
    }
}

void MLauncher::RefreshRecentProjects()
{
    RecentProjects.Clear();
    for (const FString& File : Settings.RecentProjects)
    {
        FRecentProject Project;
        Project.File = File;
        Project.bExists = FFileSystem::IsFile(File);

        const TResult<FProjectDescriptor> Descriptor = Project.bExists ? FProjectDescriptor::Load(File) : TResult<FProjectDescriptor>(FError{});
        Project.Name = Descriptor.IsOk() ? Descriptor->Name : FPath::GetBaseFileName(File);
        RecentProjects.Add(MoveTemp(Project));
    }
}

void MLauncher::SaveSettings()
{
    if (SettingsPath.IsEmpty())
    {
        return;
    }
    if (const TResult<void> Saved = Settings.Save(SettingsPath); Saved.IsError())
    {
        ShowMessage(Saved.GetError().Message, true);
    }
}

void MLauncher::TakeDialogResults()
{
    if (const TOptional<FString> File = OpenProjectDialog.TakeResult())
    {
        OpenProject(File.GetValue());
    }
    if (const TOptional<FString> Folder = ChooseFolderDialog.TakeResult())
    {
        CopyToBuffer(FPath::Normalize(Folder.GetValue()), NewProjectFolder);
    }
    if (const TOptional<FString> Error = OpenProjectDialog.TakeError())
    {
        ShowMessage(Error.GetValue(), true);
    }
    if (const TOptional<FString> Error = ChooseFolderDialog.TakeError())
    {
        ShowMessage(FString::Format("{} Type the folder path instead.", Error.GetValue()), true);
    }
}

void MLauncher::ShowMessage(FStringView Text, bool bIsError)
{
    Message = FString(Text);
    bMessageIsError = bIsError;
    if (bIsError)
    {
        FLog::Warning(LogLauncher, "{}", Text);
    }
}

FString MLauncher::GetDefaultNewProjectFolder() const
{
    if (!Settings.LastNewProjectFolder.IsEmpty() && FFileSystem::IsDirectory(Settings.LastNewProjectFolder))
    {
        return Settings.LastNewProjectFolder;
    }
    const FString NextToEngine = FPath::Normalize(FPath::Combine(EngineDirectory, "../Projects"));
    if (FFileSystem::IsDirectory(NextToEngine))
    {
        return NextToEngine;
    }
    return FPlatformPaths::GetHomeDirectory();
}

bool MLauncher::IsBuilding() const
{
    return OpenTask.IsValid() && OpenTask->IsBuilding();
}

template <int32 Size>
void MLauncher::CopyToBuffer(FStringView Text, TStaticArray<char, Size>& Buffer)
{
    const int32 Length = FMath::Min(Text.Len(), Size - 1);
    std::memcpy(Buffer.GetData(), Text.GetData(), static_cast<size_t>(Length));
    Buffer[Length] = '\0';
}
