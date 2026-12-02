// Fill out your copyright notice in the Description page of Project Settings.

#include "Map/RoomActor/Monster/RoomMonsterSpawnerComponent.h"

#include "Character/AI/CAP_EnemyCharacter.h"
#include "Character/CAP_Character.h"
#include "Components/CapsuleComponent.h"
#include "Data/CAP_MonsterDataAsset.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Framework/Subsystem/CAP_MonsterRegistrySubsystem.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Map/RoomActor/Monster/RoomMonsterSpawnDataAsset.h"
#include "NiagaraFunctionLibrary.h"

namespace
{
	constexpr int32 BossRoomMonsterScoreMultiplier = 2;

	bool ContainsSpawnKey(const TArray<TObjectPtr<UObject>>& Keys, const UObject* Key)
	{
		return Key && Keys.ContainsByPredicate([Key](const TObjectPtr<UObject>& Existing)
		{
			return Existing.Get() == Key;
		});
	}

	struct FRoomMonsterCellPlacement
	{
		FRoomMonsterSpawnPick SpawnPick;
		int32 CellIndex = INDEX_NONE;
		int32 MonsterIndexInCell = 0;
		int32 MonsterCountInCell = 1;
	};
}

URoomMonsterSpawnerComponent::URoomMonsterSpawnerComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void URoomMonsterSpawnerComponent::SetSpawnDataAsset(URoomMonsterSpawnDataAsset* InSpawnDataAsset)
{
	if (InSpawnDataAsset)
	{
		SpawnDataAsset = InSpawnDataAsset;
	}
}

void URoomMonsterSpawnerComponent::SpawnMonsters(
	const FRoomData& RoomData,
	const FRoomInteriorLayout& InteriorLayout,
	int32 MapSeed,
	const FTransform& RoomTransform,
	const FPlayerTendencyModifier& Tendency,
	const TArray<TObjectPtr<UObject>>& RecentMonsterKeys)
{
	RecentMonsterKeysForRoom = RecentMonsterKeys;
	FRoomMonsterSpawnRule SpawnRule;
	bool bHasRule = BuildEffectiveSpawnRule(RoomData.RoomType, SpawnRule);
	if (RoomData.RoomType == ERoomType::Boss && (!bHasRule || SpawnRule.MonsterPool.IsEmpty()))
	{
		// The current spawn data asset only defines a Normal rule; reuse its pool for boss rooms.
		bHasRule = BuildEffectiveSpawnRule(ERoomType::Normal, SpawnRule);
	}
	if (!bHasRule)
	{
		return;
	}

	if (RoomData.RoomType == ERoomType::Boss)
	{
		SpawnRule.ScoreRange.X *= BossRoomMonsterScoreMultiplier;
		SpawnRule.ScoreRange.Y *= BossRoomMonsterScoreMultiplier;
	}

	SpawnMonstersFromRule(RoomData, InteriorLayout, MapSeed, RoomTransform, Tendency, SpawnRule, 0, true, RecentMonsterKeysForRoom);
}

int32 URoomMonsterSpawnerComponent::SpawnReinforcement(
	const FRoomData& RoomData,
	const FRoomInteriorLayout& InteriorLayout,
	int32 MapSeed,
	const FTransform& RoomTransform,
	const FPlayerTendencyModifier& Tendency,
	int32 ReinforcementIndex)
{
	FRoomMonsterSpawnRule ReinforcementSpawnRule;
	if (!BuildEffectiveSpawnRule(RoomData.RoomType, ReinforcementSpawnRule) || !ReinforcementSpawnRule.Reinforcements.IsValidIndex(ReinforcementIndex))
	{
		return 0;
	}

	const FRoomReinforcementRule ReinforcementRule = ReinforcementSpawnRule.Reinforcements[ReinforcementIndex];
	ReinforcementSpawnRule.ScoreRange = ReinforcementRule.ScoreRange;
	return SpawnMonstersFromRule(RoomData, InteriorLayout, MapSeed, RoomTransform, Tendency, ReinforcementSpawnRule, ReinforcementIndex + 1, false, RecentMonsterKeysForRoom, &ReinforcementRule);
}

