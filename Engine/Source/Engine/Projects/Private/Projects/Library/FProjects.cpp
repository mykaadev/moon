#include "Projects/Library/FProjects.h"
#include "Toml/Library/FTomlWriter.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"

#include <toml.hpp>

#include <optional>
#include <string>

// The start of a .git/HEAD that names a branch
static constexpr FStringView BranchPrefix = "ref: refs/heads/";

FString FProjects::FindSourceBranch(FStringView Directory)
{
    FString Folder(Directory);
    for (int32 Depth = 0; Depth < 16 && !Folder.IsEmpty(); ++Depth)
    {
        const FString Head = FPath::Combine(Folder, ".git/HEAD");
        if (FFileSystem::IsFile(Head))
        {
            const TResult<FString> Text = FFileSystem::ReadTextFile(Head);
            if (Text.IsError())
            {
                return FString();
            }
            const FString Line = Text->TrimStartAndEnd();
            return Line.StartsWith(BranchPrefix) ? Line.Mid(BranchPrefix.Len()) : Line.Left(8);
        }
        const FString Parent = FPath::GetDirectory(Folder);
        if (Parent == Folder)
        {
            break;
        }
        Folder = Parent;
    }
    return FString();
}

TResult<FProjectDescriptor> FProjects::LoadDescriptor(FStringView FilePath)
{
    const TResult<FString> Text = FFileSystem::ReadTextFile(FilePath);
    if (Text.IsError())
    {
        return Text.GetError();
    }

    const toml::parse_result Parsed = toml::parse(Text.GetValue().ToStdString(), FString(FilePath).ToStdString());
    if (!Parsed)
    {
        const toml::parse_error& Error = Parsed.error();
        return MakeError("{}:{}: {}.", FilePath, Error.source().begin.line, Error.description());
    }

    const toml::node_view<const toml::node> Project = Parsed.table()["Project"];
    if (!Project.is_table())
    {
        return MakeError("'{}' has no [Project] section. Add one with at least a Name.", FilePath);
    }

    FProjectDescriptor Descriptor;

    const std::optional<std::string> Name = Project["Name"].value<std::string>();
    if (!Name.has_value())
    {
        return MakeError("'{}' has no Name in its [Project] section. Add the project name.", FilePath);
    }
    Descriptor.Name = FString(*Name);

    if (const std::optional<std::string> IdText = Project["Id"].value<std::string>())
    {
        const TOptional<FGuid> Id = FGuid::Parse(FStringView(IdText->c_str()));
        if (!Id.IsSet())
        {
            return MakeError("'{}': the Id '{}' is not a valid GUID.", FilePath, *IdText);
        }
        Descriptor.Id = Id.GetValue();
    }

    if (const std::optional<std::string> Version = Project["Version"].value<std::string>())
    {
        Descriptor.Version = FString(*Version);
    }

    if (const std::optional<std::string> Description = Project["Description"].value<std::string>())
    {
        Descriptor.Description = FString(*Description);
    }

    if (const std::optional<std::string> GameSettings = Project["GameSettings"].value<std::string>())
    {
        const TOptional<FAssetId> Id = FAssetId::Parse(FStringView(GameSettings->c_str()));
        if (!Id.IsSet())
        {
            return MakeError("'{}': the GameSettings '{}' is not an asset id.", FilePath, *GameSettings);
        }
        Descriptor.GameSettings = Id.GetValue();
    }

    if (const std::optional<std::string> StartupScene = Project["StartupScene"].value<std::string>())
    {
        const TOptional<FAssetId> Id = FAssetId::Parse(FStringView(StartupScene->c_str()));
        if (!Id.IsSet())
        {
            return MakeError("'{}': the StartupScene '{}' is not an asset id.", FilePath, *StartupScene);
        }
        Descriptor.StartupScene = Id.GetValue();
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
        "Core", "Assets", "World", "Physics2D", "Physics3D", "UI", "Engine", "Projects",
        "Authoring", "ProjectBuild",
        "GameProgram", "EditorProgram", "CliProgram", "Launcher", "Insights",
        "EngineSettings",
        "SDL3", "ImGui", "EnTT", "Box2D", "Box3D", "stb_vorbis", "stb_image", "doctest", "doctest_main",
    };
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

        const TResult<FString> Text = FFileSystem::ReadTextFile(DescriptionPath);
        if (Text.IsError())
        {
            return Text.GetError();
        }

        const toml::parse_result Parsed = toml::parse(Text.GetValue().ToStdString(), DescriptionPath.ToStdString());
        if (!Parsed)
        {
            return MakeError("{}:{}: {}.", DescriptionPath, Parsed.error().source().begin.line, Parsed.error().description());
        }

        const toml::node_view<const toml::node> Section = Parsed.table()["Template"];
        FProjectTemplate Template;
        Template.Directory = Directory;
        Template.Name = FString(Section["Name"].value_or(std::string(FPath::GetFileName(Directory).ToStdString())));
        Template.Description = FString(Section["Description"].value_or(std::string()));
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
