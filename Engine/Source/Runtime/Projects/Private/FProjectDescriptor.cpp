#include "FProjectDescriptor.h"

#include "FileSystem/FFileSystem.h"
#include "FileSystem/FPath.h"

#include <toml.hpp>

#include <optional>
#include <sstream>
#include <string>

TResult<FProjectDescriptor> FProjectDescriptor::Load(FStringView FilePath)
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

    if (const std::optional<std::string> StartupData = Project["StartupData"].value<std::string>())
    {
        const TOptional<FAssetId> Id = FAssetId::Parse(FStringView(StartupData->c_str()));
        if (!Id.IsSet())
        {
            return MakeError("'{}': the StartupData '{}' is not an asset id.", FilePath, *StartupData);
        }
        Descriptor.StartupData = Id.GetValue();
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
            FilePath, Descriptor.Name, FileBaseName, FileExtension);
    }

    return Descriptor;
}

TResult<void> FProjectDescriptor::Save(FStringView FilePath) const
{
    if (const TResult<void> NameCheck = ValidateName(Name); NameCheck.IsError())
    {
        return NameCheck.GetError();
    }

    toml::table Project{
        {"Name", Name.ToStdString()},
        {"Id", Id.ToString().ToStdString()},
        {"Version", Version.ToStdString()},
        {"Description", Description.ToStdString()},
    };
    if (StartupData.IsValid())
    {
        Project.insert("StartupData", StartupData.ToString().ToStdString());
    }
    if (StartupScene.IsValid())
    {
        Project.insert("StartupScene", StartupScene.ToString().ToStdString());
    }
    const toml::table Root{{"Project", Project}};

    std::ostringstream Stream;
    Stream << toml::toml_formatter(Root, toml::format_flags::allow_unicode_strings) << '\n';
    return FFileSystem::WriteTextFile(FilePath, FString(Stream.str()));
}

TResult<void> FProjectDescriptor::ValidateName(FStringView Name)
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

    // Build target names that the engine already uses
    static constexpr FStringView ReservedNames[] = {
        "Core",
        "Assets",
        "Authoring",
        "UI",
        "Engine",
        "Projects",
        "GameProgram",
        "Launcher",
        "EngineSettings",
        "doctest",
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
