// Copyright Jacob Jones 2026


#include "Data/ArenaMaps.h"

bool UArenaMapsDataAsset::GetRandomArenaMapPath(FString& OutMapPath) const
{
    OutMapPath.Empty();

    if (ArenaMaps.IsEmpty())
    {
        return false;
    }
    int32 SelectedIndex = INDEX_NONE;
    int32 ValidMapCount = 0;


    for (int32 i = 0; i < ArenaMaps.Num(); ++i)
    {
        if (ArenaMaps[i].IsNull())
        {
            continue;
        }

        ++ValidMapCount;

        if (FMath::RandRange(1, ValidMapCount) == 1)
        {
            SelectedIndex = i;
        }
    }

    if (SelectedIndex == INDEX_NONE)
    {
        return false;
    }

    OutMapPath = ArenaMaps[SelectedIndex].ToSoftObjectPath().GetLongPackageName();

    return !OutMapPath.IsEmpty();
}