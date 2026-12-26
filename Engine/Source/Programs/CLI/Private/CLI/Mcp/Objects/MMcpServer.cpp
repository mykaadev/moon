#include "CLI/Mcp/Objects/MMcpServer.h"

#include "Core/Json/Libraries/LJsonReaderLibrary.h"
#include "Core/Json/Libraries/LJsonWriterLibrary.h"

/** The protocol that is spoken without a greeting */
static constexpr FStringView ModernVersion = "2026-07-28";

/** The protocols that begin with a greeting, the newest first */
static constexpr FStringView GreetingVersions[] = {"2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05"};

/** The keys under which newer clients tell about themselves in each message */
static constexpr FStringView VersionKey = "io.modelcontextprotocol/protocolVersion";
static constexpr FStringView ClientKey = "io.modelcontextprotocol/clientInfo";
static constexpr FStringView ServerKey = "io.modelcontextprotocol/serverInfo";

/** What is wrong with a request, as JSON-RPC and the protocol number it */
static constexpr int32 NotJson = -32700;
static constexpr int32 NotRequest = -32600;
static constexpr int32 NoSuchMethod = -32601;
static constexpr int32 WrongInputs = -32602;
static constexpr int32 WrongVersion = -32022;

/** What the client's model reads first */
static constexpr FStringView Instructions =
    "These tools work in the open editor of a game made with the moon engine. Everything is a command, such as entity.list. Search with "
    "find_commands first. Run commands that only read with read, and others with change. Start with the commands editor.state and "
    "entity.list. Names of entities can repeat, so give the number from entity.list, such as #12. capture.picture shows you the viewport. To "
    "try the game: play.start, then script.expect with within to wait until something is so, then play.stop.";

/** The name and version of this program, as JSON */
static FString GetServerInfo()
{
    return LJsonWriterLibrary::Object({FJsonField("name", LJsonWriterLibrary::String("moon")), FJsonField("version", LJsonWriterLibrary::String("1"))});
}

/** What this program offers, as JSON */
static FString GetAbilities()
{
    return R"({"tools":{}})";
}

MMcpServer::MMcpServer(FAsk InAsk)
    : Ask(MoveTemp(InAsk))
{
}

TOptional<FString> MMcpServer::Answer(FStringView Line)
{
    if (Line.TrimStartAndEnd().IsEmpty())
    {
        return {};
    }
    const TResult<FJsonValue> Message = LJsonReaderLibrary::Read(Line);
    if (Message.IsError())
    {
        return MakeProblem(FJsonValue(), NotJson, Message.GetError().Message);
    }
    const FJsonValue* const Id = Message->Find("id");
    const FString Method = Message->FindText("method");
    if (Message->Type != EJsonType::Object || (Method.IsEmpty() && Id == nullptr))
    {
        return MakeProblem(FJsonValue(), NotRequest, "A message is an object with a method.");
    }

    // A message without an id only tells something
    if (Id == nullptr || Method.IsEmpty())
    {
        return {};
    }
    if (Id->Type != EJsonType::String && Id->Type != EJsonType::Number)
    {
        return MakeProblem(FJsonValue(), NotRequest, "The id of a request is a text or a number.");
    }

    const FJsonValue* const Given = Message->Find("params");
    const FJsonValue Inputs = Given != nullptr ? *Given : FJsonValue();
    if (Method == "initialize")
    {
        return Greet(*Id, Inputs);
    }

    // Newer clients tell the version with each message
    const FJsonValue* const About = Inputs.Find("_meta");
    const FString Version = About != nullptr ? About->FindText(VersionKey) : FString();
    const bool bModern = !Version.IsEmpty() || Method == "server/discover";
    if (!Version.IsEmpty() && Version != ModernVersion)
    {
        TArray<FString> Supported = {LJsonWriterLibrary::String(ModernVersion)};
        for (const FStringView Older : GreetingVersions)
        {
            Supported.Add(LJsonWriterLibrary::String(Older));
        }
        return MakeProblem(*Id, WrongVersion, "Unsupported protocol version",
            LJsonWriterLibrary::Object({FJsonField("supported", LJsonWriterLibrary::Array(Supported)), FJsonField("requested", LJsonWriterLibrary::String(Version))}));
    }
    if (const FJsonValue* const Info = About != nullptr ? About->Find(ClientKey) : nullptr)
    {
        Client = Info->FindText("name");
    }

    if (Method == "server/discover")
    {
        return MakeResult(*Id,
            {FJsonField("supportedVersions", LJsonWriterLibrary::Array({LJsonWriterLibrary::String(ModernVersion)})),
                FJsonField("capabilities", GetAbilities()), FJsonField("instructions", LJsonWriterLibrary::String(Instructions)),
                FJsonField("ttlMs", "3600000"), FJsonField("cacheScope", LJsonWriterLibrary::String("public"))},
            true);
    }
    if (Method == "tools/list")
    {
        TArray<FJsonField> Fields = {FJsonField("tools", GetTools())};
        if (bModern)
        {
            Fields.Add(FJsonField("ttlMs", "3600000"));
            Fields.Add(FJsonField("cacheScope", LJsonWriterLibrary::String("public")));
        }
        return MakeResult(*Id, MoveTemp(Fields), bModern);
    }
    if (Method == "tools/call")
    {
        return CallTool(*Id, Inputs, bModern);
    }
    if (Method == "ping" && !bModern)
    {
        return MakeResult(*Id, {}, false);
    }
    return MakeProblem(*Id, NoSuchMethod, FString::Format("There is no method '{}'.", Method));
}