int32 URoomMonsterSpawnerComponent::PreviewReinforcement(
	const FRoomData& RoomData,
	const FRoomInteriorLayout& InteriorLayout,
	int32 MapSeed,
	const FTransform& RoomTransform,
	const FPlayerTendencyModifier& Tendency,
	int32 ReinforcementIndex)
{
	FRoomMonsterSpawnRule ReinforcementSpawnRule;
	if (!BuildEffectiveSpawnRule(RoomData.RoomType, ReinforcementSpawnRule) || !ReinforcementSpawnRule.Reinforcements.IsValidIndex(ReinforcementIndex))
	{
		return 0;
	}

	const FRoomReinforcementRule ReinforcementRule = ReinforcementSpawnRule.Reinforcements[ReinforcementIndex];
	ReinforcementSpawnRule.ScoreRange = ReinforcementRule.ScoreRange;
	return SpawnMonstersFromRule(RoomData, InteriorLayout, MapSeed, RoomTransform, Tendency, ReinforcementSpawnRule, ReinforcementIndex + 1, false, RecentMonsterKeysForRoom, &ReinforcementRule, true);
}

int32 URoomMonsterSpawnerComponent::SpawnMonstersFromRule(
	const FRoomData& RoomData,
	const FRoomInteriorLayout& InteriorLayout,
	int32 MapSeed,
	const FTransform& RoomTransform,
	const FPlayerTendencyModifier& Tendency,
	const FRoomMonsterSpawnRule& SpawnRule,
	int32 RandomSalt,
	bool bClearExisting,
	const TArray<TObjectPtr<UObject>>& RecentKeys,
	const FRoomReinforcementRule* ReinforcementRule,
	bool bTelegraphOnly)
{
	if (bClearExisting)
	{
		ClearSpawnedMonsters();
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return 0;
	}

	// CombatAggression에 따라 ScoreRange 스케일 (0.5x ~ 1.5x)
	const float AggressionScale = FMath::Lerp(0.5f, 1.5f, Tendency.CombatAggression);

	FRoomMonsterSpawnRule AdjustedRule = SpawnRule;
	AdjustedRule.ScoreRange.X = FMath::Max(1, FMath::RoundToInt(SpawnRule.ScoreRange.X * AggressionScale));
	AdjustedRule.ScoreRange.Y = FMath::Max(1, FMath::RoundToInt(SpawnRule.ScoreRange.Y * AggressionScale));

	UE_LOG(LogTemp, Verbose, TEXT("[Spawn] Room(%d,%d) | Combat=%.2f AggrScale=%.2f | Score %d~%d → %d~%d"),
		RoomData.GridPos.X, RoomData.GridPos.Y,
		Tendency.CombatAggression, AggressionScale,
		SpawnRule.ScoreRange.X, SpawnRule.ScoreRange.Y,
		AdjustedRule.ScoreRange.X, AdjustedRule.ScoreRange.Y);

	FRandomStream RandomStream = MakeRoomRandomStream(RoomData, MapSeed, RandomSalt);
	TArray<FRoomMonsterSpawnPick> MonsterSpawnList = BuildMonsterSpawnList(AdjustedRule, RandomStream, RecentKeys);
	if (MonsterSpawnList.IsEmpty())
	{
		return 0;
	}

	TArray<FIntPoint> SpawnableCells = CollectSpawnableCells(InteriorLayout);
	if (SpawnableCells.IsEmpty())
	{
		return 0;
	}

	// ExplorationRate=0 → 중앙 셀 우선, ExplorationRate=1 → 외곽 셀 우선
	SortCellsByCenterBias(SpawnableCells, InteriorLayout, RandomStream, Tendency.ExplorationRate);

	// 셀 하나에는 한 종류만 배치. 데이터 기반 몬스터는 같은 공용 클래스를 쓰므로 클래스 대신 스폰 키로 구분합니다.
	TArray<TMap<const UObject*, int32>> CellMonsterCounts;
	CellMonsterCounts.SetNum(SpawnableCells.Num());

	TArray<const UObject*> CellMonsterKeys;
	CellMonsterKeys.Init(nullptr, SpawnableCells.Num());

	TArray<FRoomMonsterCellPlacement> Placements;
	Placements.Reserve(MonsterSpawnList.Num());

	for (const FRoomMonsterSpawnPick& SpawnPick : MonsterSpawnList)
	{
		for (int32 CellIndex = 0; CellIndex < SpawnableCells.Num(); ++CellIndex)
		{
			if (CellMonsterKeys[CellIndex] && CellMonsterKeys[CellIndex] != SpawnPick.SpawnKey)
			{
				continue;
			}

			const int32 CurrentCellCount = CellMonsterCounts[CellIndex].FindRef(SpawnPick.SpawnKey);
			if (CurrentCellCount >= FMath::Max(1, SpawnPick.MaxMonstersPerCell))
			{
				continue;
			}

			FRoomMonsterCellPlacement& Placement = Placements.AddDefaulted_GetRef();
			Placement.SpawnPick = SpawnPick;
			Placement.CellIndex = CellIndex;
			Placement.MonsterIndexInCell = CurrentCellCount;

			CellMonsterCounts[CellIndex].FindOrAdd(SpawnPick.SpawnKey)++;
			CellMonsterKeys[CellIndex] = SpawnPick.SpawnKey;
			break;
		}
	}

	TArray<int32> TotalMonsterCountsByCell;
	TotalMonsterCountsByCell.Init(0, SpawnableCells.Num());
	for (const FRoomMonsterCellPlacement& Placement : Placements)
	{
		if (TotalMonsterCountsByCell.IsValidIndex(Placement.CellIndex))
		{
			TotalMonsterCountsByCell[Placement.CellIndex]++;
		}
	}

	TArray<int32> SpawnedMonsterCountsByCell;
	SpawnedMonsterCountsByCell.Init(0, SpawnableCells.Num());

	int32 SpawnedCount = 0;
	for (FRoomMonsterCellPlacement& Placement : Placements)
	{
		if (!SpawnableCells.IsValidIndex(Placement.CellIndex))
		{
			continue;
		}

		Placement.MonsterIndexInCell = SpawnedMonsterCountsByCell[Placement.CellIndex]++;
		Placement.MonsterCountInCell = TotalMonsterCountsByCell[Placement.CellIndex];

		FVector WorldLocation = FVector::ZeroVector;
		if (!TryBuildSpawnLocation(
			Placement.SpawnPick,
			InteriorLayout,
			SpawnableCells[Placement.CellIndex],
			Placement.MonsterIndexInCell,
			Placement.MonsterCountInCell,
			RoomTransform,
			RandomStream,
			WorldLocation))
		{
			UE_LOG(LogTemp, Warning, TEXT("[Spawn] Failed to find free monster spawn location in Room(%d,%d). Monster skipped."),
				RoomData.GridPos.X,
				RoomData.GridPos.Y);
			continue;
		}

		if (bTelegraphOnly)
		{
			if (ReinforcementRule && ReinforcementRule->TelegraphVFX)
			{
				const FVector SpawnFloorLocation = WorldLocation - RoomTransform.TransformVector(FVector(0.f, 0.f, GetSpawnZOffset(Placement.SpawnPick)));
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(
					World,
					ReinforcementRule->TelegraphVFX,
					SpawnFloorLocation + FVector(0.f, 0.f, 2.f),
					FRotator::ZeroRotator,
					ReinforcementRule->TelegraphVFXScale);
			}

			if (ReinforcementRule && ReinforcementRule->TelegraphSound && SpawnedCount == 0)
			{
				UGameplayStatics::PlaySoundAtLocation(
					World,
					ReinforcementRule->TelegraphSound,
					WorldLocation);
			}

			// Keep the deterministic random stream aligned with the later spawn pass,
			// which also rolls a facing direction for every valid location.
			(void)RandomStream.FRandRange(0.f, 360.f);
			++SpawnedCount;
			continue;
		}

		const FRotator SpawnRotation(0.f, RandomStream.FRandRange(0.f, 360.f), 0.f);
		ACharacter* SpawnedMonster = nullptr;

		if (Placement.SpawnPick.MonsterData)
		{
			// 데이터 기반 몬스터: BeginPlay 전에 데이터를 넣어야 하므로 지연 스폰
			const FTransform SpawnTransform(SpawnRotation, WorldLocation);
			SpawnedMonster = World->SpawnActorDeferred<ACharacter>(
				Placement.SpawnPick.MonsterClass,
				SpawnTransform,
				GetOwner(),
				nullptr,
				ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);

			if (SpawnedMonster)
			{
				if (ACAP_EnemyCharacter* EnemyCharacter = Cast<ACAP_EnemyCharacter>(SpawnedMonster))
				{
					EnemyCharacter->SetMonsterData(Placement.SpawnPick.MonsterData);
				}
				SpawnedMonster->FinishSpawning(SpawnTransform);
				if (!IsValid(SpawnedMonster))
				{
					SpawnedMonster = nullptr;
				}
			}
		}
		else
		{
			FActorSpawnParameters SpawnParams;
			SpawnParams.Owner = GetOwner();
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;

			SpawnedMonster = World->SpawnActor<ACharacter>(
				Placement.SpawnPick.MonsterClass,
				WorldLocation,
				SpawnRotation,
				SpawnParams);
		}

		if (SpawnedMonster)
		{
			SpawnedMonster->SpawnDefaultController();
			SpawnedMonsters.Add(SpawnedMonster);
			++SpawnedCount;

			if (ReinforcementRule)
			{
				const FVector EffectLocation = WorldLocation + ReinforcementRule->SpawnVFXOffset;
				if (ReinforcementRule->SpawnVFX)
				{
					UNiagaraFunctionLibrary::SpawnSystemAtLocation(
						World,
						ReinforcementRule->SpawnVFX,
						EffectLocation,
						SpawnedMonster->GetActorRotation(),
						ReinforcementRule->SpawnVFXScale);
				}

				if (ReinforcementRule->SpawnSound)
				{
					UGameplayStatics::PlaySoundAtLocation(
						World,
						ReinforcementRule->SpawnSound,
						EffectLocation);
				}
			}
		}
	}

	return SpawnedCount;
}

