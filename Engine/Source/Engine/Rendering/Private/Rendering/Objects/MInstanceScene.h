#pragma once

#include "Assets/Materials/Types/MaterialsTypes.h"
#include "Core/CoreMinimal.h"
#include "Rendering/Objects/MSceneGroups.h"
#include "Rendering/Types/FDrawSceneValue.h"

// The meshes one scene draws, kept by the renderer between frames in records the GPU reads
class MInstanceScene final
{
public: // Types
    /** One placed mesh as the GPU reads it */
    struct FPrimitive final
    {
        /** Mesh to world space as three rows of a 3x4 matrix, with the place in the last column */
        float Rows[3][4] = {};

        /** The sphere around it in the world: center and radius */
        float Sphere[4] = {};

        /** Multiplies its materials' base color */
        float Tint[3] = {1.0f, 1.0f, 1.0f};

        /** Multiplies the light its materials give off */
        float EmissiveScale = 1.0f;

        /** The number its caller gave it, which lasts from frame to frame */
        uint32 Id = 0;

        /** Its Flag bits, and what RulesShift and SwayShift say */
        uint32 Flags = 0;

        /** Which cell of its materials' numbered images it shows */
        uint32 Cell = 0;

        /** The frame the GPU copy last received it in, written by the upload alone */
        uint32 UploadFrame = 0;
    };

    /** One run of a placed mesh's triangles as the GPU reads it */
    struct FSection final
    {
        /** Its primitive; FreeRecord where the section is free */
        uint32 Primitive = FreeRecord;

        /** Its batch */
        uint32 Batch = 0;

        /** Its material's slot in the material buffer */
        uint32 Material = 0;

        /** Where the bits start that say which of its clusters the camera saw, in words of 32 */
        uint32 SeenClusters = 0;
    };

    /** A run of a mesh's triangles, as a placed mesh is given them */
    struct FMeshSection final
    {
        /** The mesh page that holds the mesh's vertices, and where they start in it */
        int32 Page = 0;
        int32 VertexOffset = 0;

        /** The mesh page that holds the run's indices, and where they start in it */
        int32 IndexPage = 0;
        uint32 FirstIndex = 0;
        uint32 IndexCount = 0;

        /** How its material draws it, as StateMasked and StateTwoSided bits and its kind */
        uint8 State = 0;

        /** The shader of the graph that cuts its holes or makes it glass; 0 when the engine's own draws it */
        uint32 Graph = 0;

        /** Its material's slot in the material buffer */
        uint32 Material = 0;

        /** How the wind moves it */
        FWindSway Wind;

        /** Where the mesh's positions of the frame before are in GPU memory; 0 when it follows no pose */
        uint64 LastPositions = 0;

        /** The lowest corner of the box around its part, in the mesh's own space */
        FVector Corner;

        /** Where the clusters of its triangles are in GPU memory, and how many; 0 to always draw it whole */
        uint64 Clusters = 0;
        uint32 ClusterCount = 0;

        /** What holds for its clusters, as ConeCamera, ConeShadow, PosedClusters and NoShadow bits */
        uint32 ClusterFlags = 0;

        /** The most of its clusters that one view can show: the finest ones */
        uint32 MostShown = 0;

        /** The error that every view allows it, in the mesh's own centimeters, as it has no corners for less */
        float LeastError = 0.0f;

        /** Where the groups and the blocks of its clusters are in GPU memory, and how many groups */
        uint64 Groups = 0;
        uint64 Blocks = 0;
        uint32 GroupCount = 0;

        /** The sphere around the spheres of all its groups, in the mesh's own space */
        FVector DetailCenter;
        float DetailRadius = 0.0f;
    };

    /** One draw: every section of one run of one mesh, drawn the same way. Each section of glass has its own, so that a view can draw it
     * in its turn */
    struct FBatch final
    {
        /** The run, its State with its primitives' StateMirrored bit */
        FMeshSection Run;

        /** How many sections it has; 0 for a free batch */
        int32 Count = 0;

        /** The primitive record of the one section of a batch of glass; -1 for any other batch */
        int32 Primitive = IndexNone;
    };

    /** A mesh whose corners the GPU has to move into a pose */
    struct FPosedMesh final
    {
        /** Where its own corners are, and where those of the mesh at rest are */
        const struct FMeshRange* Range = nullptr;
        const struct FMeshRange* Rest = nullptr;

        /** How many corners it has */
        int32 CornerCount = 0;

