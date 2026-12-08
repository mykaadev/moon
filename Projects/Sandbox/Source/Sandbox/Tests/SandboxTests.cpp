#include "Components/MComponentRegistry.h"
#include "ContentChecks/Library/FPhysics3DContentCheck.h"
#include "FileSystem/Library/FPath.h"
#include "Jobs/MJobSystem.h"
#include "Physics3D/MPhysics3D.h"
#include "Platform/Library/FPlatformPaths.h"

#include <doctest/doctest.h>

TEST_CASE("Every mesh of the Sandbox content works in the physics")
{
    MComponentRegistry Types;
    MPhysics3D::RegisterComponents(Types);
    MJobSystem Jobs(3);
    const FString ContentDirectory = FPath::Combine(FPlatformPaths::GetExecutableDirectory(), "../../Content");
    const TResult<int32> Checked = FPhysics3DContentCheck::CheckFolder(ContentDirectory, Types, &Jobs);
    INFO(doctest::String(Checked.IsOk() ? "" : Checked.GetError().Message.GetCStr()));
    REQUIRE(Checked.IsOk());

    // The light reference's meshes; no collider names a height map
    CHECK(Checked.GetValue() > 0);
}
