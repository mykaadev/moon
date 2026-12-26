#pragma once

#include "Core/CoreMinimal.h"
#include "Projects/Types/FProjectDescriptor.h"
#include "Projects/Types/FProjectTemplate.h"

// Reads, writes and checks .project files, and makes projects from templates
class LProjectsLibrary final
{
public: // Functions
    LProjectsLibrary() = delete;

    /** Reads and validates a .project file */
    [[nodiscard]] static TResult<FProjectDescriptor> LoadDescriptor(FStringView FilePath);

    /** Writes Descriptor to FilePath, and replaces the file when it exists */
    static TResult<void> SaveDescriptor(const FProjectDescriptor& Descriptor, FStringView FilePath);

    /** Checks that Name can name a project, as a folder, C++ prefix and target name */
    [[nodiscard]] static TResult<void> ValidateName(FStringView Name);

    /** Checks that Name can name a project that gets C++ code; ValidateName allows more, so older projects still open */
    [[nodiscard]] static TResult<void> ValidateNewName(FStringView Name);

    /** The build target of the game for ProjectName, such as "SandboxGame" */
    [[nodiscard]] static FString GetGameTargetName(FStringView ProjectName);

    /** The name of the editor program built for the project ProjectName, such as "SandboxEditor" */
    [[nodiscard]] static FString GetEditorTargetName(FStringView ProjectName);

    /** The only .project file directly in Directory; empty when there is none, or more than one */
    [[nodiscard]] static FString FindProjectFile(FStringView Directory);

    /** True when the project has C++ of its own, a module with build rules in Source */
    [[nodiscard]] static bool HasCode(FStringView ProjectDirectory);

    /** Gives a project with no C++ a module to write it in, from Templates/Code */
    static TResult<void> AddCode(FStringView ProjectDirectory, FStringView ProjectName, FStringView EngineDirectory);

    /** The branch Directory is on, or its commit when detached; empty outside a repository */
    [[nodiscard]] static FString FindSourceBranch(FStringView Directory);

    /** Every template directly in TemplatesDirectory, sorted by name */
    [[nodiscard]] static TResult<TArray<FProjectTemplate>> FindTemplates(FStringView TemplatesDirectory);

    /** Creates a project from Template and returns its .project path; fails if not allowed */
    [[nodiscard]] static TResult<FString> CreateFromTemplate(const FProjectTemplate& Template, FStringView ProjectName, FStringView ParentDirectory, FStringView EngineDirectory);

private: // Functions
    /** Adds the files in Directory to Files, but not a template's description and picture */
    static TResult<void> AddTemplateFiles(TArray<FString>& Files, FStringView Directory);

    /** Copies Template's files into ProjectDirectory and fills in the placeholders */
    static TResult<void> CopyTemplateFiles(const FProjectTemplate& Template, FStringView ProjectDirectory, FStringView ProjectName, FStringView ProjectId, FStringView EngineDirectory);

    /** Removes what a failed creation copied into ProjectDirectory */
    static void RemoveCopiedFiles(FStringView ProjectDirectory, bool bDirectoryExisted);

    /** The names of the engine's modules, programs and third-party libraries, which the build writes */
    [[nodiscard]] static TArrayView<const FStringView> GetReservedNames();

    /** The names that the C# rule of a module cannot have, which the build writes */
    [[nodiscard]] static TArrayView<const FStringView> GetReservedRuleNames();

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