        /** Where its first corners were in the frame before, and how many: 0 when they were nowhere */
        const struct FMeshRange* Before = nullptr;
        int32 BeforeCount = 0;

        /** The pose */
        const struct FMeshPose* Pose = nullptr;
    };

    /** A way that the wind moves placed meshes, which many of them share */
    struct FSwayKind final
    {
        /** The most that each value of the parts of one is, for what stands and for what hangs, by EWindHold */
        FWindSway Most[2];

        /** How many primitive records it has */
        int32 Count = 0;
    };

    /** A caster that changed, where it was or where it is: a sphere in the world */
    struct FChangedCaster final
    {
        /** Its center, relative to the world's origin */
        FVector Center;

        /** Its radius */
        float Radius = 0.0f;

        /** How far any part of it moved at the most, in centimeters; MaxFloat for one that came, went or looks different */
        float Moved = LMathLibrary::MaxFloat;

        /** The number of its detail rules */
        uint32 Rules = 0;
    };

public: // Functions
    /** An empty scene named InSerial, a number no other scene has */
    explicit MInstanceScene(uint64 InSerial);

    /** The primitive of Mesh's part Part, or of its body for -1, which has the bounds of the instance's pose when Mesh
     * follows one */
    [[nodiscard]] static FPrimitive MakePrimitive(
        const class AStaticMeshAsset& Mesh, int32 Part, const struct FRenderMesh& Instance);

    /** The triangle runs of Mesh's part Part, or its body for -1, as Set takes them */
    [[nodiscard]] static TArray<FMeshSection> MakeSections(
        const class AStaticMeshAsset& Mesh, int32 Part, const class AMaterialAsset* Material);

    /** Puts the part Part of Mesh, or its body for -1, into primitive record Slot; Mesh and Material are only held, so must outlive it. Pose is for a mesh with
     * corners of its own, which follow it. Without a solid section it casts no shadow */
    void Set(int32 Slot, const TSharedPtr<const class AStaticMeshAsset>& Mesh,
        const TSharedPtr<const class AMaterialAsset>& Material, TArrayView<const FMeshSection> Sections, int32 Part,
        const FPrimitive& Primitive, const TSharedPtr<const struct FMeshPose>& Pose = nullptr);

    /** Does what Set does when Slot holds the same part Part of the same mesh with the same material already and nothing poses it, which is
     * much less work; false when something else than its place, its color or its cell changed, and then nothing is done */
    [[nodiscard]] bool Move(int32 Slot, const class AStaticMeshAsset& Mesh, const class AMaterialAsset* Material, int32 Part, const FPrimitive& Primitive);

    /** The primitive records whose meshes follow a pose */
    [[nodiscard]] TArrayView<const int32> GetPosedSlots() const { return PosedSlots; }

    /** The mesh in Slot, a copy that follows a pose */
    [[nodiscard]] const class AStaticMeshAsset& GetPosedMesh(int32 Slot) const { return *Meshes[Slot]; }

    /** Draws Slot, whose mesh follows a pose, with Mesh: a copy of the same mesh with more or fewer corners */
    void ChangePosedMesh(int32 Slot, const TSharedPtr<const class AStaticMeshAsset>& Mesh);

    /** Says whether some view of the frame shows Slot, whose mesh follows a pose, or its shadow. The corners of one that none
     * shows stay where they are until one does */
    void SetSeen(int32 Slot, bool bSeen);

    /** The number of the detail rules that a primitive with Flags has */
    [[nodiscard]] static constexpr uint32 GetRules(uint32 Flags) { return Flags >> RulesShift & 0xFF; }

    /** The largest scale of Primitive along an axis */
    [[nodiscard]] static float GetLargestScale(const FPrimitive& Primitive);

    /** How far any wind could move the primitive record Slot */
    [[nodiscard]] float GetSwayReach(int32 Slot) const;

    /** The mesh in Slot when it is a copy of Rest that follows a pose, else null */
    [[nodiscard]] TSharedPtr<const class AStaticMeshAsset> FindPosed(int32 Slot, const class AStaticMeshAsset* Rest) const;

    /** Empties Slot; an empty slot stays empty */
    void Remove(int32 Slot);

    /** Empties every slot, as Remove does each, so the GPU's copy is sent the change like any other */
    void RemoveAll();

    /** Lists what has holes that change with the time or the eye among the changed casters, when Time or Eye is another one than the last time */
    void MarkMovingHoles(float Time, const FVector& Eye);