TArray<TObjectPtr<UObject>> URoomMonsterSpawnerComponent::GetSpawnedMonsterKeys() const
{
	TArray<TObjectPtr<UObject>> Keys;
	for (const ACharacter* Monster : SpawnedMonsters)
	{
		if (!IsValid(Monster))
		{
			continue;
		}

		UObject* Key = Monster->GetClass();
		if (const UCAP_MonsterDataAsset* MonsterData = UCAP_MonsterDataAsset::FindForActor(Monster))
		{
			Key = const_cast<UCAP_MonsterDataAsset*>(MonsterData);
		}

		if (!ContainsSpawnKey(Keys, Key))
		{
			Keys.Add(Key);
		}
	}
	return Keys;
}

void URoomMonsterSpawnerComponent::ClearSpawnedMonsters()
{
	for (ACharacter* Monster : SpawnedMonsters)
	{
		if (IsValid(Monster))
		{
			Monster->Destroy();
		}
	}

	SpawnedMonsters.Empty();
}

void URoomMonsterSpawnerComponent::ActivateSpawnedMonsters(AActor* TargetActor)
{
	for (ACharacter* Monster : SpawnedMonsters)
	{
		ACAP_EnemyCharacter* EnemyCharacter = Cast<ACAP_EnemyCharacter>(Monster);
		if (IsValid(EnemyCharacter))
		{
			EnemyCharacter->OnRoomActivated(TargetActor);
		}
	}
}

