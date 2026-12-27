#include "Rendering/Objects/MInstanceScene.h"

#include <doctest/doctest.h>

// Data the cluster tests share
class LClusterTestLibrary final
{
public: // Functions
    LClusterTestLibrary() = delete;

    /** The one run of a mesh that starts at FirstIndex and has ClusterCount clusters */
    [[nodiscard]] static MInstanceScene::FMeshSection MakeRun(uint32 FirstIndex, uint32 ClusterCount)
    {
        MInstanceScene::FMeshSection Run;
        Run.FirstIndex = FirstIndex;
        Run.IndexCount = ClusterCount * 384;
        Run.ClusterCount = ClusterCount;
        Run.Clusters = 4096ull + FirstIndex;
        return Run;
    }

    /** Places a mesh of Run at Slot of Scene */
    static void Place(MInstanceScene& Scene, int32 Slot, const MInstanceScene::FMeshSection& Run)
    {
        MInstanceScene::FPrimitive Primitive;
        Primitive.Sphere[3] = 100.0f;
        Scene.Set(Slot, nullptr, nullptr, TArrayView<const MInstanceScene::FMeshSection>(&Run, 1), IndexNone, Primitive);
    }
};

TEST_CASE("Each placed mesh has its own bits for the clusters the camera saw")
{
    MInstanceScene Scene(1);
    const MInstanceScene::FMeshSection Run = LClusterTestLibrary::MakeRun(0, 40);
    LClusterTestLibrary::Place(Scene, 0, Run);
    LClusterTestLibrary::Place(Scene, 1, Run);
    CHECK(Scene.GetSeenWordCount() == 4);
    REQUIRE(Scene.GetSections().Num() == 2);
    CHECK(Scene.GetSections()[0].SeenClusters == 0);
    CHECK(Scene.GetSections()[1].SeenClusters == 2);

    // A mesh without clusters takes none
    LClusterTestLibrary::Place(Scene, 2, LClusterTestLibrary::MakeRun(50000, 0));
    CHECK(Scene.GetSeenWordCount() == 4);

    // Placed again somewhere else it keeps its bits
    MInstanceScene::FPrimitive Moved;
    Moved.Rows[0][3] = 500.0f;
    Scene.Set(1, nullptr, nullptr, TArrayView<const MInstanceScene::FMeshSection>(&Run, 1), IndexNone, Moved);
    CHECK(Scene.GetSeenWordCount() == 4);
    CHECK(Scene.GetSections()[1].SeenClusters == 2);
}
