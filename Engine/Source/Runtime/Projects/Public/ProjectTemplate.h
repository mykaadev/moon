#pragma once

#include "CoreMinimal.h"

// A folder of files that new projects are made from. The folder holds a Template.toml
// that describes it
//
//     [Template]
//     Name = "Blank"
//     Description = "An empty game with one gameplay module."
//
// Every other file is copied into the new project. While copying:
//   - "__ProjectName__" in file and folder names becomes the project name
//   - "{{ProjectName}}", "{{ProjectId}}" and "{{EngineDirectory}}" in file contents
//     become the project name, a new GUID, and the engine folder
struct FProjectTemplate final
{
public: // Functions
    /** Every template directly in TemplatesDirectory, sorted by name */
    [[nodiscard]] static TResult<TArray<FProjectTemplate>> FindAll(FStringView TemplatesDirectory);

    /**
     * Creates ParentDirectory/ProjectName from this template and returns the path of the
     * new .project file. Fails, and leaves no files behind, when the project folder already
     * has content or a file cannot be written
     */
    [[nodiscard]] TResult<FString> CreateProject(FStringView ProjectName, FStringView ParentDirectory, FStringView EngineDirectory) const;

private:
    /** Copies the template files into ProjectDirectory and fills in the placeholders */
    TResult<void> CopyFiles(FStringView ProjectDirectory, FStringView ProjectName, FStringView ProjectId, FStringView EngineDirectory) const;

public: // Variables
    /** The name shown to people */
    FString Name;

    /** What a project made from this template contains */
    FString Description;

    /** The template folder */
    FString Directory;

private:
    /** The file that describes a template */
    static constexpr FStringView DescriptionFileName = "Template.toml";
};