void URoomMonsterSpawnerComponent::DeactivateSpawnedMonsters()
{
	for (ACharacter* Monster : SpawnedMonsters)
	{
		ACAP_EnemyCharacter* EnemyCharacter = Cast<ACAP_EnemyCharacter>(Monster);
		if (IsValid(EnemyCharacter))
		{
			EnemyCharacter->OnRoomDeactivated();
		}
	}
}

bool URoomMonsterSpawnerComponent::HasSpawnedMonsters() const
{
	for (const ACharacter* Monster : SpawnedMonsters)
	{
		if (IsValid(Monster))
		{
			return true;
		}
	}

	return false;
}

bool URoomMonsterSpawnerComponent::AreAllSpawnedMonstersDefeated() const
{
	const bool bHadTrackedMonsters = !SpawnedMonsters.IsEmpty();

	for (const ACharacter* Monster : SpawnedMonsters)
	{
		if (!IsValid(Monster))
		{
			continue;
		}

		const ACAP_Character* CAPCharacter = Cast<ACAP_Character>(Monster);
		if (!CAPCharacter || !CAPCharacter->IsDead())
		{
			return false;
		}
	}

	return bHadTrackedMonsters;
}

int32 URoomMonsterSpawnerComponent::GetAliveSpawnedMonsterCount() const
{
	int32 AliveCount = 0;
	for (const ACharacter* Monster : SpawnedMonsters)
	{
		if (!IsValid(Monster))
		{
			continue;
		}

		const ACAP_Character* CAPCharacter = Cast<ACAP_Character>(Monster);
		if (!CAPCharacter || !CAPCharacter->IsDead())
		{
			++AliveCount;
		}
	}

	return AliveCount;
}

