#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Json/Types/FJsonValue.h"

// Answers an AI client in the Model Context Protocol: who this is, which tools there are, and what a tool answers. It speaks
// the protocol since 2026-07-28 and the ones before it, which begin with a greeting
class MMcpServer final
{
public: // Functions
    /** What asks the editor: a line of JSON in, the editor's answer out. The second value is the id of the client's request */
    using FAsk = TFunction<TResult<FString>(const FString& Request, const FJsonValue& Id)>;

    /** Constructor */
    explicit MMcpServer(FAsk InAsk);

    /** The answer to the message Line, one line of JSON, or unset when it wants none */
    [[nodiscard]] TOptional<FString> Answer(FStringView Line);

private: // Functions
    /** The answer to the greeting that clients before 2026-07-28 begin with */
    [[nodiscard]] FString Greet(const FJsonValue& Id, const FJsonValue& Inputs);

    /** The answer to a call of a tool */
    [[nodiscard]] FString CallTool(const FJsonValue& Id, const FJsonValue& Inputs, bool bModern) const;

    /** The tools, as JSON */
    [[nodiscard]] static FString GetTools();

    /** An answer that worked: Fields, with what newer clients want added when bModern */
    [[nodiscard]] static FString MakeResult(const FJsonValue& Id, TArray<struct FJsonField> Fields, bool bModern);

    /** An answer that says that the request is wrong */
    [[nodiscard]] static FString MakeProblem(const FJsonValue& Id, int32 Code, FStringView Message, FStringView Data = "");

private: // Variables
    /** Asks the editor */
    FAsk Ask;

    /** The name of the client, when it told one */
    FString Client;
};