FString MMcpServer::Greet(const FJsonValue& Id, const FJsonValue& Inputs)
{
    if (const FJsonValue* const Info = Inputs.Find("clientInfo"))
    {
        Client = Info->FindText("name");
    }

    // A version that is not known here gets the newest one that is, and the client decides
    const FString Asked = Inputs.FindText("protocolVersion");
    FStringView Version = GreetingVersions[0];
    for (const FStringView Known : GreetingVersions)
    {
        Version = Asked == Known ? Known : Version;
    }
    return MakeResult(Id,
        {FJsonField("protocolVersion", LJsonWriterLibrary::String(Version)), FJsonField("capabilities", GetAbilities()),
            FJsonField("serverInfo", GetServerInfo()), FJsonField("instructions", LJsonWriterLibrary::String(Instructions))},
        false);
}

FString MMcpServer::GetTools()
{
    return LJsonWriterLibrary::Array({
        R"({"name":"find_commands","title":"Find Commands",)"
        R"("description":"Finds commands of the editor by words, or tells everything about one command with its id. Without inputs it lists the groups of commands.",)"
        R"("inputSchema":{"type":"object","properties":{)"
        R"("search":{"type":"string","description":"Words that the id, title or description has, such as 'material'"},)"
        R"("id":{"type":"string","description":"The id of one command, such as 'entity.list', for its inputs"}},"additionalProperties":false},)"
        R"("annotations":{"readOnlyHint":true,"openWorldHint":false}})",
        R"({"name":"read","title":"Read from the Editor",)"
        R"("description":"Runs commands that only read, in order, and stops at the first that fails. A list gives 50 rows unless the input 'count' asks for more.",)"
        R"("inputSchema":{"type":"object","properties":{"commands":{"type":"array","minItems":1,"items":{"type":"object","properties":{)"
        R"("id":{"type":"string","description":"The id of the command, such as 'entity.list'"},)"
        R"("inputs":{"type":"object","description":"Its inputs by name, such as {\"search\":\"Lamp\"}"}},"required":["id"],"additionalProperties":false}}},)"
        R"("required":["commands"],"additionalProperties":false},)"
        R"("annotations":{"readOnlyHint":true,"openWorldHint":false}})",
        R"({"name":"change","title":"Change in the Editor",)"
        R"("description":"Runs any commands in order, and stops at the first that fails. Edits of the open scene that are next to each other are one undo step: when one fails, all of them are taken back, and later the command edit.undo takes the step back. A command that waits, such as script.wait, ends that step. Changes of files, such as asset.rename, have a history of their own: asset.undo. Nothing is saved before file.saveAll.",)"
        R"("inputSchema":{"type":"object","properties":{"title":{"type":"string","description":"What the person reads in the undo history, such as 'Place Lamps'"},)"
        R"("commands":{"type":"array","minItems":1,"items":{"type":"object","properties":{)"
        R"("id":{"type":"string","description":"The id of the command, such as 'entity.create'"},)"
        R"("inputs":{"type":"object","description":"Its inputs by name, such as {\"name\":\"Lamp\",\"location\":[0,0,300]}"}},"required":["id"],"additionalProperties":false}}},)"
        R"("required":["commands"],"additionalProperties":false},)"
        R"("annotations":{"readOnlyHint":false,"destructiveHint":true,"openWorldHint":false}})",
    });
}

