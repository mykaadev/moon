#pragma once

#include "Assets/AssetsTypes.h"
#include "CoreMinimal.h"
#include "Images/Data/FGrayImage.h"
#include "Images/Data/FImage.h"
#include "Jobs/JobsTypes.h"
#include "Meshes/Data/FMeshData.h"

// Reads the CPU data of meshes and height maps once each, on worker threads, and shares it
// between everything that uses it: drawing, physics and tools. Data stays in the loader until
// ReleaseUnused finds that nothing else holds it. A .glb whose data was cooked is read from
// the cooked files that match it as it is now, and from its source when there are none. Main thread only
//
//     MAssetLoader& Loader = Application.Get<MRenderAssets>().GetLoader();
//     TResult<TSharedPtr<const FMeshData>> Rover = Loader.LoadMeshData(RoverId);
//     const FTransform Wheel = FMeshes::GetNodeTransform(**Rover, FMeshes::FindNode(**Rover, "Wheel_FL"));
class MAssetLoader final
{
public: // Functions
    /** A loader of the assets InRegistry knows. With InJobs, reads run on its workers; without, on the calling
     *  thread */
    MAssetLoader(const class MAssetRegistry& InRegistry, class MJobSystem* InJobs);

    MAssetLoader(const MAssetLoader&) = delete;
    MAssetLoader& operator=(const MAssetLoader&) = delete;

    /** Starts reading the mesh Id on a worker, unless it is read, being read or failed; with bWithImages, the same read
     *  also decodes the images it draws with, unless they wait to be taken. FindMeshData has the data once it is done,
     *  and TakeImages the images */
    void RequestMeshData(FAssetId Id, bool bWithImages = false);

    /** The mesh Id when it is read, else null */
    [[nodiscard]] TSharedPtr<const FMeshData> FindMeshData(FAssetId Id) const;

    /** The mesh Id: at once when it is read, after waiting for its read when one is running, or read now; with
     *  bWithImages, TakeImages has its images on return unless it failed. Fails, each time, when it cannot be read */
    [[nodiscard]] TResult<TSharedPtr<const FMeshData>> LoadMeshData(FAssetId Id, bool bWithImages = false);

    /** Makes Data, made in code, the mesh Id, with its box and tree of boxes made unless it has them; it has no images,
     *  so TakeImages hands an empty list each time; it is never read from a file, and only Release forgets it */
    void AddMeshData(FAssetId Id, FMeshData Data);

    /** The heights of the image Id, read now the first time. Fails, each time, when it cannot be read */
    [[nodiscard]] TResult<TSharedPtr<const FGrayImage>> LoadHeightMap(FAssetId Id);

    /** Makes Image, made in code, the height map Id; it is never read from a file, and only Release forgets it */
    void AddHeightMap(FAssetId Id, FGrayImage Image);

    /** Counts one more holder of Id, which may be made in code later; worlds that make the same data share it this
     *  way */
    void Acquire(FAssetId Id);

    /** Counts one holder of Id fewer; at none, forgets the mesh and height map Id made in code, and TakeRemoved lists
     *  it. Shared copies stay with whoever holds them */
    void Release(FAssetId Id);

    /** The ids that Release forgot since the last call, handed over once, so what was made from them can go too */
    [[nodiscard]] TArray<FAssetId> TakeRemoved();

    /** The images of the mesh Id, once a read asked for them is done, handed over once; images that cannot be decoded
     *  are empty. Unset while they are being read, and when the read failed */
    [[nodiscard]] TOptional<TArray<FImage>> TakeImages(FAssetId Id);

    /** Reads the mesh or height map Id again, also after it failed, as when its file changed; holders keep the old
     *  data, and the new data is a new shared copy, so a holder that compares pointers knows to make again what it
     *  made. With bWithImages, the mesh is read with its images even when it is not held. Data made in code stays */
    void Reload(FAssetId Id, bool bWithImages = false);

