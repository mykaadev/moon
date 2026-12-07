#pragma once

#include "CoreMinimal.h"
#include "ProjectBrowser/Data/FProjectBrowserData.h"

// The words the project browser shows: the build output, command lines, paths, times and project tiles
class FProjectBrowserText final
{
public: // Functions
    FProjectBrowserText() = delete;

    /** The Output panel: the build's state, its progress and its log */
    [[nodiscard]] static FOutputView GetOutput(const FProjectBrowserData& Data);

    /** The tone a line of build output is shown in, from what it tells */
    [[nodiscard]] static EUITone GetLineTone(FStringView Line);

    /** The command line that builds and runs Project */
    [[nodiscard]] static FString GetBuildCommand(const FProjectBrowserData& Data, const FProjectEntry& Project);

    /** The command line that makes the form's project */
    [[nodiscard]] static FString GetCreateCommand(const FProjectBrowserData& Data);

    /** The folders and files a new project gets, as a tree of text */
    [[nodiscard]] static FString GetNewProjectTree(const FProjectBrowserData& Data);

    /** What built the launcher: the compiler, CMake and ccache */
    [[nodiscard]] static TArray<FToolchainLine> GetToolchain();

    /** A path from the folder above the engine, when it is inside it */
    [[nodiscard]] static FString ShortenPath(const FProjectBrowserData& Data, FStringView Path);

    /** When a project was opened, as "Today, 14:05", "Yesterday", "3 days ago" and so on */
    [[nodiscard]] static FString FormatOpenedTime(int64 OpenedAt);

    /** A project tile's color, picked from the project's name */
    [[nodiscard]] static FColor GetTileColor(FStringView Name);

    /** Up to two initials of a project's name, for its tile */
    [[nodiscard]] static FString GetInitials(FStringView Name);
};