const FRoomMonsterSpawnRule* URoomMonsterSpawnerComponent::GetSpawnRule(ERoomType RoomType) const
{
	return SpawnDataAsset ? SpawnDataAsset->FindRule(RoomType) : nullptr;
}

bool URoomMonsterSpawnerComponent::BuildEffectiveSpawnRule(ERoomType RoomType, FRoomMonsterSpawnRule& OutRule) const
{
	const FRoomMonsterSpawnRule* BaseRule = GetSpawnRule(RoomType);
	if (!BaseRule)
	{
		return false;
	}

	OutRule = *BaseRule;

	// 1) 수동 항목 중 몬스터 데이터만 지정된 항목은 클래스를 채워 넣음
	for (FRoomMonsterSpawnEntry& Entry : OutRule.MonsterPool)
	{
		if (Entry.MonsterData && !Entry.MonsterClass)
		{
			Entry.MonsterClass = ResolveMonsterClassForData(Entry.MonsterData);
		}
	}

	// 2) 자동 등록 몬스터 추가 (수동으로 이미 넣은 데이터와 제외 목록은 건너뜀)
	if (!OutRule.bIncludeAutoRegisteredMonsters)
	{
		return true;
	}

	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UCAP_MonsterRegistrySubsystem* Registry = GameInstance ? GameInstance->GetSubsystem<UCAP_MonsterRegistrySubsystem>() : nullptr;
	if (!Registry)
	{
		return true;
	}

	TArray<UCAP_MonsterDataAsset*> AutoMonsters;
	Registry->GetAutoRegisteredMonsters(RoomType, AutoMonsters);
	for (UCAP_MonsterDataAsset* MonsterData : AutoMonsters)
	{
		if (SpawnDataAsset->IsMonsterExcluded(MonsterData))
		{
			continue;
		}

		const bool bAlreadyInPool = OutRule.MonsterPool.ContainsByPredicate([MonsterData](const FRoomMonsterSpawnEntry& Entry)
		{
			return Entry.MonsterData == MonsterData;
		});
		if (bAlreadyInPool)
		{
			continue;
		}

		const TSubclassOf<ACharacter> MonsterClass = ResolveMonsterClassForData(MonsterData);
		if (!MonsterClass)
		{
			continue;
		}

		FRoomMonsterSpawnEntry& NewEntry = OutRule.MonsterPool.AddDefaulted_GetRef();
		NewEntry.MonsterClass = MonsterClass;
		NewEntry.MonsterData = MonsterData;
		NewEntry.Cost = MonsterData->Spawn.Cost;
		NewEntry.Weight = MonsterData->Spawn.Weight;
		NewEntry.MaxCount = MonsterData->Spawn.MaxCount;
		NewEntry.MaxMonstersPerCell = MonsterData->Spawn.MaxMonstersPerCell;
	}

	return true;
}

TSubclassOf<ACharacter> URoomMonsterSpawnerComponent::ResolveMonsterClassForData(const UCAP_MonsterDataAsset* MonsterData) const
{
	if (!MonsterData)
	{
		return nullptr;
	}

	if (MonsterData->MonsterClassOverride)
	{
		return MonsterData->MonsterClassOverride.Get();
	}

	TSubclassOf<ACharacter> GenericClass = SpawnDataAsset ? SpawnDataAsset->GetGenericMonsterClass() : nullptr;
	if (!GenericClass || !GenericClass->IsChildOf(ACAP_EnemyCharacter::StaticClass()))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Spawn] %s skipped: set '공용 몬스터 클래스'(GenericMonsterClass) on %s to a CAP_EnemyCharacter blueprint (BP_MonsterGeneric)."),
			*MonsterData->GetName(), *GetNameSafe(SpawnDataAsset));
		return nullptr;
	}

	return GenericClass;
}

float URoomMonsterSpawnerComponent::GetSpawnZOffset(const FRoomMonsterSpawnPick& SpawnPick) const
{
	// 데이터 기반 몬스터는 캡슐 높이에 맞춰 바닥에 묻히지 않게 올림 (기존 몬스터는 기존 값 그대로)
	if (SpawnPick.MonsterData)
	{
		return FMath::Max(SpawnZOffset, SpawnPick.MonsterData->CapsuleHalfHeight + SpawnCollisionPadding);
	}
	return SpawnZOffset;
}