    /** The same for what has holes that follow one of the scene values that changed since the last time */
    void MarkValuedHoles(const TArray<FDrawSceneValue>& Values);

    /** Ends what the GPU was sent: the changed lists start empty */
    void FinishChanges();

    /** The number no other scene had */
    [[nodiscard]] uint64 GetSerial() const { return Serial; }

    /** How many times FinishChanges was called */
    [[nodiscard]] uint64 GetChangeSerial() const { return ChangeSerial; }

    /** Every primitive and section, by record; free ones too */
    [[nodiscard]] TArrayView<const FPrimitive> GetPrimitives() const { return Primitives; }
    [[nodiscard]] TArrayView<const FSection> GetSections() const { return Sections; }

    /** The sections in groups that stand close together, by section record: what is culled as one */
    [[nodiscard]] MSceneGroups& GetGroups() { return Groups; }

    /** Every batch, by number; free ones have no sections */
    [[nodiscard]] TArrayView<const FBatch> GetBatches() const { return Batches; }

    /** The numbers of batches with sections, by page, then state, then graph, then first index */
    [[nodiscard]] TArrayView<const int32> GetBatchOrder();

    /** Whether View sees any water, as far as the spheres around it tell */
    [[nodiscard]] bool IsWaterSeen(const struct FSceneView& View, const struct FMatrix44& ViewProjection) const;

    /** Where in GetBatchOrder the glass is that View sees, the farthest first */
    [[nodiscard]] TArray<int32> FindSeenGlass(const struct FSceneView& View, const struct FMatrix44& ViewProjection);

    /** The primitives and sections changed since FinishChanges, each once */
    [[nodiscard]] TArrayView<const int32> GetChangedPrimitives() const { return ChangedPrimitives; }
    [[nodiscard]] TArrayView<const int32> GetChangedSections() const { return ChangedSections; }

    /** The meshes that a view shows whose pose changed since FinishChanges, and those that stopped then: their corners of the
     * frame before become the ones they have. They hold until the scene changes */
    [[nodiscard]] TArray<FPosedMesh> GetPosedMeshes() const;

    /** Spheres of casters that changed in the last FinishChanges, old and new places */
    [[nodiscard]] TArrayView<const FChangedCaster> GetChangedCasters() const { return FinishedCasters; }

    /** The ways that the wind moves placed meshes, by the number in a primitive's flags less one; empty when none sways */
    [[nodiscard]] TArrayView<const FSwayKind> GetSwayKinds() const { return SwayKinds; }

    /** How many sections are drawn, and how many of them cast shadows */
    [[nodiscard]] int32 GetSectionCount() const { return SectionCount; }
    [[nodiscard]] int32 GetCasterCount() const { return CasterCount; }

    /** How many words of 32 bits hold a bit for each cluster of each section */
    [[nodiscard]] int32 GetSeenWordCount() const { return SeenWordCount; }

public: // Variables
    /** A primitive flag: it casts the sun's shadows */
    static constexpr uint32 FlagCastsShadows = 1;

    /** A primitive flag: it moved this step */
    static constexpr uint32 FlagMoved = 2;

    /** A primitive flag: its transform mirrors it, which turns its triangles' winding around */
    static constexpr uint32 FlagMirrored = 4;

    /** A primitive flag: it is a cube whose round edges keep their width under any scale */
    static constexpr uint32 FlagKeepsRoundEdges = 16;

    /** A primitive flag: something moves it on the GPU, such as the wind, and writes how far */
    static constexpr uint32 FlagMovesOnGpu = 8;

    /** A primitive flag: its detail rules were asked for, and are not just those that fit it */
    static constexpr uint32 FlagAskedRules = 32;

    /** From this bit of a primitive's flags on: the number of its detail rules, 8 bits long */
    static constexpr uint32 RulesShift = 8;

    /** From this bit of a primitive's flags on: one more than the number of its sway kind, and 0 when no material of it sways */
    static constexpr uint32 SwayShift = 16;

    /** A batch state bit: its material shows both sides of each triangle */
    static constexpr uint8 StateTwoSided = 1;

    /** A batch state bit: its primitives' transforms mirror them */
    static constexpr uint8 StateMirrored = 2;

    /** A batch state bit: the material cuts out pixels below an alpha cutoff */
    static constexpr uint8 StateMasked = 4;

    /** From this bit of a batch's state on: the kind of its material */
    static constexpr uint8 KindShift = 3;

    /** Whether light does not pass through the material of Section, so it can cast a shadow */
    [[nodiscard]] static bool IsSolid(const FMeshSection& Section);

