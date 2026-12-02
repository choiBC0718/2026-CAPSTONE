// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Map/RoomTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "CAP_MonsterRegistrySubsystem.generated.h"

class UCAP_MonsterDataAsset;

/**
 * 프로젝트의 모든 UCAP_MonsterDataAsset을 AssetRegistry로 찾아 보관합니다 (CAP_SynergySubsystem과 같은 방식).
 * 방 스포너가 여기서 자동 등록 몬스터를 받아 스폰 풀에 합칩니다.
 * 패키징 빌드에서도 찾을 수 있도록 Config/DefaultGame.ini의 DirectoriesToAlwaysCook에 데이터 폴더를 넣어두었습니다.
 */
UCLASS()
class UCAP_MonsterRegistrySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** 패키지 경로 순으로 정렬된 전체 몬스터 데이터 (시드가 같으면 스폰 결과도 같도록 순서 고정) */
	const TArray<TObjectPtr<UCAP_MonsterDataAsset>>& GetAllMonsters() const { return Monsters; }

	/** bAutoRegister가 켜져 있고 해당 방 타입에 등장 가능한 몬스터만 돌려줍니다. */
	void GetAutoRegisteredMonsters(ERoomType RoomType, TArray<UCAP_MonsterDataAsset*>& OutMonsters) const;

private:
	UPROPERTY()
	TArray<TObjectPtr<UCAP_MonsterDataAsset>> Monsters;
};