TArray<FRoomMonsterSpawnPick> URoomMonsterSpawnerComponent::BuildMonsterSpawnList(
	const FRoomMonsterSpawnRule& SpawnRule,
	FRandomStream& RandomStream,
	const TArray<TObjectPtr<UObject>>& RecentKeys) const
{
	TArray<FRoomMonsterSpawnPick> MonsterSpawnList;

	const int32 MinScore = FMath::Max(0, FMath::Min(SpawnRule.ScoreRange.X, SpawnRule.ScoreRange.Y));
	const int32 MaxScore = FMath::Max(0, FMath::Max(SpawnRule.ScoreRange.X, SpawnRule.ScoreRange.Y));
	if (MaxScore <= 0 || SpawnRule.MonsterPool.IsEmpty())
	{
		return MonsterSpawnList;
	}

	int32 RemainingScore = RandomStream.RandRange(MinScore, MaxScore);
	TMap<const UObject*, int32> SelectedCounts;

	while (RemainingScore > 0)
	{
		const FRoomMonsterSpawnEntry* PickedEntry = PickMonsterEntry(
			SpawnRule,
			SelectedCounts,
			RemainingScore,
			RandomStream,
			RecentKeys);

		if (!PickedEntry || !PickedEntry->MonsterClass)
		{
			break;
		}

		FRoomMonsterSpawnPick& SpawnPick = MonsterSpawnList.AddDefaulted_GetRef();
		SpawnPick.MonsterClass = PickedEntry->MonsterClass;
		SpawnPick.MonsterData = PickedEntry->MonsterData;
		SpawnPick.SpawnKey = PickedEntry->GetSpawnKey();
		SpawnPick.MaxMonstersPerCell = PickedEntry->MaxMonstersPerCell;

		SelectedCounts.FindOrAdd(SpawnPick.SpawnKey)++;
		RemainingScore -= FMath::Max(1, PickedEntry->Cost);
	}

	return MonsterSpawnList;
}

const FRoomMonsterSpawnEntry* URoomMonsterSpawnerComponent::PickMonsterEntry(
	const FRoomMonsterSpawnRule& SpawnRule,
	const TMap<const UObject*, int32>& SelectedCounts,
	int32 RemainingScore,
	FRandomStream& RandomStream,
	const TArray<TObjectPtr<UObject>>& RecentKeys) const
{
	int32 TotalWeight = 0;

	for (const FRoomMonsterSpawnEntry& Entry : SpawnRule.MonsterPool)
	{
		if (!Entry.MonsterClass || Entry.Cost > RemainingScore || Entry.Weight <= 0)
		{
			continue;
		}

		const int32 CurrentCount = SelectedCounts.FindRef(Entry.GetSpawnKey());
		if (CurrentCount >= Entry.MaxCount)
		{
			continue;
		}

		const int32 RepeatWeightScale = ContainsSpawnKey(RecentKeys, Entry.GetSpawnKey()) ? 1 : 4;
		TotalWeight += Entry.Weight * RepeatWeightScale;
	}

	if (TotalWeight <= 0)
	{
		return nullptr;
	}

	const int32 RandomPick = RandomStream.RandRange(1, TotalWeight);
	int32 RunningWeight = 0;

	for (const FRoomMonsterSpawnEntry& Entry : SpawnRule.MonsterPool)
	{
		if (!Entry.MonsterClass || Entry.Cost > RemainingScore || Entry.Weight <= 0)
		{
			continue;
		}

		const int32 CurrentCount = SelectedCounts.FindRef(Entry.GetSpawnKey());
		if (CurrentCount >= Entry.MaxCount)
		{
			continue;
		}

		const int32 RepeatWeightScale = ContainsSpawnKey(RecentKeys, Entry.GetSpawnKey()) ? 1 : 4;
		RunningWeight += Entry.Weight * RepeatWeightScale;
		if (RandomPick <= RunningWeight)
		{
			return &Entry;
		}
	}

	return nullptr;
}

TArray<FIntPoint> URoomMonsterSpawnerComponent::CollectSpawnableCells(
	const FRoomInteriorLayout& InteriorLayout) const
{
	TArray<FIntPoint> SpawnableCells;
	SpawnableCells.Reserve(InteriorLayout.Cells.Num());

	for (const FRoomInteriorCell& Cell : InteriorLayout.Cells)
	{
		if (Cell.Type == ERoomInteriorCellType::Empty &&
			!IsNearReservedDoorCell(InteriorLayout, Cell.Coord) &&
			!IsNearRoomEdge(InteriorLayout, Cell.Coord))
		{
			SpawnableCells.Add(Cell.Coord);
		}
	}

	return SpawnableCells;
}

