#include "Projects/Library/FProjects.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Toml/FTomlNode.h"
#include "Toml/Library/FTomlWriter.h"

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
    const TResult<FTomlNode> Root = FTomlNode::ReadFile(FilePath);
    ENGINE_RETURN_IF_ERROR(Root);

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
    Descriptor.Title = Project["Title"].GetString().Get(FString());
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

    const FString Where = FString::Format("'{}'", FilePath);
    ENGINE_RETURN_IF_ERROR(FAssetId::Read(Project, "Icon", Where, Descriptor.Icon));
    ENGINE_RETURN_IF_ERROR(FAssetId::ReadList(Project, "Scenes", Where, Descriptor.Scenes));
    const TResult<void> GameSettings = FAssetId::Read(Project, "GameSettings", Where, Descriptor.GameSettings);
    ENGINE_RETURN_IF_ERROR(GameSettings);
    const TResult<void> StartupScene = FAssetId::Read(Project, "StartupScene", Where, Descriptor.StartupScene);
    ENGINE_RETURN_IF_ERROR(StartupScene);
    const TResult<void> InputActions = FAssetId::Read(Project, "InputActions", Where, Descriptor.InputActions);
    ENGINE_RETURN_IF_ERROR(InputActions);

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
    ENGINE_RETURN_IF_ERROR(ValidateName(Descriptor.Name));

    FString Text = FTomlWriter::Table("Project", true);
    Text += FTomlWriter::Line("Name", FTomlWriter::String(Descriptor.Name));
    Text += FTomlWriter::Line("Id", FTomlWriter::String(Descriptor.Id.ToString()));
    if (!Descriptor.Title.IsEmpty())
    {
        Text += FTomlWriter::Line("Title", FTomlWriter::String(Descriptor.Title));
    }
    Text += FTomlWriter::Line("Version", FTomlWriter::String(Descriptor.Version));
    Text += FTomlWriter::Line("Description", FTomlWriter::String(Descriptor.Description));
    if (Descriptor.Icon.IsValid())
    {
        Text += FTomlWriter::Line("Icon", FTomlWriter::String(Descriptor.Icon.ToString()));
    }
    if (Descriptor.GameSettings.IsValid())
    {
        Text += FTomlWriter::Line("GameSettings", FTomlWriter::String(Descriptor.GameSettings.ToString()));
    }
    if (Descriptor.StartupScene.IsValid())
    {
        Text += FTomlWriter::Line("StartupScene", FTomlWriter::String(Descriptor.StartupScene.ToString()));
    }
    if (!Descriptor.Scenes.IsEmpty())
    {
        TArray<FString> Scenes;
        for (const FAssetId& Scene : Descriptor.Scenes)
        {
            Scenes.Add(Scene.ToString());
        }
        Text += FTomlWriter::Line("Scenes", FTomlWriter::Strings(Scenes));
    }
    if (Descriptor.InputActions.IsValid())
    {
        Text += FTomlWriter::Line("InputActions", FTomlWriter::String(Descriptor.InputActions.ToString()));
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

    // A project's gameplay module takes the project's name, so it may not repeat an engine target
    for (const FStringView Reserved : GetReservedNames())
    {
        if (Name.Equals(Reserved, ECaseSensitivity::Insensitive))
        {
            return MakeError("The engine already uses the name '{}'. Choose another project name.", Name);
        }
    }

    return {};
}

TResult<void> FProjects::ValidateNewName(FStringView Name)
{
    ENGINE_RETURN_IF_ERROR(ValidateName(Name));
    if (GetReservedRuleNames().Contains(Name))
    {
        return MakeError("A project named '{}' cannot have C++ code, as the name has a meaning in the rules of the build. Choose another project name.", Name);
    }
    return {};
}

FString FProjects::GetGameTargetName(FStringView ProjectName)
{
    return FString::Format("{}Game", ProjectName);
}

FString FProjects::GetEditorTargetName(FStringView ProjectName)
{
    return FString::Format("{}Editor", ProjectName);
}

FString FProjects::FindProjectFile(FStringView Directory)
{
    const TResult<TArray<FString>> Files = FFileSystem::ListFiles(Directory, false);
    if (Files.IsError())
    {
        return FString();
    }
    FString Found;
    for (const FString& File : Files.GetValue())
    {
        if (FPath::GetExtension(File) != FProjectDescriptor::FileExtension)
        {
            continue;
        }
        if (!Found.IsEmpty())
        {
            return FString();
        }
        Found = File;
    }
    return Found;
}

