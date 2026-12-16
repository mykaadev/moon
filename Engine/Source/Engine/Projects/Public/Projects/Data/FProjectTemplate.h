#pragma once

#include "CoreMinimal.h"

// A folder of files that new projects are made from. The folder holds a Template.toml
// that describes it
//
//     [Template]
//     Name = "Blank"
//     Description = "An empty game with one gameplay module."
//
// It can also hold Picture.png, which the Launcher shows on the card of the template.
// Every other file is copied into the new project, after the files of the folder Shared beside the
// template, which every project gets. A template replaces a shared file with one at the same place.
// While copying:
//   - "__ProjectName__" in file and folder names becomes the project name
//   - "{{ProjectName}}", "{{ProjectId}}" and "{{EngineDirectory}}" in file contents
//     become the project name, a new GUID, and the engine folder
//
// FProjects finds templates and makes projects from them
struct FProjectTemplate final
{
public: // Variables
    /** The name shown to people */
    FString Name;

    /** What a project made from this template contains */
    FString Description;

    /** The picture of a game made from this template, or empty */
    FString PictureFile;

    /** The template folder */
    FString Directory;

    /** The folder of the files that every template gives */
    FString SharedDirectory;

    /** The files a project gets, relative to Directory or SharedDirectory and sorted, such as "Source/__ProjectName__/CMakeLists.txt" */
    TArray<FString> Files;
};