bool URoomMonsterSpawnerComponent::IsNearReservedDoorCell(
	const FRoomInteriorLayout& InteriorLayout,
	const FIntPoint& CellCoord) const
{
	const int32 SafeRadius = FMath::Max(0, DoorExclusionRadiusInCells);
	if (SafeRadius <= 0)
	{
		return false;
	}

	for (const FRoomInteriorCell& Cell : InteriorLayout.Cells)
	{
		if (Cell.Type != ERoomInteriorCellType::ReservedDoor)
		{
			continue;
		}

		const int32 DistanceX = FMath::Abs(Cell.Coord.X - CellCoord.X);
		const int32 DistanceY = FMath::Abs(Cell.Coord.Y - CellCoord.Y);
		if (FMath::Max(DistanceX, DistanceY) <= SafeRadius)
		{
			return true;
		}
	}

	return false;
}

bool URoomMonsterSpawnerComponent::IsNearRoomEdge(
	const FRoomInteriorLayout& InteriorLayout,
	const FIntPoint& CellCoord) const
{
	const int32 SafeRadius = FMath::Max(0, WallExclusionRadiusInCells);
	if (SafeRadius <= 0)
	{
		return false;
	}

	return CellCoord.X < SafeRadius ||
		CellCoord.Y < SafeRadius ||
		CellCoord.X >= InteriorLayout.GridWidth - SafeRadius ||
		CellCoord.Y >= InteriorLayout.GridHeight - SafeRadius;
}

void URoomMonsterSpawnerComponent::SortCellsByCenterBias(
	TArray<FIntPoint>& SpawnableCells,
	const FRoomInteriorLayout& InteriorLayout,
	FRandomStream& RandomStream,
	float ExplorationRate) const
{
	if (SpawnableCells.Num() <= 1)
	{
		return;
	}

	const FVector2D GridCenter(
		(InteriorLayout.GridWidth - 1) * 0.5f,
		(InteriorLayout.GridHeight - 1) * 0.5f);
	const float MaxDistance = FVector2D(GridCenter).Size();
	const float SafeMaxDistance = FMath::Max(KINDA_SMALL_NUMBER, MaxDistance);
	const float Jitter = 0.1f;

	TMap<FIntPoint, float> CellScores;
	CellScores.Reserve(SpawnableCells.Num());
	for (const FIntPoint& CellCoord : SpawnableCells)
	{
		const FVector2D CellPoint(CellCoord.X, CellCoord.Y);
		const float NormalizedDistance = (CellPoint - GridCenter).Size() / SafeMaxDistance;
		// ExplorationRate=0 → 중앙(낮은 거리) 우선, ExplorationRate=1 → 외곽(높은 거리) 우선
		const float DirectionScore = FMath::Lerp(NormalizedDistance, 1.f - NormalizedDistance, ExplorationRate);
		CellScores.Add(CellCoord, DirectionScore + RandomStream.FRandRange(-Jitter, Jitter));
	}

	SpawnableCells.Sort(
		[&](const FIntPoint& A, const FIntPoint& B)
		{
			return CellScores.FindRef(A) < CellScores.FindRef(B);
		});
}

FVector URoomMonsterSpawnerComponent::GetCellLocalCenter(
	const FRoomInteriorLayout& InteriorLayout,
	const FIntPoint& CellCoord) const
{
	const float GridWorldSizeX = InteriorLayout.GridWidth * InteriorLayout.CellSize;
	const float GridWorldSizeY = InteriorLayout.GridHeight * InteriorLayout.CellSize;
	const FVector GridMin(-GridWorldSizeX * 0.5f, -GridWorldSizeY * 0.5f, 0.f);

	return FVector(
		GridMin.X + (CellCoord.X * InteriorLayout.CellSize) + (InteriorLayout.CellSize * 0.5f),
		GridMin.Y + (CellCoord.Y * InteriorLayout.CellSize) + (InteriorLayout.CellSize * 0.5f),
		0.f);
}

