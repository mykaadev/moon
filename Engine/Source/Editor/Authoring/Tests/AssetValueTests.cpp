#include "AssetValueTestTypes.h"
#include "MAuthoringTestProject.h"

// A project with the data asset Route
struct FRouteProject final
{
    FRouteProject()
    {
        Project.Types.RegisterStruct<FTestRoute>();
        (void)MAuthoringTestProject::WriteAsset(File, "Data", "# The way home\n[TestRoute]\nTitle = \"Home\"\n");
        REQUIRE(Project.Registry->Rescan().IsOk());
    }

    /** The data of the asset now */
    [[nodiscard]] FString Read() const { return *LAssetFileLibrary::LoadText(File); }

    /** What the command line Line, which must work, says */
    FString Run(FStringView Line)
    {
        const TResult<FCommandResult> Result = Project.Run(Line);
        const FString Error = Result.IsError() ? Result.GetError().Message : FString();
        REQUIRE_MESSAGE(Result.IsOk(), doctest::String(Error.GetCStr()));
        return Result->Message;
    }

    /** Checks that the command line Line fails with a message that holds Text, and that the file stays as it is */
    void CheckFails(FStringView Line, FStringView Text)
    {
        const FString Before = Read();
        const TResult<FCommandResult> Result = Project.Run(Line);
        REQUIRE(Result.IsError());
        CHECK_MESSAGE(Result.GetError().Message.Contains(Text), doctest::String(Result.GetError().Message.GetCStr()));
        CHECK(Read() == Before);
    }

    MAuthoringTestProject Project;

    FString File = LPathLibrary::Combine(Project.Content, "Route.asset");
};

TEST_CASE("A command sets one value of a data asset, keeps the rest of its file, and undo takes it back")
{
    FRouteProject Route;
    const FString Before = Route.Read();
    CHECK(Route.Run("asset.set Route --path=Speed --value=2.5") == "Set Speed of Route: 1.0 \xE2\x86\x92 2.5.");
    CHECK(Route.Read() == "# The way home\n[TestRoute]\nTitle = \"Home\"\nSpeed = 2.5\n");
    REQUIRE(Route.Project.Transactions.Undo().IsOk());
    CHECK(Route.Read() == Before);

    // What another program wrote meanwhile stays
    REQUIRE(LAssetFileLibrary::SaveData(Route.File, "[TestRoute]\nTitle = \"Work\"\n").IsOk());
    (void)Route.Run("asset.set Route --path=Speed --value=3");
    CHECK(Route.Read().Contains("Title = \"Work\""));
}

TEST_CASE("Commands add to a list of a data asset, change what is in it, and take it out")
{
    FRouteProject Route;
    CHECK(Route.Run("asset.add Route --path=Stops --value={ Place = 'Bridge' }") == "Added Stops[0] to Route.");
    CHECK(Route.Run("asset.add Route --path=Stops --at=0") == "Added Stops[0] to Route.");
    (void)Route.Run("asset.set Route --path=Stops[0].Place --value=\"Mill\"");
    CHECK(Route.Run("asset.show Route --path=Stops[0].Place") == "\"Mill\"");
    CHECK(Route.Run("asset.show Route --path=Stops[1].Place") == "\"Bridge\"");
    CHECK(Route.Run("asset.remove Route --path=Stops[0]") == "Removed Stops[0] of Route.");
    CHECK(Route.Run("asset.show Route --path=Stops[0].Place") == "\"Bridge\"");
    const TResult<FCommandResult> All = Route.Project.Run("asset.show Route");
    REQUIRE(All.IsOk());
    REQUIRE(All->Table.IsSet());
    CHECK(All->Table->Rows[0][0] == "Title");
}

TEST_CASE("A command takes a text without quotation marks")
{
    FRouteProject Route;
    (void)Route.Run("asset.set Route --path=Title --value=The long way");
    CHECK(Route.Run("asset.show Route --path=Title") == "\"The long way\"");
    (void)Route.Run("asset.set Route --path=Title --value='Home'");
    CHECK(Route.Run("asset.show Route --path=Title") == "\"Home\"");
}

TEST_CASE("A command that cannot change an asset says why and changes nothing")
{
    FRouteProject Route;
    Route.CheckFails("asset.set Route --path=Speed --value=11", "within 0");
    Route.CheckFails("asset.set Route --path=Speed --value=fast", "Speed");
    Route.CheckFails("asset.set Route --path=Sped --value=1", "no property named 'Sped'");
    Route.CheckFails("asset.set Route --path=Secret --value=1", "cannot be edited");
    Route.CheckFails("asset.add Route --path=Speed", "is not a list");
    Route.CheckFails("asset.add Route --path=Stops --at=1", "0 elements");
    Route.CheckFails("asset.add Route --path=Stops --at=1.5", "whole number");
    Route.CheckFails("asset.remove Route --path=Stops[0]", "0 elements");
    Route.CheckFails("asset.remove Route --path=Stops", "element of a list");
    Route.CheckFails("asset.set Rock --path=Speed --value=1", "form of their own");
}
