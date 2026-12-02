// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Character.h"
#include "Map/RoomActor/Interior/RoomInteriorData.h"
#include "Map/RoomData.h"
#include "AI/PlayerBehaviorLearner.h"
#include "Map/RoomActor/Monster/RoomMonsterSpawnDataAsset.h"
#include "RoomMonsterSpawnerComponent.generated.h"

class UCAP_MonsterDataAsset;

struct FRoomMonsterSpawnPick
{
	TSubclassOf<ACharacter> MonsterClass;
	/** 데이터 기반 몬스터면 스폰 직후 이 데이터를 주입합니다. */
	UCAP_MonsterDataAsset* MonsterData = nullptr;
	/** 같은 종류 판정 키 (데이터 또는 클래스) */
	const UObject* SpawnKey = nullptr;
	int32 MaxMonstersPerCell = 1;
};

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class URoomMonsterSpawnerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URoomMonsterSpawnerComponent();

	void SetSpawnDataAsset(URoomMonsterSpawnDataAsset* InSpawnDataAsset);

	void SpawnMonsters(
		const FRoomData& RoomData,
		const FRoomInteriorLayout& InteriorLayout,
		int32 MapSeed,
		const FTransform& RoomTransform,
		const FPlayerTendencyModifier& Tendency = FPlayerTendencyModifier{},
		const TArray<TObjectPtr<UObject>>& RecentMonsterKeys = TArray<TObjectPtr<UObject>>{});

	int32 SpawnReinforcement(
		const FRoomData& RoomData,
		const FRoomInteriorLayout& InteriorLayout,
		int32 MapSeed,
		const FTransform& RoomTransform,
		const FPlayerTendencyModifier& Tendency,
		int32 ReinforcementIndex);

	int32 PreviewReinforcement(
		const FRoomData& RoomData,
		const FRoomInteriorLayout& InteriorLayout,
		int32 MapSeed,
		const FTransform& RoomTransform,
		const FPlayerTendencyModifier& Tendency,
		int32 ReinforcementIndex);

	void ClearSpawnedMonsters();

	void ActivateSpawnedMonsters(AActor* TargetActor);
	void DeactivateSpawnedMonsters();
	bool HasSpawnedMonsters() const;
	bool AreAllSpawnedMonstersDefeated() const;
	int32 GetAliveSpawnedMonsterCount() const;
	int32 GetNumSpawnedMonsters() const { return SpawnedMonsters.Num(); }
	/** 이번 방에 스폰된 몬스터 종류 키 (데이터 기반이면 몬스터 데이터, 아니면 클래스) */
	TArray<TObjectPtr<UObject>> GetSpawnedMonsterKeys() const;
	/** 데이터에셋에 적힌 원본 규칙 (증원 설정 조회용). 몬스터 풀은 자동 등록 전 상태입니다. */
	const FRoomMonsterSpawnRule* GetSpawnRule(ERoomType RoomType) const;
	/** 원본 규칙 + 자동 등록 몬스터를 합친 실제 스폰용 규칙 */
	bool BuildEffectiveSpawnRule(ERoomType RoomType, FRoomMonsterSpawnRule& OutRule) const;

private:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster Spawn", meta=(AllowPrivateAccess="true"))
	TObjectPtr<URoomMonsterSpawnDataAsset> SpawnDataAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster Spawn", meta=(AllowPrivateAccess="true", ClampMin="0.0"))
	float SpawnZOffset = 95.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster Spawn", meta=(AllowPrivateAccess="true", ClampMin="0.0"))
	float SpawnJitter = 75.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster Spawn", meta=(AllowPrivateAccess="true", ClampMin="0"))
	int32 SpawnLocationMaxRetries = 12;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster Spawn", meta=(AllowPrivateAccess="true", ClampMin="0.0"))
	float SpawnCollisionPadding = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster Spawn", meta=(AllowPrivateAccess="true", ClampMin="0"))
	int32 DoorExclusionRadiusInCells = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster Spawn", meta=(AllowPrivateAccess="true", ClampMin="0"))
	int32 WallExclusionRadiusInCells = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster Spawn", meta=(AllowPrivateAccess="true", ClampMin="0.0"))
	float CenterSpawnBias = 1.5f;

	UPROPERTY()
	TArray<TObjectPtr<ACharacter>> SpawnedMonsters;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> RecentMonsterKeysForRoom;

	TArray<FRoomMonsterSpawnPick> BuildMonsterSpawnList(
		const FRoomMonsterSpawnRule& SpawnRule,
		FRandomStream& RandomStream,
		const TArray<TObjectPtr<UObject>>& RecentKeys) const;

	int32 SpawnMonstersFromRule(
		const FRoomData& RoomData,
		const FRoomInteriorLayout& InteriorLayout,
		int32 MapSeed,
		const FTransform& RoomTransform,
		const FPlayerTendencyModifier& Tendency,
		const FRoomMonsterSpawnRule& SpawnRule,
		int32 RandomSalt,
		bool bClearExisting,
		const TArray<TObjectPtr<UObject>>& RecentKeys,
		const FRoomReinforcementRule* ReinforcementRule = nullptr,
		bool bTelegraphOnly = false);

	const FRoomMonsterSpawnEntry* PickMonsterEntry(
		const FRoomMonsterSpawnRule& SpawnRule,
		const TMap<const UObject*, int32>& SelectedCounts,
		int32 RemainingScore,
		FRandomStream& RandomStream,
		const TArray<TObjectPtr<UObject>>& RecentKeys) const;

	TArray<FIntPoint> CollectSpawnableCells(const FRoomInteriorLayout& InteriorLayout) const;
	bool IsNearReservedDoorCell(const FRoomInteriorLayout& InteriorLayout, const FIntPoint& CellCoord) const;
	bool IsNearRoomEdge(const FRoomInteriorLayout& InteriorLayout, const FIntPoint& CellCoord) const;
	void SortCellsByCenterBias(TArray<FIntPoint>& SpawnableCells, const FRoomInteriorLayout& InteriorLayout, FRandomStream& RandomStream, float ExplorationRate) const;
	FVector GetCellLocalCenter(const FRoomInteriorLayout& InteriorLayout, const FIntPoint& CellCoord) const;
	FVector GetFormationOffset(int32 MonsterIndexInCell, int32 MonsterCountInCell, float CellSize) const;
	TSubclassOf<ACharacter> ResolveMonsterClassForData(const UCAP_MonsterDataAsset* MonsterData) const;
	float GetSpawnZOffset(const FRoomMonsterSpawnPick& SpawnPick) const;
	bool TryBuildSpawnLocation(
		const FRoomMonsterSpawnPick& SpawnPick,
		const FRoomInteriorLayout& InteriorLayout,
		const FIntPoint& CellCoord,
		int32 MonsterIndexInCell,
		int32 MonsterCountInCell,
		const FTransform& RoomTransform,
		FRandomStream& RandomStream,
		FVector& OutWorldLocation) const;
	bool IsSpawnLocationFree(const FRoomMonsterSpawnPick& SpawnPick, const FVector& WorldLocation) const;
	FRandomStream MakeRoomRandomStream(const FRoomData& RoomData, int32 MapSeed, int32 RandomSalt = 0) const;
};
