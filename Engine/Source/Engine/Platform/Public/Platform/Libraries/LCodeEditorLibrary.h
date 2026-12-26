#pragma once

#include "Core/CoreMinimal.h"

class MSettingRegistry;

// Opens code in the code editor that the user picked in the settings
class LCodeEditorLibrary final
{
public: // Values
    /** The setting that names the code editor, one of its choices */
    static constexpr FStringView EditorSetting = FStringView("ui.CodeEditor");

    /** The setting with the command line for the Command choice */
    static constexpr FStringView CommandSetting = FStringView("ui.CodeEditorCommand");

    /** The choices of the code editor setting */
    static constexpr FStringView Automatic = FStringView("Automatic");
    static constexpr FStringView Rider = FStringView("Rider");
    static constexpr FStringView VisualStudio = FStringView("Visual Studio");
    static constexpr FStringView VsCode = FStringView("VS Code");
    static constexpr FStringView Command = FStringView("Command");

public: // Functions
    LCodeEditorLibrary() = delete;

    /** Registers the two settings of the code editor in Settings */
    static void Register(MSettingRegistry& Settings);

    /** Opens Line of File; without that editor, the program of the system opens the file. Says what opened */
    static TResult<FString> OpenLine(const MSettingRegistry& Settings, FStringView File, int32 Line);

    /** Opens a solution, or its folder in VS Code. Says what opened */
    static TResult<FString> OpenSolution(const MSettingRegistry& Settings, FStringView Solution);

    /** The name of the code editor that opens a line, for people */
    [[nodiscard]] static FString GetName(const MSettingRegistry& Settings);

    /** The words of a command line; quotes keep a path with spaces together */
    [[nodiscard]] static TArray<FString> GetWords(FStringView CommandLine);

private: // Functions
    /** The chosen editor and its command line */
    [[nodiscard]] static FString GetEditor(const MSettingRegistry& Settings);
    [[nodiscard]] static FString GetCommand(const MSettingRegistry& Settings);

    /** The program and arguments that open Line of File in Editor, empty when it is not installed */
    [[nodiscard]] static TArray<FString> GetLineArguments(FStringView Editor, FStringView File, int32 Line);

    /** The editor that Automatic opens a line in: the first one installed, empty when there is none */
    [[nodiscard]] static FString FindFirstInstalled();

    /** The program of Editor where it is usually installed, empty when it is not there */
    [[nodiscard]] static FString FindProgram(FStringView Editor);

    /** The program inside the newest of the folders in Directory, as Directory/<folder>/Inside */
    [[nodiscard]] static FString FindInFolders(FStringView Directory, FStringView Inside);

    /** Starts Arguments, the program first */
    static TResult<void> Launch(TArray<FString> Arguments);
};
