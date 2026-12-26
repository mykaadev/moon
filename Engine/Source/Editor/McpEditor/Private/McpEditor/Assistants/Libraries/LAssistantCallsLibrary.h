#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Json/Types/FJsonValue.h"
#include "McpEditor/Assistants/Types/FAssistantCall.h"

// The words between an AI program and the commands of the editor: what a program can find, how it gives inputs, and what it reads
class LAssistantCallsLibrary final
{
public: // Functions
    LAssistantCallsLibrary() = delete;

    /** The answer to Call for the AI program, as one line of JSON */
    [[nodiscard]] static FString GetReply(const FAssistantCall& Call);

    /** Finds commands for Inputs: one by its id, those that have words, or the groups of commands */
    [[nodiscard]] static TResult<FString> FindCommands(const class MCommandRegistry& Commands, const FJsonValue& Inputs);

    /** The inputs of a command, from JSON */
    [[nodiscard]] static TResult<class FCommandArguments> ReadInputs(const struct FCommandDesc& Command, const FJsonValue& Item);

    /** Result as text: its message, then its list with a tab between the values of a row */
    [[nodiscard]] static FString GetText(const struct FCommandResult& Result);

private: // Functions
    /** Everything about Command: what it does, when it runs and each of its inputs */
    [[nodiscard]] static FString Describe(const struct FCommandDesc& Command);

private: // Variables
    /** The most commands that a search gives */
    static constexpr int32 MaxFound = 40;

    /** The most rows of a list when the request asks for no number */
    static constexpr FStringView DefaultCount = "50";
};
