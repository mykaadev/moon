#pragma once

#include "CoreMinimal.h"
#include "Records/Data/FMoonMinerSave.h"
#include "World/MSubsystem.h"

// The best score, read from the save slot when the session starts and saved each time a run
// beats it. It lives in the session, not in a world, so it lasts through every run and, in the
// editor, from one Play to the next
class MMoonMinerRecords final : public MSubsystem
{
public: // Functions
    /** Records kept in the slot of InSaves */
    explicit MMoonMinerRecords(class MSaveGames& InSaves);

    /** Keeps Score, and saves it, when it beats the best so far */
    void AddScore(int32 Score);

    /** The best score so far */
    [[nodiscard]] int32 GetBestScore() const { return Save.BestScore; }

private: // Variables
    /** Where the records are saved */
    class MSaveGames& Saves;

    /** The records */
    FMoonMinerSave Save;

    /** The save slot */
    static constexpr FStringView SlotName = "Records";
};
