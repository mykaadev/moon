#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Json/Types/FJsonValue.h"
#include "McpEditor/Assistants/Types/EAssistantAccess.h"
#include "McpEditor/Assistants/Types/FAssistantCall.h"

// What an AI program asked for, while the editor works on it. It waits until the scene is loaded and until the person lets
// go of what they change. Edits next to each other are one undo step, and every other command gets a frame of its own
class MAssistantWork final
{
public: // Functions
    /** Reads Request, one line of JSON. Nothing runs before the first Update */
    MAssistantWork(class MCommandRegistry& InCommands, EAssistantAccess Access, FStringView Request);

    MAssistantWork(const MAssistantWork&) = delete;
    MAssistantWork& operator=(const MAssistantWork&) = delete;

    /** Goes on, unless bLoading; true once the answer is there. bDragging is true while the request holds a mouse button */
    bool Update(bool bLoading, bool bDragging);

    /** Ends before the next command, and tells the program Reason */
    void Stop(FStringView Reason);

    /** What it does now, such as "Command 2 of 3: entity.create", or why it waits */
    [[nodiscard]] FString GetStatus() const;

    /** How long it has worked, in seconds */
    [[nodiscard]] double GetSeconds() const;

    /** What was asked for and, once Update gave true, the answer */
    [[nodiscard]] const FAssistantCall& GetCall() const { return Call; }

private: // Functions
    /** Reads the list of commands in Inputs, and refuses all of it when one is unknown or not allowed */
    [[nodiscard]] TResult<void> ReadCommands(const FJsonValue& Inputs, EAssistantAccess Access);

    /** Why nothing can run now, or empty */
    [[nodiscard]] FString GetReasonToWait(bool bLoading, bool bDragging) const;

    /** Runs the next command, or all edits from there on that are next to each other */
    [[nodiscard]] TResult<void> RunNext();

    /** Runs the edits from the next command on as one undo step; when one fails, takes all of them back */
    [[nodiscard]] TResult<void> RunEdits();

    /** The undo history that the command at Index records into, or null */
    [[nodiscard]] class ICommandHistory* FindHistory(int32 Index) const;

    /** Runs the command at Index and adds what it answers, unless it goes on: then Later is set */
    [[nodiscard]] TResult<void> RunCommand(int32 Index);

    /** Adds what the command at Index answers at the end */
    [[nodiscard]] TResult<void> AddAnswer(int32 Index, TResult<struct FCommandResult> Result);

    /** Ends with what the commands answered, and with Problem when something went wrong */
    void Finish(const TResult<void>& Problem);

private: // Variables
    /** The most seconds to wait for the scene or for the person */
    static constexpr double MaxWaitSeconds = 30.0;

    /** The most characters of one answer, so that a long one does not fill the memory of the AI program */
    static constexpr int32 MaxAnswer = 60000;

    /** The most pictures of one answer, each of which costs an AI program much */
    static constexpr int32 MaxPictures = 8;

    /** The commands of the editor */
    class MCommandRegistry& Commands;

    /** The commands to run, each an object with an id and inputs */
    TArray<FJsonValue> Items;

    /** Their ids */
    TArray<FString> Ids;

    /** What the commands that ran answered */
    TArray<FString> Answers;

    /** The title in the undo history */
    FString Title;

    /** What was asked for, and the answer */
    FAssistantCall Call;

    /** The command that runs next */
    int32 Next = 0;

    /** Gives the result of the command Next while that one goes on, else not set */
    TFunction<TOptional<TResult<struct FCommandResult>>()> Later;

    /** When it began */
    uint64 StartedAt = 0;

    /** Why it waits, or empty */
    FString Waits;

    /** When it began to wait, or 0 */
    uint64 WaitStart = 0;

    /** True once the answer is there */
    bool bDone = false;
};
