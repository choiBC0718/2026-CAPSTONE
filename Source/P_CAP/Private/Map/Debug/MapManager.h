// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "Map/MapLayout.h"
#include "Map/MapGenerator.h"
#include "Map/RoomActor/RoomActor.h"
#include "Map/RoomActor/DoorDirection.h"
#include "Map/RoomActor/Monster/RoomMonsterSpawnDataAsset.h"
#include "Map/RoomActor/RoomSizeSettings.h"
#include "Map/SpecialRoomTransitionSubsystem.h"
#include "Stage/StageDataAsset.h"
#include "Stage/StageLoadingWidget.h"
#include "MapManager.generated.h"

class AStageExitActor;
class ANextRoomChoiceManager;

UCLASS()
class AMapManager : public AActor
{
	GENERATED_BODY()
	
public:
	AMapManager();

	/* 현재 생성된 맵 결과 반환 */
	const FMapLayout& GetCurrentLayout() const { return CurrentLayout; }
	bool HasRestoredSpecialRoomState() const { return bHasRestoredSpecialRoomState; }
	const TSet<FIntPoint>& GetRestoredVisitedRoomGridPositions() const { return RestoredVisitedRoomGridPositions; }
	FIntPoint GetRestoredCurrentRoomGridPos() const { return RestoredCurrentRoomGridPos; }

	/* 현재 사용 중인 시드 반환 */
	int32 GetCurrentSeed() const { return CurrentSeed; }

	/* 방 간격 반환 */
	float GetRoomSpacing() const;

	/* 현재 스폰된 RoomActor 중에서 그 좌표에 해당하는 방 반환 */
	ARoomActor* FindSpawnedRoomByGridPos(const FIntPoint& InGridPos) const;
	void SetStageExitEnabledForRoom(const ARoomActor* RoomActor, bool bEnabled);

	FRoomData* FindRoomData(const FIntPoint& InGridPos);
	const FRoomData* FindRoomData(const FIntPoint& InGridPos) const;

	void MovePlayerToRoom(ACharacter* PlayerCharacter, const FIntPoint& TargetRoomPos, EDoorDirection ExitDirection);

	/* 플레이어를 실제 이동시키는 함수 */
	void RequestMovePlayer(ACharacter* PlayerCharacter, const FIntPoint& TargetRoomPos, EDoorDirection ExitDirection);

	void GenerateStage(const FStageConfig& StageConfig);
	void ClearCurrentStage();
	/* 최근 방에 등장한 몬스터 종류 키 (데이터 기반 몬스터는 몬스터 데이터, 기존 몬스터는 클래스) */
	const TArray<TObjectPtr<UObject>>& GetRecentMonsterClasses() const { return RecentMonsterClasses; }
	void RecordRoomMonsterClasses(const TArray<TObjectPtr<UObject>>& MonsterKeys);

	/* 가장 최근에 맵 생성에 적용된 K-Means 성향 — Blueprint 위젯에서 읽기용 */
	UPROPERTY(BlueprintReadOnly, Category="AI Tendency")
	FPlayerTendencyModifier LastAppliedTendency;

	/* true면 K-Means 무시하고 아래 수치를 직접 사용 (에디터 테스트용) */
	UPROPERTY(EditAnywhere, Category="AI Tendency|Manual Override")
	bool bUseManualTendency = false;

	UPROPERTY(EditAnywhere, Category="AI Tendency|Manual Override", meta=(EditCondition="bUseManualTendency"))
	FPlayerTendencyModifier ManualTendency;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TObjectPtr<UMapGenerator> MapGenerator;

	UPROPERTY(EditAnywhere, Category="Map")
	int32 CurrentSeed = 12345;

	UPROPERTY(EditAnywhere, Category="Map")
	int32 CurrentRoomCount = 10;

	UPROPERTY(EditAnywhere, Category="Map")
	bool bUseRandomSeedOnBeginPlay = false;

	UPROPERTY(EditAnywhere, Category="Map")
	bool bGenerateMapOnBeginPlay = true;

	UPROPERTY(EditAnywhere, Category="Map Spawn")
	TSubclassOf<ARoomActor> RoomActorClass;

	UPROPERTY(EditAnywhere, Category="Map Spawn")
	float RoomSpacing = 2200.f;

	UPROPERTY(EditAnywhere, Category="Map Spawn")
	TObjectPtr<URoomSizeSettings> RoomSizeSettings;

