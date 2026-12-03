#include "Records/MMoonMinerRecords.h"

#include "Game/GameTypes.h"
#include "SaveGame/MSaveGames.h"

MMoonMinerRecords::MMoonMinerRecords(MSaveGames& InSaves)
    : Saves(InSaves)
{
    if (const TResult<bool> Loaded = Saves.Load(SlotName, Save); Loaded.IsError())
    {
        FLog::Warning(LogMoonMiner, "The records start empty: {}", Loaded.GetError().Message);
    }
}

void MMoonMinerRecords::AddScore(int32 Score)
{
    if (Score <= Save.BestScore)
    {
        return;
    }
    Save.BestScore = Score;
    if (const TResult<void> Saved = Saves.Save(SlotName, Save); Saved.IsError())
    {
        FLog::Warning(LogMoonMiner, "The best score is not saved: {}", Saved.GetError().Message);
    }
}
