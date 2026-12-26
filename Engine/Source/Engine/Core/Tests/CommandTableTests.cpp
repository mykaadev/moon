#include "Core/Commands/Libraries/LCommandTablesLibrary.h"
#include "Core/Commands/Registries/MCommandRegistry.h"

#include <doctest/doctest.h>

// Commands with one that lists three fruits
class MTestFruitCommands final
{
public: // Functions
    /** Constructor */
    MTestFruitCommands()
    {
        FCommandDesc List("fruit.list", "List Fruits");
        List.Category = "Test";
        List.Description = "Lists fruits.";
        List.bReadsOnly = true;
        List.bAnswersList = true;
        List.Run = [this](const FCommandArguments&)
        {
            FCommandResult Result;
            FCommandTable& Table = Result.Table.Emplace();
            Table.Columns = {"Name", "Color", "Note"};
            Table.bNewestLast = bNewestLast;
            Table.Rows = {{"Apple", "red", ""}, {"Pear", "green", "soft"}, {"Red Currant", "red", ""}};
            return Result;
        };
        Commands.Register(MoveTemp(List));
    }

    /** The answer to Line, which must be one */
    [[nodiscard]] FCommandResult Run(FStringView Line)
    {
        const TResult<FCommandResult> Result = Commands.RunLine(Line, EChangeSource::Console);
        REQUIRE(Result.IsOk());
        return *Result;
    }

    /** The names of the rows that Line gives */
    [[nodiscard]] FString GetNames(FStringView Line)
    {
        TArray<FString> Names;
        for (const TArray<FString>& Row : Run(Line).Table->Rows)
        {
            Names.Add(Row[0]);
        }
        return FString::Join(Names, ", ");
    }

    /** The registry */
    MCommandRegistry Commands;

    /** Whether the list is one whose last rows matter most */
    bool bNewestLast = false;
};

TEST_CASE("A command that answers with a list can be searched and read in parts")
{
    MTestFruitCommands Fruits;
    CHECK(Fruits.GetNames("fruit.list") == "Apple, Pear, Red Currant");
    CHECK(Fruits.Run("fruit.list").Message == "3 rows.");
    CHECK(Fruits.GetNames("fruit.list --search=red") == "Apple, Red Currant");
    CHECK(Fruits.Run("fruit.list --search=red currant").Message == "1 row.");
    CHECK(Fruits.Run("fruit.list --search=plum").Message == "Nothing has 'plum'.");
    CHECK(Fruits.GetNames("fruit.list --count=2") == "Apple, Pear");
    CHECK(Fruits.Run("fruit.list --count=2").Message == "Rows 1 to 2 of 3.");
    CHECK(Fruits.GetNames("fruit.list --first=3 --count=2") == "Red Currant");
    CHECK(Fruits.Run("fruit.list --first=3 --count=2").Message == "Row 3 of 3.");
    CHECK(Fruits.Run("fruit.list --first=3 --count=2").Table->Total == 3);
    CHECK(Fruits.Run("fruit.list --first=9").Message == "The list has only 3 rows.");
    CHECK(Fruits.Commands.RunLine("fruit.list --count=0", EChangeSource::Console).IsError());
    CHECK(Fruits.Commands.RunLine("fruit.list --count=many", EChangeSource::Console).IsError());
}

TEST_CASE("Of a list that grows at its end, a part is the newest rows")
{
    MTestFruitCommands Fruits;
    Fruits.bNewestLast = true;
    CHECK(Fruits.GetNames("fruit.list --count=2") == "Pear, Red Currant");
    CHECK(Fruits.Run("fruit.list --count=2").Message == "Rows 2 to 3 of 3.");
    CHECK(Fruits.GetNames("fruit.list --first=1 --count=2") == "Apple, Pear");
}

TEST_CASE("A list is written with its columns under each other, and as JSON")
{
    MTestFruitCommands Fruits;
    CHECK(LCommandTablesLibrary::GetText(Fruits.Run("fruit.list"))
        == "3 rows.\nName         Color  Note\nApple        red\nPear         green  soft\nRed Currant  red");
    CHECK(LCommandTablesLibrary::GetText(FCommandResult("Done.")) == "Done.");
    const TArray<FJsonField> Fields = LCommandTablesLibrary::GetJson(*Fruits.Run("fruit.list --count=1").Table);
    REQUIRE(Fields.Num() == 2);
    CHECK(Fields[0].Key == "rows");
    CHECK(Fields[0].Value.Contains("\"Apple\""));
    CHECK(Fields[1].Key == "total");
    CHECK(Fields[1].Value == "3");
}

TEST_CASE("A command that cannot run now tells when it can, and a number input takes only numbers")
{
    MCommandRegistry Commands;
    FCommandDesc Wait("test.wait", "Wait");
    Wait.Category = "Test";
    Wait.Description = "Waits.";
    Wait.Inputs = {FCommandInput::MakeOptional("seconds", "number", "How long")};
    bool bReady = false;
    Wait.CanRun = [&bReady]()
    {
        return bReady;
    };
    Wait.RunsWhen = "while the game plays";
    Wait.Run = [](const FCommandArguments&)
    {
        return FCommandResult("Waited.");
    };
    Commands.Register(MoveTemp(Wait));
    const TResult<FCommandResult> Early = Commands.RunLine("test.wait", EChangeSource::Console);
    REQUIRE(Early.IsError());
    CHECK(Early.GetError().Message == "Wait works only while the game plays.");
    bReady = true;
    CHECK(Commands.RunLine("test.wait --seconds=1.5", EChangeSource::Console).IsOk());
    CHECK(Commands.RunLine("test.wait --seconds=long", EChangeSource::Console).IsError());
}
