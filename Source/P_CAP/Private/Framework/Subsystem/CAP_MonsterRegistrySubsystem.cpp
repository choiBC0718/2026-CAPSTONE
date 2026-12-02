// Fill out your copyright notice in the Description page of Project Settings.

#include "Framework/Subsystem/CAP_MonsterRegistrySubsystem.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Data/CAP_MonsterDataAsset.h"

void UCAP_MonsterRegistrySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
	IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();
	AssetRegistry.SearchAllAssets(true);

	TArray<FAssetData> AssetDataList;
	AssetRegistry.GetAssetsByClass(UCAP_MonsterDataAsset::StaticClass()->GetClassPathName(), AssetDataList, /*bSearchSubClasses*/ true);

	// 패키지 경로 순으로 정렬해 매번 같은 순서로 등록 (방 스폰 랜덤 스트림의 결정성 유지)
	AssetDataList.Sort([](const FAssetData& A, const FAssetData& B)
	{
		return A.PackageName.LexicalLess(B.PackageName);
	});

	Monsters.Reset();
	TArray<FString> Names;
	for (const FAssetData& AssetData : AssetDataList)
	{
		if (UCAP_MonsterDataAsset* MonsterData = Cast<UCAP_MonsterDataAsset>(AssetData.GetAsset()))
		{
			Monsters.Add(MonsterData);
			Names.Add(MonsterData->GetName());
		}
	}

	UE_LOG(LogTemp, Log, TEXT("[MonsterRegistry] Registered %d monsters: %s"), Monsters.Num(), *FString::Join(Names, TEXT(", ")));
}

void UCAP_MonsterRegistrySubsystem::GetAutoRegisteredMonsters(ERoomType RoomType, TArray<UCAP_MonsterDataAsset*>& OutMonsters) const
{
	for (UCAP_MonsterDataAsset* MonsterData : Monsters)
	{
		if (MonsterData && MonsterData->Spawn.bAutoRegister && MonsterData->Spawn.AllowsRoomType(RoomType))
		{
			OutMonsters.Add(MonsterData);
		}
	}
}
