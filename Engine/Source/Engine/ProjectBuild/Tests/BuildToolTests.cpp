#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Libraries/LBuildLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Misc/Types/FGuid.h"
#include "ProjectBuild/Objects/MProjectBuildTask.h"

#include <doctest/doctest.h>

#if defined(_WIN32)
/** Runs the engine's own Build.bat with Arguments until it ends */
static TUniquePtr<MProjectBuildTask> RunBuildTool(TArrayView<const FString> Arguments)
{
    TResult<TUniquePtr<MProjectBuildTask>> Started = MProjectBuildTask::CreateTool(ENGINE_DIRECTORY, Arguments, "The build tool");
    REQUIRE(Started.IsOk());
    TUniquePtr<MProjectBuildTask> Task = Started.StealValue();
    const uint64 Start = LSystemLibrary::GetMonotonicNanoseconds();
    while (Task->IsBuilding() && LSystemLibrary::GetSecondsSince(Start) < 120.0)
    {
        LSystemLibrary::Sleep(0.02);
        Task->Update();
    }
    return Task;
}

// A project "Racer" with C++ of its own, for which the build tool writes its files without a build
class MCodeProject final
{
public: // Functions
    /** Constructor. Writes the project, whose module has Header in Public */
    explicit MCodeProject(FStringView Header)
        : Root(LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("Moon Racer {}", FGuid::NewGuid())))
    {
        const FString Module = LPathLibrary::Combine(Root, "Source/Racer");
        REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Root, "Racer.project"), "[Project]\nName = \"Racer\"\n").IsOk());
        REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Module, "Racer.cs"), "class Racer : Game\n{\n    string[] Dependencies = [\"Core\", \"World\"];\n}\n").IsOk());
        REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Module, "Private/Racer.cpp"), "#include \"Parts.h\"\n").IsOk());
        REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Module, "Public/Parts.h"), Header).IsOk());

        // The configuration of this test, whose files of the engine are there and stay as they are
        const TArray<FString> Arguments = {FString(LBuildLibrary::GetConfigurationName()), FString("--files"), FString("--project"), Root};
        const TUniquePtr<MProjectBuildTask> Task = RunBuildTool(Arguments);
        INFO(Task->GetLog());
        REQUIRE(Task->GetState() == EBuildState::Succeeded);
    }

    /** Deletes the files */
    ~MCodeProject() { (void)LFileSystemLibrary::DeleteDirectoryRecursively(Root); }

    MCodeProject(const MCodeProject&) = delete;
    MCodeProject& operator=(const MCodeProject&) = delete;

    /** The text of the file Name, a path in the project's Intermediate folder */
    [[nodiscard]] FString Read(FStringView Name) const
    {
        const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(LPathLibrary::Combine(LPathLibrary::Combine(Root, "Intermediate"), Name));
        REQUIRE(Text.IsOk());
        return Text.GetValue();
    }

    /** The code that registers the components and behaviors of the project */
    [[nodiscard]] FString ReadTypes() const { return Read(FString::Format("Build/{}/Generated/RacerTypes.cpp", LBuildLibrary::GetConfigurationName())); }

private: // Variables
    /** The folder of the project */
    FString Root;
};

TEST_CASE("The solution of a project builds the game in Shipping, which has no editor")
{
    const MCodeProject Project("#pragma once\n");
    for (const FStringView Target : {FStringView("RacerEditor"), FStringView("Engine")})
    {
        const FString Text = Project.Read(FString::Format("Solution/{}.vcxproj", Target));
        INFO(Text);
        const int32 Start = Text.Find("<NMakeBuildCommandLine Condition=\"'$(Configuration)'=='Shipping'\">");
        REQUIRE(Start >= 0);
        const FString Shipping = Text.Mid(Start);
        CHECK(Text.Left(Start).Contains(" --target RacerEditor</NMakeBuildCommandLine>"));
        CHECK(Shipping.Left(Shipping.Find("\n")).EndsWith(" --target RacerGame</NMakeBuildCommandLine>"));
    }
}

TEST_CASE("The build tool finds nothing wrong with itself")
{
    const TArray<FString> Arguments = {FString("check")};
    const TUniquePtr<MProjectBuildTask> Task = RunBuildTool(Arguments);
    INFO(Task->GetLog());
    CHECK(Task->GetState() == EBuildState::Succeeded);
}

TEST_CASE("The build tool gets the folder of a project with an exclamation mark in it as it is")
{
    // The folder is not there, so the tool says which one it looked for and stops
    const FString Name = FString::Format("Fun! {}", FGuid::NewGuid());
    const TArray<FString> Arguments = {FString("--share"), FString("--project"), LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), Name)};
    const TUniquePtr<MProjectBuildTask> Task = RunBuildTool(Arguments);
    CHECK(Task->GetState() == EBuildState::Failed);
    CHECK(Task->GetLog().Contains(FString::Format("{}; there are 0.", Name)));
}

TEST_CASE("A behavior or component inside #if is registered inside the same #if")
{
    const MCodeProject Project("#pragma once\n"
                               "class BCarBehavior final : public BBehavior\n{\n};\n"
                               "#if !ENGINE_BUILD_SHIPPING\n"
                               "class BDebugFlyBehavior final : public BBehavior\n{\n};\n"
                               "struct MSTRUCT() CDebugComponent\n{\n};\n"
                               "#endif\n");
    const FString Types = Project.ReadTypes();
    INFO(Types);
    CHECK(Types.Contains("{\n    Types.RegisterFoundBehavior<BCarBehavior>();\n#if"));
    CHECK(Types.Contains("#if (!ENGINE_BUILD_SHIPPING)\n    Types.RegisterFoundBehavior<BDebugFlyBehavior>();\n#endif\n"));
    CHECK(Types.Contains("#if (!ENGINE_BUILD_SHIPPING)\n    Types.RegisterFoundComponent<CDebugComponent>();\n#endif\n"));
}

TEST_CASE("A behavior or component in a namespace is registered, and one inside a class is not")
{
    const MCodeProject Project("#pragma once\n"
                               "namespace Racing::Cars\n{\n"
                               "struct MSTRUCT() CWheelComponent\n{\n};\n"
                               "class BCarBehavior final : public BBehavior\n{\n"
                               "public:\n"
                               "    struct MSTRUCT() CInnerComponent\n    {\n    };\n"
                               "};\n"
                               "}\n");
    const FString Types = Project.ReadTypes();
    INFO(Types);
    CHECK(Types.Contains("    Types.RegisterFoundComponent<Racing::Cars::CWheelComponent>();\n"));
    CHECK(Types.Contains("    Types.RegisterFoundBehavior<Racing::Cars::BCarBehavior>();\n"));
    CHECK_FALSE(Types.Contains("CInnerComponent"));
}
#endif