    /** How many times a mesh got new data, read or made in code; a holder that saw the same count knows no mesh has a
     *  new copy */
    [[nodiscard]] uint32 GetMeshReadCount() const { return MeshReads; }

    /** Forgets the data read from files that nothing else holds, so its memory is freed, and the assets that failed, so
     *  they are tried again */
    void ReleaseUnused();

    /** Takes the reads that workers finished and logs their warnings and failures, once each. Call it once per frame */
    void Update();

    /** True while a worker reads a mesh */
    [[nodiscard]] bool IsLoading() const;

    /** True while a worker reads the mesh Id */
    [[nodiscard]] bool IsLoading(FAssetId Id) const;

    /** With bInReadCooked false, models are read from their sources only, whatever cooked data is there */
    void SetReadCooked(bool bInReadCooked) { bReadCooked = bInReadCooked; }

    /** How many reads took everything they wanted from cooked data */
    [[nodiscard]] int32 GetCookedHits() const { return CookedHits; }

    /** How many reads of a model that can be cooked found no cooked data for some of what they wanted, so read the
     *  source */
    [[nodiscard]] int32 GetCookedMisses() const { return CookedMisses; }

private:
    /** A mesh that was asked for: its data, or why it failed, and a read that may be running */
    struct FMeshEntry final
    {
        /** The data, once read */
        TSharedPtr<const FMeshData> Data;

        /** The decoded images, until they are taken */
        TOptional<TArray<FImage>> Images;

        /** Why it cannot be read, a full sentence; empty when it can */
        FString Error;

        /** True when the data was made in code, so there is no file to read it from */
        bool bMadeInCode = false;

        /** The running read, or an empty handle */
        FJobHandle Job;

        /** What the running read hands back, written by its job; null when none runs */
        TSharedPtr<struct FMeshRead> Read;
    };

    /** A height map that was asked for */
    struct FHeightMapEntry final
    {
        /** The heights, once read */
        TSharedPtr<const FGrayImage> Image;

        /** Why it cannot be read, a full sentence; empty when it can */
        FString Error;

        /** True when the heights were made in code, so there is no file to read them from */
        bool bMadeInCode = false;
    };

    /** Starts the read of the mesh Id into Entry on a worker, of its data with bData and of its images with bImages;
     *  reads it now when there are no workers or its file is unknown */
    void StartRead(FAssetId Id, FMeshEntry& Entry, bool bData, bool bImages);

    /** Fills Read from the data cooked in CookedDirectory, when given, then from the source File; Earlier is the mesh
     *  read before, for a read of images only */
    static void ReadOnWorker(
        struct FMeshRead& Read, FStringView File, FStringView CookedDirectory, const FMeshData* Earlier);

    /** Fills what Read wants from the data cooked for File in Directory, when it is there and matches File as it is
     *  now; the rest stays unset */
    static void ReadCooked(struct FMeshRead& Read, FStringView File, FStringView Directory);

    /** Takes the finished read of Entry, the mesh Id, and logs what it found */
    void FinishRead(FAssetId Id, FMeshEntry& Entry);

private: // Variables
    /** Finds the files of assets; the loader's creator owns it */
    const class MAssetRegistry& Registry;

    /** Runs the reads, or null to read on the calling thread; the application owns it */
    class MJobSystem* Jobs = nullptr;

    /** The meshes asked for, by asset */
    TMap<FAssetId, FMeshEntry> Meshes;

    /** The height maps asked for, by asset */
    TMap<FAssetId, FHeightMapEntry> HeightMaps;

    /** How many reads took everything from cooked data */
    int32 CookedHits = 0;

    /** False to read models from their sources only */
    bool bReadCooked = true;

    /** How many reads of a model that can be cooked read some of it from its source */
    int32 CookedMisses = 0;

    /** How many holders each acquired id has */
    TMap<FAssetId, int32> Holders;

    /** The ids made in code that were removed, until they are taken */
    TArray<FAssetId> Removed;

    /** How many times a mesh got new data */
    uint32 MeshReads = 0;
};
