#pragma once

#include "Application/CommandBar/Objects/MCommandBarSource.h"
#include "Core/CoreMinimal.h"

// The command bar's own rows: commands, settings and the typed line
class FCommandBarLines final : public MCommandBarSource
{
public: // Functions
    /** Rows for InApplication's commands and settings */
    explicit FCommandBarLines(class MApplication& InApplication);

    /** Adds a row for each setting, which puts its name in the search; off where another source shows settings */
    void SetSettingRows(bool bShown) { bSettingRows = bShown; }

    /** The commands */
    [[nodiscard]] class MCommandRegistry& GetCommands() const { return Commands; }

    void Find(class FCommandBarSearch& Search) override;
    void FindEmpty(class FCommandBarSearch& Search) override;
    void FindFirst(class FCommandBarSearch& Search) override;
    [[nodiscard]] TOptional<TResult<FString>> Run(const FCommandBarItem& Item) override;
    [[nodiscard]] FString GetScope(FStringView Sign) const override;

    /** The line that waits for Command's required values, or empty when it needs none */
    [[nodiscard]] static FString GetLineToFill(const struct FCommandDesc& Command);

private: // Functions
    /** Adds the commands of Commands */
    void AddCommands(class FCommandBarSearch& Search);

    /** Adds the settings, when they have rows here */
    void AddSettings(class FCommandBarSearch& Search);

    /** What the bar shows of Result; a list goes to the log */
    [[nodiscard]] static FString ShowAnswer(const struct FCommandResult& Result);

    /** Runs a typed line as a command, or as the console does */
    [[nodiscard]] TResult<FString> RunLine(const FString& Line);

private: // Variables
    /** The application */
    class MApplication& Application;

    /** Its commands */
    class MCommandRegistry& Commands;

    /** True when settings have rows here */
    bool bSettingRows = true;
};
