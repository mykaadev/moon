#pragma once

#include "CoreMinimal.h"
#include "Projects/Data/FProjectDescriptor.h"
#include "Projects/Data/FProjectTemplate.h"

// Reads, writes and checks .project files, finds project templates, and makes new projects from them
class FProjects final
{
public: // Functions
    FProjects() = delete;

    /** Reads and validates a .project file */
    [[nodiscard]] static TResult<FProjectDescriptor> LoadDescriptor(FStringView FilePath);

    /** Writes Descriptor to FilePath, and replaces the file when it exists */
    static TResult<void> SaveDescriptor(const FProjectDescriptor& Descriptor, FStringView FilePath);

    /**
     * Checks that Name can name a project. The name becomes a folder, a C++ class prefix
     * and build target names, so it starts with a letter, contains only letters, digits
     * and underscores, has at most 32 characters, and is not a name that the engine build
     * already uses
     */
    [[nodiscard]] static TResult<void> ValidateName(FStringView Name);

    /** The build target of the game for ProjectName, such as "SandboxGame"; the executable is named "Sandbox" */
    [[nodiscard]] static FString GetGameTargetName(FStringView ProjectName);

    /** The name of the editor program built for the project ProjectName, such as "SandboxEditor" */
    [[nodiscard]] static FString GetEditorTargetName(FStringView ProjectName);

    /** The only .project file directly in Directory; empty when there is none, or more than one */
    [[nodiscard]] static FString FindProjectFile(FStringView Directory);

    /**
     * True when the project in ProjectDirectory has C++ of its own, a module with build rules in its Source folder.
     * The ready-made programs of the engine open one without
     */
    [[nodiscard]] static bool HasCode(FStringView ProjectDirectory);

    /** Gives the project ProjectName, which has no C++ yet, a module to write it in, from the files in Templates/Code of the engine */
    static TResult<void> AddCode(FStringView ProjectDirectory, FStringView ProjectName, FStringView EngineDirectory);

    /** The branch Directory is on: the nearest .git/HEAD above it names it, or its commit when detached; empty outside a repository */
    [[nodiscard]] static FString FindSourceBranch(FStringView Directory);

    /** Every template directly in TemplatesDirectory, sorted by name */
    [[nodiscard]] static TResult<TArray<FProjectTemplate>> FindTemplates(FStringView TemplatesDirectory);

    /**
     * Creates ParentDirectory/ProjectName from Template and returns the path of the new
     * .project file. Fails when the name is not allowed or the project folder already has
     * content; fails and removes what it copied when a file cannot be written or the template
     * has no .project file
     */
    [[nodiscard]] static TResult<FString> CreateFromTemplate(const FProjectTemplate& Template, FStringView ProjectName, FStringView ParentDirectory, FStringView EngineDirectory);

private: // Functions
    /** Adds the files in Directory to Files, relative to it, but not the description and the picture of a template */
    static TResult<void> AddTemplateFiles(TArray<FString>& Files, FStringView Directory);

    /** Copies Template's files into ProjectDirectory and fills in the placeholders */
    static TResult<void> CopyTemplateFiles(const FProjectTemplate& Template, FStringView ProjectDirectory, FStringView ProjectName, FStringView ProjectId, FStringView EngineDirectory);

    /** Removes what a failed creation copied into ProjectDirectory, keeping the folder when it existed before */
    static void RemoveCopiedFiles(FStringView ProjectDirectory, bool bDirectoryExisted);

    /** The names of the engine's modules, programs and third-party libraries, which the build writes */
    [[nodiscard]] static TArrayView<const FStringView> GetReservedNames();

private: // Variables
    /** The longest project name, in characters */
    static constexpr int32 MaxNameLength = 32;

    /** The file that describes a template */
    static constexpr FStringView TemplateFileName = "Template.toml";

    /** The picture of a template, beside its description */
    static constexpr FStringView PictureFileName = "Picture.png";

    /** The folder beside the templates with the files that every project gets */
    static constexpr FStringView SharedFolderName = "Shared";

    /** The folder of the engine with the files that a project gets with its first C++ */
    static constexpr FStringView CodeFolder = "Templates/Code";
};
