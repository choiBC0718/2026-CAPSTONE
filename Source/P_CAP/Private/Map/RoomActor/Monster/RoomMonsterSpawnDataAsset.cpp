// Fill out your copyright notice in the Description page of Project Settings.

#include "Map/RoomActor/Monster/RoomMonsterSpawnDataAsset.h"

#include "Data/CAP_MonsterDataAsset.h"

UObject* FRoomMonsterSpawnEntry::GetSpawnKey() const
{
	if (MonsterData)
	{
		return MonsterData;
	}
	return MonsterClass.Get();
}

const FRoomMonsterSpawnRule* URoomMonsterSpawnDataAsset::FindRule(ERoomType RoomType) const
{
	for (const FRoomMonsterSpawnRule& Rule : SpawnRules)
	{
		if (Rule.RoomType == RoomType)
		{
			return &Rule;
		}
	}

	return nullptr;
}

bool URoomMonsterSpawnDataAsset::IsMonsterExcluded(const UCAP_MonsterDataAsset* MonsterData) const
{
	return MonsterData && ExcludedMonsters.ContainsByPredicate([MonsterData](const TObjectPtr<UCAP_MonsterDataAsset>& Excluded)
	{
		return Excluded.Get() == MonsterData;
	});
}