FString MMcpServer::CallTool(const FJsonValue& Id, const FJsonValue& Inputs, bool bModern) const
{
    const FString Tool = Inputs.FindText("name");
    if (Tool != "find_commands" && Tool != "read" && Tool != "change")
    {
        return MakeProblem(Id, WrongInputs, FString::Format("Unknown tool: {}", Tool));
    }
    const FJsonValue* const Given = Inputs.Find("arguments");
    const FString Request = LJsonWriterLibrary::Object({FJsonField("client", LJsonWriterLibrary::String(Client)),
        FJsonField("tool", LJsonWriterLibrary::String(Tool)), FJsonField("inputs", Given != nullptr ? Given->ToText() : FString("{}"))});
    const TResult<FString> Reply = Ask(Request, Id);

    // What went wrong in the editor is an answer that the model reads, not a broken request
    FString Text = Reply.IsError() ? Reply.GetError().Message : FString();
    bool bFailed = Reply.IsError();
    TArray<FString> Content;
    if (Reply.IsOk())
    {
        const TResult<FJsonValue> Read = LJsonReaderLibrary::Read(*Reply);
        bFailed = Read.IsError() || Read->Find("ok") == nullptr || Read->Find("ok")->Text != "true";
        Text = Read.IsOk() ? Read->FindText("text") : FString("The editor sent an answer that cannot be read. Build the project again.");
        const FJsonValue* const Pictures = Read.IsOk() ? Read->Find("pictures") : nullptr;
        for (int32 Index = 0; Pictures != nullptr && Index < Pictures->Items.Num(); ++Index)
        {
            Content.Add(LJsonWriterLibrary::Object({FJsonField("type", LJsonWriterLibrary::String("image")),
                FJsonField("data", LJsonWriterLibrary::String(Pictures->Items[Index].Text)), FJsonField("mimeType", LJsonWriterLibrary::String("image/png"))}));
        }
    }
    Content.Insert(LJsonWriterLibrary::Object({FJsonField("type", LJsonWriterLibrary::String("text")), FJsonField("text", LJsonWriterLibrary::String(Text))}), 0);
    return MakeResult(Id, {FJsonField("content", LJsonWriterLibrary::Array(Content)), FJsonField("isError", LJsonWriterLibrary::Bool(bFailed))}, bModern);
}

FString MMcpServer::MakeResult(const FJsonValue& Id, TArray<FJsonField> Fields, bool bModern)
{
    if (bModern)
    {
        Fields.Add(FJsonField("resultType", LJsonWriterLibrary::String("complete")));
        Fields.Add(FJsonField("_meta", LJsonWriterLibrary::Object({FJsonField(FString(ServerKey), GetServerInfo())})));
    }
    return LJsonWriterLibrary::Object({FJsonField("jsonrpc", LJsonWriterLibrary::String("2.0")), FJsonField("id", Id.ToText()),
        FJsonField("result", LJsonWriterLibrary::Object(Fields))});
}

FString MMcpServer::MakeProblem(const FJsonValue& Id, int32 Code, FStringView Message, FStringView Data)
{
    TArray<FJsonField> Fields = {FJsonField("code", LJsonWriterLibrary::Integer(Code)), FJsonField("message", LJsonWriterLibrary::String(Message))};
    if (!Data.IsEmpty())
    {
        Fields.Add(FJsonField("data", FString(Data)));
    }
    return LJsonWriterLibrary::Object({FJsonField("jsonrpc", LJsonWriterLibrary::String("2.0")), FJsonField("id", Id.ToText()),
        FJsonField("error", LJsonWriterLibrary::Object(Fields))});
}
