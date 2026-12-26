#pragma once

#include "Core/CoreMinimal.h"
#include "Launcher/ProjectBrowser/Types/FProjectBrowserData.h"

// The words the project browser shows: build output, command lines, paths and times
class LProjectBrowserTextLibrary final
{
public: // Functions
    LProjectBrowserTextLibrary() = delete;

    /** The Output panel's header: the build's state and its progress */
    [[nodiscard]] static FOutputView GetOutput(const FProjectBrowserData& Data);

    /** The tone a line of build output is shown in, from what it tells */
    [[nodiscard]] static EUITone GetLineTone(FStringView Line);

    /** The command line that builds and runs Project */
    [[nodiscard]] static FString GetBuildCommand(const FProjectBrowserData& Data, const FProjectEntry& Project);

    /** The command line that makes the form's project */
    [[nodiscard]] static FString GetCreateCommand(const FProjectBrowserData& Data);

    /** The folders and files a new project gets, as a tree of text */
    [[nodiscard]] static FString GetNewProjectTree(const FProjectBrowserData& Data);

    /** A path from the folder above the engine, when it is inside it */
    [[nodiscard]] static FString ShortenPath(const FProjectBrowserData& Data, FStringView Path);

    /** When a project was opened, as "Today, 14:05", "Yesterday", "3 days ago" and so on */
    [[nodiscard]] static FString FormatOpenedTime(int64 OpenedAt);

    /** Up to two initials of a project's name, for its tile */
    [[nodiscard]] static FString GetInitials(FStringView Name);

private: // Functions
    /** Adds a line to Tree for each file and folder of the sorted Paths */
    static void AppendTree(FString& Tree, const TArray<FString>& Paths, FStringView Indent);
};
