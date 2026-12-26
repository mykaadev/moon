#include "CLI/Mcp/Objects/MMcpServer.h"
#include "Core/Json/Libraries/LJsonReaderLibrary.h"

#include <doctest/doctest.h>

// A server whose editor writes down what it is asked
class MTestMcpServer final
{
public: // Functions
    /** The answer to Line, read, which must be one */
    [[nodiscard]] FJsonValue Ask(FStringView Line)
    {
        const TOptional<FString> Answer = Server.Answer(Line);
        REQUIRE(Answer.IsSet());
        CHECK_FALSE(Answer->Contains("\n"));
        const TResult<FJsonValue> Read = LJsonReaderLibrary::Read(Answer.GetValue());
        REQUIRE(Read.IsOk());
        return *Read;
    }

    /** What the editor was asked last */
    FString Request;

    /** What the editor answers */
    TResult<FString> Reply = FString(R"({"ok":true,"text":"Two\nlines"})");

    /** The server */
    MMcpServer Server = MMcpServer([this](const FString& InRequest, const FJsonValue&)
    {
        Request = InRequest;
        return Reply;
    });
};

TEST_CASE("The assistant server answers newer clients without a greeting")
{
    MTestMcpServer Test;
    const FJsonValue Found = Test.Ask(R"({"jsonrpc":"2.0","id":1,"method":"server/discover","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{}}}})");
    for (const char* Key : {"supportedVersions", "capabilities", "ttlMs", "cacheScope"})
    {
        CAPTURE(Key);
        CHECK(Found.Find("result")->Find(Key) != nullptr);
    }
    CHECK(Found.Find("result")->FindText("resultType") == "complete");
    const FJsonValue Future = Test.Ask(R"({"jsonrpc":"2.0","id":2,"method":"tools/list","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2099-01-01"}}})");
    CHECK(Future.Find("error")->Find("code")->Text == "-32022");
    CHECK(Future.Find("error")->Find("data")->Find("supported")->Items[0].Text == "2026-07-28");
}

TEST_CASE("The assistant server passes a call on to the editor, and its answer back")
{
    MTestMcpServer Test;
    const FStringView Call = R"({"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"read","arguments":{"commands":[{"id":"entity.list"}]}}})";
    const FJsonValue Good = Test.Ask(Call);
    CHECK(Test.Request.Contains(R"("tool":"read")"));
    CHECK(Test.Request.Contains(R"("inputs":{"commands":[{"id":"entity.list"}]})"));
    CHECK(Good.Find("result")->Find("content")->Items[0].FindText("text") == "Two\nlines");
    CHECK(Good.Find("result")->Find("isError")->Text == "false");

    // A closed editor is an answer for the model to read
    Test.Reply = MakeError("The editor does not answer.");
    const FJsonValue Bad = Test.Ask(Call);
    CHECK(Bad.Find("result")->Find("isError")->Text == "true");
    CHECK(Bad.Find("result")->Find("content")->Items[0].FindText("text") == "The editor does not answer.");
}