    /** The kind of material that a batch with State has */
    [[nodiscard]] static constexpr EMaterialKind GetKind(uint8 State) { return static_cast<EMaterialKind>(State >> KindShift); }

    /** A cluster flag: its material shows one side, so the camera skips clusters that face away */
    static constexpr uint32 ConeCamera = 1;

    /** A cluster flag: it closes a solid, so shadows skip clusters that face away from the light */
    static constexpr uint32 ConeShadow = 2;

    /** A bit of a run's clusters: they follow a pose, so their spheres and cones do not hold */
    static constexpr uint32 PosedClusters = 4;

    /** A bit of a run's clusters: light passes through its material, so shadows skip it, in clusters or whole */
    static constexpr uint32 NoShadow = 8;

    /** The primitive of a free section */
    static constexpr uint32 FreeRecord = 0xFFFFFFFFu;

private: // Types
    /** What makes two runs of triangles the same: their vertices, their indices and how they are drawn */
    struct FBatchKey final
    {
        int32 Page = 0;
        int32 VertexOffset = 0;
        uint32 FirstIndex = 0;
        uint32 Graph = 0;
        uint8 State = 0;

        [[nodiscard]] bool operator==(const FBatchKey& Other) const = default;

        [[nodiscard]] uint64 GetTypeHash() const
        {
            const uint64 Vertices = (static_cast<uint64>(Page) << 32) | static_cast<uint32>(VertexOffset);
            return HashCombine(Vertices, (static_cast<uint64>(FirstIndex) << 32) | (static_cast<uint64>(Graph) << 8) | State);
        }
    };

private: // Functions
    /** Frees the sections of the primitive record Index */
    void FreeSections(int32 Index);

    /** Gives the primitive in Slot a section record per section */
    void AddSections(int32 Slot, TArrayView<const FMeshSection> InSections, uint32 Flags);

    /** Tells the groups where the sections of the primitive record Index are now */
    void GroupSections(int32 Index);

    /** True when the primitive record Index already has Sections */
    [[nodiscard]] bool HasSameSections(int32 Index, TArrayView<const FMeshSection> InSections, uint32 Flags) const;

    /** True when A and B have the same transform, sphere and cell, bit for bit */
    [[nodiscard]] static bool HasSamePlace(const FPrimitive& A, const FPrimitive& B);

    /** Makes the primitive record Index, and those before it, when it does not exist yet */
    void AddPrimitives(int32 Index);

    /** A free section record, or a new one */
    int32 TakeSection();

    /** The first of enough words in a row for a bit per cluster of ClusterCount */
    uint32 TakeSeenWords(uint32 ClusterCount);

    /** Gives back what TakeSeenWords gave for ClusterCount clusters */
    void FreeSeenWords(uint32 First, uint32 ClusterCount);

    /** Lists Index in Changed, once: its mark in Marks is 1 while listed */
    static void MarkChanged(int32 Index, TArray<int32>& Changed, TArray<uint8>& Marks);

    /** Lists the primitive record Index among those with a changed pose, with Mark */
    void MarkPose(int32 Index, uint8 Mark);

    /** How far the farthest point of the primitive record Index is from where the wind finds it held */
    [[nodiscard]] float GetSwayingLength(int32 Index) const;

    /** The number of the kind that sways as Most says, made the first time */
    int32 FindSwayKind(const FWindSway (&Most)[2]);

    /** Gives the primitive record Index the kind that its InSections sway as, or none */
    void SetSwaying(int32 Index, TArrayView<const FMeshSection> InSections);

    /** Lists the primitive record Index among those that follow a pose, or takes it off */
    void SetPosed(int32 Index, bool bPosed);

    /** Lists the primitive record Index in Slots, or takes it off. Places has by record its place there or IndexNone. True when that changes something */
    static bool SetListed(int32 Index, bool bListed, TArray<int32>& Slots, TArray<int32>& Places);

    /** How far any part of a mesh placed as Old moves at the most when it is placed as New */
    [[nodiscard]] static float GetMoved(const FPrimitive& Old, const FPrimitive& New);

    /** Lists the primitive record Index, no part of which moves farther than Moved, among the changed casters */
    void MarkCaster(int32 Index, float Moved);

    /** The batch number for Section's run drawn with State in the primitive record Slot, made the first time and for each glass */
    int32 FindBatch(const FMeshSection& Section, uint8 State, int32 Slot);