FVector URoomMonsterSpawnerComponent::GetFormationOffset(
	int32 MonsterIndexInCell,
	int32 MonsterCountInCell,
	float CellSize) const
{
	if (MonsterCountInCell <= 1)
	{
		return FVector::ZeroVector;
	}

	const float Radius = FMath::Clamp(CellSize * 0.22f, 35.f, 90.f);
	const float AngleStep = 360.f / MonsterCountInCell;
	const float AngleDegrees = AngleStep * MonsterIndexInCell;

	return FVector(
		FMath::Cos(FMath::DegreesToRadians(AngleDegrees)) * Radius,
		FMath::Sin(FMath::DegreesToRadians(AngleDegrees)) * Radius,
		0.f);
}

bool URoomMonsterSpawnerComponent::TryBuildSpawnLocation(
	const FRoomMonsterSpawnPick& SpawnPick,
	const FRoomInteriorLayout& InteriorLayout,
	const FIntPoint& CellCoord,
	int32 MonsterIndexInCell,
	int32 MonsterCountInCell,
	const FTransform& RoomTransform,
	FRandomStream& RandomStream,
	FVector& OutWorldLocation) const
{
	if (!SpawnPick.MonsterClass)
	{
		return false;
	}

	const float ZOffset = GetSpawnZOffset(SpawnPick);
	const int32 RetryCount = FMath::Max(1, SpawnLocationMaxRetries);
	for (int32 RetryIndex = 0; RetryIndex < RetryCount; ++RetryIndex)
	{
		FVector LocalLocation = GetCellLocalCenter(InteriorLayout, CellCoord);
		LocalLocation += GetFormationOffset(MonsterIndexInCell, MonsterCountInCell, InteriorLayout.CellSize);
		LocalLocation.X += RandomStream.FRandRange(-SpawnJitter, SpawnJitter);
		LocalLocation.Y += RandomStream.FRandRange(-SpawnJitter, SpawnJitter);
		LocalLocation.Z += ZOffset;

		const FVector WorldLocation = RoomTransform.TransformPosition(LocalLocation);
		if (IsSpawnLocationFree(SpawnPick, WorldLocation))
		{
			OutWorldLocation = WorldLocation;
			return true;
		}
	}

	return false;
}

bool URoomMonsterSpawnerComponent::IsSpawnLocationFree(const FRoomMonsterSpawnPick& SpawnPick, const FVector& WorldLocation) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	// 데이터 기반 몬스터는 공용 클래스의 캡슐이 아니라 데이터의 캡슐 크기로 검사
	float BaseRadius = 0.f;
	float BaseHalfHeight = 0.f;
	if (SpawnPick.MonsterData)
	{
		BaseRadius = SpawnPick.MonsterData->CapsuleRadius;
		BaseHalfHeight = SpawnPick.MonsterData->CapsuleHalfHeight;
	}
	else
	{
		const ACharacter* MonsterDefault = SpawnPick.MonsterClass ? SpawnPick.MonsterClass->GetDefaultObject<ACharacter>() : nullptr;
		const UCapsuleComponent* CapsuleComponent = MonsterDefault ? MonsterDefault->GetCapsuleComponent() : nullptr;
		if (!CapsuleComponent)
		{
			return false;
		}
		BaseRadius = CapsuleComponent->GetScaledCapsuleRadius();
		BaseHalfHeight = CapsuleComponent->GetScaledCapsuleHalfHeight();
	}

	const float CapsuleRadius = FMath::Max(1.f, BaseRadius + SpawnCollisionPadding);
	const float CapsuleHalfHeight = FMath::Max(CapsuleRadius, BaseHalfHeight + SpawnCollisionPadding);
	const FCollisionShape SpawnShape = FCollisionShape::MakeCapsule(CapsuleRadius, CapsuleHalfHeight);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(RoomMonsterSpawnOverlap), false, GetOwner());
	QueryParams.bFindInitialOverlaps = true;

	return !World->OverlapBlockingTestByChannel(
		WorldLocation,
		FQuat::Identity,
		ECC_Pawn,
		SpawnShape,
		QueryParams);
}

FRandomStream URoomMonsterSpawnerComponent::MakeRoomRandomStream(
	const FRoomData& RoomData,
	int32 MapSeed,
	int32 RandomSalt) const
{
	int32 Seed = MapSeed;
	Seed = HashCombineFast(Seed, GetTypeHash(RoomData.GridPos));
	Seed = HashCombineFast(Seed, 0x5C2F913B);
	Seed = HashCombineFast(Seed, RandomSalt);
	return FRandomStream(Seed);
}