bool FProjects::HasCode(FStringView ProjectDirectory)
{
    const TResult<TArray<FString>> Modules = FFileSystem::ListDirectories(FPath::Combine(ProjectDirectory, "Source"));
    return Modules.IsOk() && Modules->ContainsByPredicate([](const FString& Module)
    {
        const TResult<TArray<FString>> Files = FFileSystem::ListFiles(Module);
        return Files.IsOk() && Files->ContainsByPredicate([](const FString& File) { return FPath::GetExtension(File) == "cs"; });
    });
}

TResult<void> FProjects::AddCode(FStringView ProjectDirectory, FStringView ProjectName, FStringView EngineDirectory)
{
    if (HasCode(ProjectDirectory))
    {
        return MakeError("{} has C++ code already, in its Source folder.", ProjectName);
    }
    ENGINE_RETURN_IF_ERROR(ValidateNewName(ProjectName));
    FProjectTemplate Code;
    Code.Directory = FPath::Combine(EngineDirectory, CodeFolder);
    ENGINE_RETURN_IF_ERROR(AddTemplateFiles(Code.Files, Code.Directory));
    return CopyTemplateFiles(Code, ProjectDirectory, ProjectName, FString(), EngineDirectory);
}

TResult<TArray<FProjectTemplate>> FProjects::FindTemplates(FStringView TemplatesDirectory)
{
    const TResult<TArray<FString>> Directories = FFileSystem::ListDirectories(TemplatesDirectory);
    ENGINE_RETURN_IF_ERROR(Directories);

    TArray<FProjectTemplate> Templates;
    for (const FString& Directory : Directories.GetValue())
    {
        const FString DescriptionPath = FPath::Combine(Directory, TemplateFileName);
        if (!FFileSystem::IsFile(DescriptionPath))
        {
            continue;
        }

        const TResult<FTomlNode> Root = FTomlNode::ReadFile(DescriptionPath);
        ENGINE_RETURN_IF_ERROR(Root);

        const FTomlNode Section = Root.GetValue()["Template"];
        FProjectTemplate Template;
        Template.Directory = Directory;
        Template.Name = Section["Name"].GetString().Get(FPath::GetFileName(Directory));
        Template.Description = Section["Description"].GetString().Get(FString());
        const FString PictureFile = FPath::Combine(Directory, PictureFileName);
        Template.PictureFile = FFileSystem::IsFile(PictureFile) ? PictureFile : FString();
        Template.SharedDirectory = FPath::Combine(TemplatesDirectory, SharedFolderName);
        ENGINE_RETURN_IF_ERROR(AddTemplateFiles(Template.Files, Directory));
        if (FFileSystem::IsDirectory(Template.SharedDirectory))
        {
            ENGINE_RETURN_IF_ERROR(AddTemplateFiles(Template.Files, Template.SharedDirectory));
        }
        Template.Files.Sort();
        Templates.Add(MoveTemp(Template));
    }

    Templates.Sort([](const FProjectTemplate& A, const FProjectTemplate& B)
    {
        return A.Name < B.Name;
    });
    return Templates;
}

TResult<void> FProjects::AddTemplateFiles(TArray<FString>& Files, FStringView Directory)
{
    const TResult<TArray<FString>> Found = FFileSystem::ListFiles(Directory, true);
    ENGINE_RETURN_IF_ERROR(Found);
    const int32 RootLength = FPath::Normalize(Directory).Len() + 1;
    for (const FString& File : Found.GetValue())
    {
        const FString RelativePath = FPath::Normalize(File).RightChop(RootLength);
        if (RelativePath != TemplateFileName && RelativePath != PictureFileName)
        {
            Files.AddUnique(RelativePath);
        }
    }
    return {};
}

TResult<FString> FProjects::CreateFromTemplate(const FProjectTemplate& Template, FStringView ProjectName, FStringView ParentDirectory, FStringView EngineDirectory)
{
    ENGINE_RETURN_IF_ERROR(ValidateNewName(ProjectName));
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
    for (const FString& RelativePath : Template.Files)
    {
        const FString OwnFile = FPath::Combine(Template.Directory, RelativePath);
        const FString SourceFile = FFileSystem::IsFile(OwnFile) ? OwnFile : FPath::Combine(Template.SharedDirectory, RelativePath);
        const FString TargetFile = FPath::Combine(ProjectDirectory, RelativePath.Replace("__ProjectName__", ProjectName));

        const TResult<FString> Contents = FFileSystem::ReadTextFile(SourceFile);
        ENGINE_RETURN_IF_ERROR(Contents);

        const FString Expanded = Contents.GetValue()
                                     .Replace("{{ProjectName}}", ProjectName)
                                     .Replace("{{ProjectId}}", ProjectId)
                                     .Replace("{{EngineDirectory}}", EngineDirectory);

        ENGINE_RETURN_IF_ERROR(FFileSystem::WriteTextFile(TargetFile, Expanded));
    }
    return {};
}
