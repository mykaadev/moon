#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Terrain/Objects/MTerrainPaintImages.h"
#include "Terrain/Types/FTerrainGround.h"
#include "World/Subsystems/SSubsystem.h"
#include "World/Types/FEntity.h"

// The sculpts of the session's terrains, read from their asset files or made in code
class STerrainSculptsSubsystem final : public SSubsystem
{
public: // Functions
    /** Registers the subsystem of the session */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds the asset files and the height images */
    void Initialize(class MSession& Session) override;

    /** Reads the sculpts again whose files changed outside the program */
    void OnFrame(float DeltaTime) override;

    /** The sculpt Id, read now the first time; null when it cannot be read, which is logged once */
    [[nodiscard]] TSharedPtr<const FTerrainSculpt> Find(FAssetId Id);

    /** Shows Sculpt as the sculpt Id in every world, for tools; Save writes it to its file */
    void Change(FAssetId Id, FTerrainSculpt Sculpt);

    /** Writes the sculpt Id to its asset file */
    TResult<void> Save(FAssetId Id);

    /** Gives Terrain, an entity with a Terrain component, the shape and the paint of Ground, which started as what
     * GetGround gave; its asset file stays as it is */
    void Show(FEntity Terrain, const FTerrainGround& Ground);

    /** The ground of Terrain as brushes and code made it, without its modifiers and holes. Fails when its image or sculpt cannot be read */
    [[nodiscard]] TResult<FTerrainGround> GetGround(const struct CTerrainComponent& Terrain);

    /** Counts one more terrain that shows the sculpt Id */
    void Acquire(FAssetId Id);

    /** Counts one terrain fewer; at none, forgets a sculpt made in code */
    void Release(FAssetId Id);

    /** Grows each time a sculpt changes */
    [[nodiscard]] uint64 GetRevision() const { return Revision; }

    /** The images that show what is painted; null in a session without assets */
    [[nodiscard]] MTerrainPaintImages* GetPaintImages() const { return PaintImages.Get(); }

private: // Types
    /** A sculpt that was asked for or made */
    struct FEntry final
    {
        /** The sculpt; null when it cannot be read */
        TSharedPtr<const FTerrainSculpt> Sculpt;

        /** The key of the sculpt that its file holds, as it was last read or written */
        uint64 FileKey = 0;

        /** How many terrains show it */
        int32 Users = 0;

        /** True when it was made in code, so it has no file */
        bool bMadeInCode = false;

        /** True when its file cannot be read, so it is not tried again before the file changes */
        bool bFailed = false;
    };

private: // Functions
    /** The sculpt in the asset file Id */
    [[nodiscard]] TResult<FTerrainSculpt> Load(FAssetId Id) const;

    /** Puts the sculpt of the file Id in Entry, or logs why it cannot */
    void Read(FAssetId Id, FEntry& Entry) const;

private: // Variables
    /** Finds the files; the application owns it */
    const class MAssetRegistry* Registry = nullptr;

    /** Reads the height images; the application owns it */
    class MAssetLoader* Loader = nullptr;

    /** The images of the paint that terrains show */
    TUniquePtr<MTerrainPaintImages> PaintImages;

    /** The sculpts, by asset */
    TMap<FAssetId, FEntry> Entries;

    /** Grows each time a sculpt changes */
    uint64 Revision = 0;
};
