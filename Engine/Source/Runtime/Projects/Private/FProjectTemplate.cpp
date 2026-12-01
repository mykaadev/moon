#include "FProjectTemplate.h"

#include "FileSystem/FFileSystem.h"
#include "FileSystem/FPath.h"
#include "FProjectDescriptor.h"

#include <toml.hpp>

#include <string>

TResult<TArray<FProjectTemplate>> FProjectTemplate::FindAll(FStringView TemplatesDirectory)
{
    const TResult<TArray<FString>> Directories = FFileSystem::ListDirectories(TemplatesDirectory);
    if (Directories.IsError())
    {
        return Directories.GetError();
    }

    TArray<FProjectTemplate> Templates;
    for (const FString& Directory : Directories.GetValue())
    {
        const FString DescriptionPath = FPath::Combine(Directory, DescriptionFileName);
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

TResult<FString> FProjectTemplate::CreateProject(FStringView ProjectName, FStringView ParentDirectory, FStringView EngineDirectory) const
{
    if (const TResult<void> NameCheck = FProjectDescriptor::ValidateName(ProjectName); NameCheck.IsError())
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

    const TResult<void> Copied = CopyFiles(ProjectDirectory, ProjectName, ProjectId, EngineFolder);
    if (Copied.IsError())
    {
        if (!bDirectoryExisted)
        {
            (void)FFileSystem::DeleteDirectoryRecursively(ProjectDirectory);
        }
        return Copied.GetError();
    }

    const FString ProjectFile = FPath::Combine(ProjectDirectory, FString::Format("{}.{}", ProjectName, FProjectDescriptor::FileExtension));
    if (!FFileSystem::IsFile(ProjectFile))
    {
        return MakeError("The template '{}' did not produce a '{}' file. Add one to the template.", Name, FPath::GetFileName(ProjectFile));
    }
    return ProjectFile;
}

TResult<void> FProjectTemplate::CopyFiles(FStringView ProjectDirectory, FStringView ProjectName, FStringView ProjectId, FStringView EngineDirectory) const
{
    const TResult<TArray<FString>> Files = FFileSystem::ListFiles(Directory, true);
    if (Files.IsError())
    {
        return Files.GetError();
    }

    const FString TemplateRoot = FPath::Normalize(Directory);
    for (const FString& SourceFile : Files.GetValue())
    {
        const FString RelativePath = FPath::Normalize(SourceFile).RightChop(TemplateRoot.Len() + 1);
        if (RelativePath == DescriptionFileName)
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