	UPROPERTY(EditAnywhere, Category="Map Spawn", meta=(ClampMin="0.0"))
	float RoomEntryZOffset = 80.f;

	UPROPERTY(EditAnywhere, Category="Special Room")
	FName ShopLevelName = TEXT("ShopRoom");

	UPROPERTY(EditAnywhere, Category="Special Room")
	FName RewardLevelName = TEXT("RewardRoom");

	UPROPERTY(EditAnywhere, Category="Special Room|Loading")
	TSubclassOf<UStageLoadingWidget> SpecialRoomLoadingWidgetClass;

	UPROPERTY(EditAnywhere, Category="Special Room|Loading", meta=(ClampMin="0.0"))
	float SpecialRoomOpenLevelDelay = 0.15f;

	UPROPERTY(EditAnywhere, Category="Stage Exit")
	TSubclassOf<AStageExitActor> StageExitActorClass;

	UPROPERTY(EditAnywhere, Category="Stage Exit")
	FVector StageExitLocalOffset = FVector(0.f, 0.f, 120.f);

	UPROPERTY(EditAnywhere, Category="Stage Exit|Temporary")
	bool bSpawnStageExitActor = true;

	UPROPERTY(EditAnywhere, Category="Stage Exit|Temporary")
	TSubclassOf<AActor> BossRoomTemporaryActorClass;

	UPROPERTY(EditAnywhere, Category="Stage Exit|Temporary")
	FVector BossRoomTemporaryActorLocalOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category="Room Choice")
	TSubclassOf<ANextRoomChoiceManager> NextRoomChoiceManagerClass;

	UPROPERTY()
	TObjectPtr<ANextRoomChoiceManager> NextRoomChoiceManager;

	UPROPERTY()
	FMapLayout CurrentLayout;

	UPROPERTY()
	TArray<TObjectPtr<ARoomActor>> SpawnedRooms;

	UPROPERTY()
	TArray<TObjectPtr<AStageExitActor>> SpawnedStageExits;

	UPROPERTY()
	TArray<TObjectPtr<AActor>> SpawnedBossRoomTemporaryActors;

	UPROPERTY()
	TObjectPtr<URoomMonsterSpawnDataAsset> CurrentMonsterSpawnDataAsset;

	UPROPERTY(Transient)
	TObjectPtr<UStageLoadingWidget> ActiveSpecialRoomLoadingWidget;

	FName PendingSpecialRoomLevelName = NAME_None;
	FTimerHandle SpecialRoomLoadingProgressTimerHandle;
	float SpecialRoomLoadingElapsedTime = 0.f;

	/* 좌표 기반 빠른 조회용 */
	UPROPERTY()
	TMap<FIntPoint, TObjectPtr<ARoomActor>> SpawnedRoomMap;

	UPROPERTY()
	TArray<TObjectPtr<UObject>> RecentMonsterClasses;

	TSet<FIntPoint> RestoredVisitedRoomGridPositions;
	FIntPoint RestoredCurrentRoomGridPos = FIntPoint::ZeroValue;
	bool bHasRestoredSpecialRoomState = false;

	void BindInput();
	void RegenerateWithRandomSeed();
	void RegenerateWithCurrentSeed();

	void EnsureMapGenerator();
	void EnsureNextRoomChoiceManager();
	float GetEffectiveRoomSpacing() const;
	void GenerateMapAndSpawnRooms();
	void SpawnRooms(const FMapLayout& Layout);
	bool TryRestoreSpecialRoomReturn();
	void ApplySpecialRoomReturnState(const FSpecialRoomReturnState& ReturnState);
	void MovePlayerToReturnRoom(const FSpecialRoomReturnState& ReturnState);
	bool TryOpenSpecialRoomLevel(const FRoomData& RoomData, const FIntPoint& TargetRoomPos, EDoorDirection ExitDirection);
	void SaveSpecialRoomReturnState(const FIntPoint& TargetRoomPos, EDoorDirection ExitDirection);
	void OpenSpecialRoomLevelWithLoading(FName LevelName);
	void UpdateSpecialRoomLoadingProgress();
	void OpenPendingSpecialRoomLevel();
	void SpawnStageExitInRoom(ARoomActor* RoomActor, const FRoomData& RoomData);
	void SpawnBossRoomTemporaryActor(ARoomActor* RoomActor);
	void MovePlayerToStartRoom();
	void ClearSpawnedStageExits();
	void ClearSpawnedRooms();
};