    /** Whether a section in the primitive record Slot is solid */
    [[nodiscard]] bool HasSolidSection(int32 Slot) const;

    /** Whether the sphere around the primitive record Slot is inside Planes, which are around Eye */
    [[nodiscard]] bool IsSeen(int32 Slot, const FVector& Eye, const TStaticArray<struct FPlane, 6>& Planes) const;

    /** What names the batch of Section drawn as State */
    [[nodiscard]] static FBatchKey GetBatchKey(const FMeshSection& Section, uint8 State);

private: // Variables
    /** The share of its radius that a new pose moves a mesh from one frame to the next */
    static constexpr float PoseMoves = 0.1f;

    /** The primitive flags that a view may ask for, which the groups know of */
    static constexpr uint32 GroupedFlags = FlagCastsShadows;

    /** A mark of a pose: it changed */
    static constexpr uint8 PoseChanged = 1;

    /** A mark of a pose: it changed, and its corners were nowhere before */
    static constexpr uint8 PoseNew = 2;

    /** A mark of a pose: it changed last time, so the corners of the frame before are not yet where they are now */
    static constexpr uint8 PoseStopped = 3;

    /** The number no other scene had */
    uint64 Serial = 0;

    /** How many times FinishChanges was called */
    uint64 ChangeSerial = 0;

    /** By primitive record: GPU data, held mesh and material, the part of the mesh or -1, first section, and a changed flag */
    TArray<FPrimitive> Primitives;
    TArray<TSharedPtr<const class AStaticMeshAsset>> Meshes;
    TArray<TSharedPtr<const class AMaterialAsset>> Materials;
    TArray<TSharedPtr<const struct FMeshPose>> Poses;
    TArray<int32> Parts;
    TArray<int32> FirstSections;
    TArray<uint8> PrimitiveMarks;

    /** By primitive record: what the GPU has to do for its pose, as Pose marks, and the records with one */
    TArray<uint8> PoseMarks;
    TArray<int32> ChangedPoses;

    /** By primitive record: the copy it had in the frame before, when that is another one, and whether no view shows it */
    TArray<TSharedPtr<const class AStaticMeshAsset>> MeshesBefore;
    TArray<uint8> Unseen;

    /** The primitive records that follow a pose, and by record its place among them or IndexNone */
    TArray<int32> PosedSlots;
    TArray<int32> PosedPlaces;

    /** The same for those with water, and how many batches of glass there are */
    TArray<int32> WaterSlots;
    TArray<int32> WaterPlaces;
    int32 GlassCount = 0;

    /** The same for those with holes that change with the time or the eye, and what these were the last time */
    TArray<int32> MovingHoleSlots;
    TArray<int32> MovingHolePlaces;
    float HoleTime = 0.0f;
    FVector HoleEye;

    /** The same for those with holes that follow scene values, and what these were the last time */
    TArray<int32> ValuedHoleSlots;
    TArray<int32> ValuedHolePlaces;
    TArray<FDrawSceneValue> HoleValues;

    /** How the wind moves placed meshes, and by primitive record one more than the number of its kind, 0 for none */
    TArray<FSwayKind> SwayKinds;
    TArray<uint16> SwayNumbers;

    /** By section record: GPU data, the next section of its primitive, and a changed flag */
    TArray<FSection> Sections;
    TArray<int32> NextSections;
    TArray<uint8> SectionMarks;

    /** The sections in groups */
    MSceneGroups Groups;

    /** By batch number, and the number of each run */
    TArray<FBatch> Batches;
    TMap<FBatchKey, int32> BatchNumbers;

    /** The batches with sections, in drawing order; made again when bOrderChanged */
    TArray<int32> BatchOrder;
    bool bOrderChanged = false;

    /** The free section records and batch numbers, the last freed given out first */
    TArray<int32> FreeSectionRecords;
    TArray<int32> FreeBatches;

    /** How many words hold the clusters' bits, and by run length the first words of the free runs */
    int32 SeenWordCount = 0;
    TMap<uint32, TArray<uint32>> FreeSeenRuns;

    /** What changed since FinishChanges */
    TArray<int32> ChangedPrimitives;
    TArray<int32> ChangedSections;
    TArray<FChangedCaster> ChangedCasters;

    /** The changed casters the last FinishChanges ended */
    TArray<FChangedCaster> FinishedCasters;

    /** How many sections are drawn, and how many of them cast shadows */
    int32 SectionCount = 0;
    int32 CasterCount = 0;
};
