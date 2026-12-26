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
