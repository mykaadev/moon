#include "Projects/Library/FProjects.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Toml/FTomlNode.h"
#include "Toml/Library/FTomlWriter.h"

TResult<FProjectDescriptor> FProjects::LoadDescriptor(FStringView FilePath)
{
    const TResult<FTomlNode> Root = FTomlNode::ReadFile(FilePath);
    if (Root.IsError())
    {
        return Root.GetError();
    }

    const FTomlNode Project = Root.GetValue()["Project"];
    if (!Project.IsTable())
    {
        return MakeError("'{}' has no [Project] section. Add one with at least a Name.", FilePath);
    }

    const TOptional<FString> Name = Project["Name"].GetString();
    if (!Name.IsSet())
    {
        return MakeError("'{}' has no Name in its [Project] section. Add the project name.", FilePath);
    }

    FProjectDescriptor Descriptor;
    Descriptor.Name = Name.GetValue();
    Descriptor.Version = Project["Version"].GetString().Get(Descriptor.Version);
    Descriptor.Description = Project["Description"].GetString().Get(FString());

    if (const TOptional<FString> IdText = Project["Id"].GetString())
    {
        const TOptional<FGuid> Id = FGuid::Parse(IdText.GetValue());
        if (!Id.IsSet())
        {
            return MakeError("'{}': the Id '{}' is not a valid GUID.", FilePath, IdText.GetValue());
        }
        Descriptor.Id = Id.GetValue();
    }

    const TResult<void> GameSettings = ReadAssetId(Project, "GameSettings", FilePath, Descriptor.GameSettings);
    if (GameSettings.IsError())
    {
        return GameSettings.GetError();
    }
    const TResult<void> StartupScene = ReadAssetId(Project, "StartupScene", FilePath, Descriptor.StartupScene);
    if (StartupScene.IsError())
    {
        return StartupScene.GetError();
    }

    if (const TResult<void> NameCheck = ValidateName(Descriptor.Name); NameCheck.IsError())
    {
        return MakeError("'{}': {}", FilePath, NameCheck.GetError().Message);
    }

    const FString FileBaseName = FPath::GetBaseFileName(FilePath);
    if (FileBaseName != Descriptor.Name)
    {
        return MakeError("'{}': the project is named '{}' but its file is named '{}.{}'. Rename one so that they match.",
            FilePath, Descriptor.Name, FileBaseName, FProjectDescriptor::FileExtension);
    }

    return Descriptor;
}

TResult<void> FProjects::ReadAssetId(const FTomlNode& Project, FStringView Key, FStringView FilePath, FAssetId& OutId)
{
    const TOptional<FString> Text = Project[Key].GetString();
    if (!Text.IsSet())
    {
        return {};
    }
    const TOptional<FAssetId> Id = FAssetId::Parse(Text.GetValue());
    if (!Id.IsSet())
    {
        return MakeError("'{}': the {} '{}' is not an asset id.", FilePath, Key, Text.GetValue());
    }
    OutId = Id.GetValue();
    return {};
}

TResult<void> FProjects::SaveDescriptor(const FProjectDescriptor& Descriptor, FStringView FilePath)
{
    if (const TResult<void> NameCheck = ValidateName(Descriptor.Name); NameCheck.IsError())
    {
        return NameCheck.GetError();
    }

    FString Text = FTomlWriter::Table("Project", true);
    Text += FTomlWriter::Line("Name", FTomlWriter::String(Descriptor.Name));
    Text += FTomlWriter::Line("Id", FTomlWriter::String(Descriptor.Id.ToString()));
    Text += FTomlWriter::Line("Version", FTomlWriter::String(Descriptor.Version));
    Text += FTomlWriter::Line("Description", FTomlWriter::String(Descriptor.Description));
    if (Descriptor.GameSettings.IsValid())
    {
        Text += FTomlWriter::Line("GameSettings", FTomlWriter::String(Descriptor.GameSettings.ToString()));
    }
    if (Descriptor.StartupScene.IsValid())
    {
        Text += FTomlWriter::Line("StartupScene", FTomlWriter::String(Descriptor.StartupScene.ToString()));
    }
    return FFileSystem::WriteTextFile(FilePath, Text);
}

TResult<void> FProjects::ValidateName(FStringView Name)
{
    if (Name.IsEmpty())
    {
        return MakeError("The project name is empty. Type a name.");
    }
    if (Name.Len() > MaxNameLength)
    {
        return MakeError("The project name '{}' is longer than {} characters.", Name, MaxNameLength);
    }
    if (!FChar::IsAlpha(Name[0]))
    {
        return MakeError("The project name '{}' must start with a letter.", Name);
    }
    for (const char Character : Name)
    {
        if (!FChar::IsAlphaNumeric(Character) && Character != '_')
        {
            return MakeError("The project name '{}' can only contain letters, digits and underscores.", Name);
        }
    }

    // Build target names that the engine already uses: its modules, its programs and the
    // libraries it registers, since a project's gameplay module takes the project's name
    static constexpr FStringView ReservedNames[] = {
        "Core", "Platform", "Input", "Audio", "Assets", "World", "Physics2D", "Physics3D", "Rendering", "Terrain", "UI", "GameUI", "Application", "Engine", "Projects", "Authoring", "ProjectBuild",
        "GameProgram", "EditorProgram", "CliProgram", "Launcher", "Insights", "EngineSettings",
        "SDL3", "ImGui", "EnTT", "Box2D", "Box3D", "stb_vorbis", "stb_image", "doctest", "doctest_main"};
    for (const FStringView Reserved : ReservedNames)
    {
        if (Name.Equals(Reserved, ECaseSensitivity::Insensitive))
        {
            return MakeError("The engine already uses the name '{}'. Choose another project name.", Name);
        }
    }

    return {};
}

