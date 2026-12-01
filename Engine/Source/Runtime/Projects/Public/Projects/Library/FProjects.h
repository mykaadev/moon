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

    /** Every template directly in TemplatesDirectory, sorted by name */
    [[nodiscard]] static TResult<TArray<FProjectTemplate>> FindTemplates(FStringView TemplatesDirectory);

    /**
     * Creates ParentDirectory/ProjectName from Template and returns the path of the new
     * .project file. Fails, and leaves no files behind, when the project folder already has
     * content or a file cannot be written
     */
    [[nodiscard]] static TResult<FString> CreateFromTemplate(const FProjectTemplate& Template, FStringView ProjectName, FStringView ParentDirectory, FStringView EngineDirectory);

private:
    /** Copies Template's files into ProjectDirectory and fills in the placeholders */
    static TResult<void> CopyTemplateFiles(const FProjectTemplate& Template, FStringView ProjectDirectory, FStringView ProjectName, FStringView ProjectId, FStringView EngineDirectory);

private: // Variables
    /** The longest project name, in characters */
    static constexpr int32 MaxNameLength = 32;

    /** The file that describes a template */
    static constexpr FStringView TemplateFileName = "Template.toml";
};