TResult<TArray<FProjectTemplate>> FProjects::FindTemplates(FStringView TemplatesDirectory)
{
    const TResult<TArray<FString>> Directories = FFileSystem::ListDirectories(TemplatesDirectory);
    if (Directories.IsError())
    {
        return Directories.GetError();
    }

    TArray<FProjectTemplate> Templates;
    for (const FString& Directory : Directories.GetValue())
    {
        const FString DescriptionPath = FPath::Combine(Directory, TemplateFileName);
        if (!FFileSystem::IsFile(DescriptionPath))
        {
            continue;
        }

        const TResult<FTomlNode> Root = FTomlNode::ReadFile(DescriptionPath);
        if (Root.IsError())
        {
            return Root.GetError();
        }

        const FTomlNode Section = Root.GetValue()["Template"];
        FProjectTemplate Template;
        Template.Directory = Directory;
        Template.Name = Section["Name"].GetString().Get(FPath::GetFileName(Directory));
        Template.Description = Section["Description"].GetString().Get(FString());
        Templates.Add(MoveTemp(Template));
    }

    Templates.Sort([](const FProjectTemplate& A, const FProjectTemplate& B)
    { return A.Name < B.Name; });
    return Templates;
}

TResult<FString> FProjects::CreateFromTemplate(const FProjectTemplate& Template, FStringView ProjectName, FStringView ParentDirectory, FStringView EngineDirectory)
{
    if (const TResult<void> NameCheck = ValidateName(ProjectName); NameCheck.IsError())
    {
        return NameCheck.GetError();
    }
    if (ParentDirectory.IsEmpty())
    {
        return MakeError("No folder was chosen. Choose a folder to create the project in.");
    }

    const FString ProjectDirectory = FPath::Normalize(FPath::Combine(ParentDirectory, ProjectName));
    const bool bDirectoryExisted = FFileSystem::Exists(ProjectDirectory);
    if (!FFileSystem::IsDirectoryEmpty(ProjectDirectory))
    {
        return MakeError("'{}' already exists and is not empty. Choose another name or folder.", ProjectDirectory);
    }

    const FString ProjectId = FGuid::NewGuid().ToString();
    const FString EngineFolder = FPath::MakeAbsolute(EngineDirectory);

    const TResult<void> Copied = CopyTemplateFiles(Template, ProjectDirectory, ProjectName, ProjectId, EngineFolder);
    if (Copied.IsError())
    {
        RemoveCopiedFiles(ProjectDirectory, bDirectoryExisted);
        return Copied.GetError();
    }

    const FString ProjectFile = FPath::Combine(ProjectDirectory, FString::Format("{}.{}", ProjectName, FProjectDescriptor::FileExtension));
    if (!FFileSystem::IsFile(ProjectFile))
    {
        RemoveCopiedFiles(ProjectDirectory, bDirectoryExisted);
        return MakeError("The template '{}' did not produce a '{}' file. Add one to the template.", Template.Name, FPath::GetFileName(ProjectFile));
    }
    return ProjectFile;
}

void FProjects::RemoveCopiedFiles(FStringView ProjectDirectory, bool bDirectoryExisted)
{
    // The folder was empty or missing before, so everything in it now came from the template
    (void)FFileSystem::DeleteDirectoryRecursively(ProjectDirectory);
    if (bDirectoryExisted)
    {
        (void)FFileSystem::CreateDirectories(ProjectDirectory);
    }
}

TResult<void> FProjects::CopyTemplateFiles(const FProjectTemplate& Template, FStringView ProjectDirectory, FStringView ProjectName, FStringView ProjectId, FStringView EngineDirectory)
{
    const TResult<TArray<FString>> Files = FFileSystem::ListFiles(Template.Directory, true);
    if (Files.IsError())
    {
        return Files.GetError();
    }

    const FString TemplateRoot = FPath::Normalize(Template.Directory);
    for (const FString& SourceFile : Files.GetValue())
    {
        const FString RelativePath = FPath::Normalize(SourceFile).RightChop(TemplateRoot.Len() + 1);
        if (RelativePath == TemplateFileName)
        {
            continue;
        }

        const FString TargetFile = FPath::Combine(ProjectDirectory, RelativePath.Replace("__ProjectName__", ProjectName));
        if (const TResult<void> Created = FFileSystem::CreateDirectories(FPath::GetDirectory(TargetFile)); Created.IsError())
        {
            return Created.GetError();
        }

        const TResult<FString> Contents = FFileSystem::ReadTextFile(SourceFile);
        if (Contents.IsError())
        {
            return Contents.GetError();
        }

        const FString Expanded = Contents.GetValue()
                                     .Replace("{{ProjectName}}", ProjectName)
                                     .Replace("{{ProjectId}}", ProjectId)
                                     .Replace("{{EngineDirectory}}", EngineDirectory);

        if (const TResult<void> Written = FFileSystem::WriteTextFile(TargetFile, Expanded); Written.IsError())
        {
            return Written.GetError();
        }
    }
    return {};
}
