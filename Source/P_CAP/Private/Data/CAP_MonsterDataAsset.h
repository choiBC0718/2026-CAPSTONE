// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "Data/CAP_MonsterRewardDataAsset.h"
#include "GAS/Actors/CAP_ProjectileBase.h"
#include "GAS/Setting/CAP_GameplayAbilityTypes.h"
#include "Map/RoomTypes.h"
#include "Monster/GA_MonsterBasicAttack.h"
#include "CAP_MonsterDataAsset.generated.h"

class ACAP_EnemyCharacter;
class UAnimInstance;
class UAnimMontage;
class UBehaviorTree;
class UGameplayAbility;
class USkeletalMesh;

UENUM(BlueprintType)
enum class ECAPMonsterArchetype : uint8
{
	Melee	UMETA(DisplayName="근접 (추격)"),
	Ranged	UMETA(DisplayName="원거리 (카이팅)"),
};

/** BT 노드가 거리 값을 어디서 가져올지 정합니다. NodeValue면 노드에 적힌 값을 그대로 씁니다. */
UENUM(BlueprintType)
enum class ECAPMonsterDataDistance : uint8
{
	NodeValue				UMETA(DisplayName="노드 값 사용"),
	AttackRange				UMETA(DisplayName="몬스터 데이터: 공격 사거리"),
	PreferredMinDistance	UMETA(DisplayName="몬스터 데이터: 유지 최소 거리"),
	PreferredMaxDistance	UMETA(DisplayName="몬스터 데이터: 후퇴 목표 거리"),
};

USTRUCT(BlueprintType)
struct FCAPMonsterProjectileSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Projectile", meta=(DisplayName="투사체 클래스"))
	TSubclassOf<ACAP_ProjectileBase> ProjectileClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Projectile", meta=(DisplayName="발사 소켓", ToolTip="AN_SpawnProjectile 노티파이에 소켓이 지정돼 있으면 그쪽이 우선합니다."))
	FName FireSocketName = TEXT("Muzzle");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Projectile", meta=(DisplayName="소켓이 없을 때 발사 위치 오프셋"))
	FVector SpawnOffset = FVector(80.f, 0.f, 60.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Projectile", meta=(DisplayName="투사체 타입", ToolTip="Arc/Falling은 범위 폭발형입니다. ExplosionRadius를 0보다 크게 설정하세요."))
	EProjectileType ProjectileType = EProjectileType::Straight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Projectile", meta=(ClampMin="0.0", DisplayName="속도"))
	float ProjectileSpeed = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Projectile", meta=(ClampMin="0.0", DisplayName="최대 거리"))
	float MaxDistance = 1200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Projectile", meta=(ClampMin="0.0", DisplayName="폭발 반경"))
	float ExplosionRadius = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Projectile", meta=(ClampMin="1", DisplayName="최대 관통 수"))
	int32 MaxHitCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Projectile", meta=(ClampMin="0.0", DisplayName="곡사 장력 (Arc)"))
	float ArcTension = 0.5f;
};

USTRUCT(BlueprintType)
struct FCAPMonsterSpawnSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn", meta=(DisplayName="스폰 풀 자동 등록", ToolTip="체크하면 방 스폰 데이터에셋에 따로 추가하지 않아도 몬스터 풀에 자동으로 들어갑니다."))
	bool bAutoRegister = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn", meta=(DisplayName="등장 방 타입", ToolTip="비워두면 Normal 방에만 등장합니다. 보스방은 보스 규칙이 없으면 Normal 풀을 그대로 씁니다."))
	TArray<ERoomType> AllowedRoomTypes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn", meta=(ClampMin="1", DisplayName="비용"))
	int32 Cost = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn", meta=(ClampMin="1", DisplayName="가중치"))
	int32 Weight = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn", meta=(ClampMin="1", DisplayName="최대 선택 수"))
	int32 MaxCount = 99;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn", meta=(ClampMin="1", DisplayName="셀당 최대 수"))
	int32 MaxMonstersPerCell = 1;

	bool AllowsRoomType(ERoomType RoomType) const
	{
		return AllowedRoomTypes.IsEmpty() ? RoomType == ERoomType::Normal : AllowedRoomTypes.Contains(RoomType);
	}
};

/**
 * 몬스터 한 종류의 정의. 이 에셋 하나로 외형·스탯·공격·AI·보상·스폰 설정을 모두 지정합니다.
 * Content/_Workspace/7_Monster/Data 아래에 만들면 방 스폰 풀에 자동 등록됩니다.
 */
UCLASS(BlueprintType)
class UCAP_MonsterDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/* ---------- Identity ---------- */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1. Identity", meta=(DisplayName="이름"))
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1. Identity", AssetRegistrySearchable, meta=(DisplayName="유형"))
	ECAPMonsterArchetype Archetype = ECAPMonsterArchetype::Melee;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1. Identity", meta=(DisplayName="전용 클래스 (선택)", ToolTip="비워두면 방 스폰 데이터에셋의 공용 몬스터 클래스(BP_MonsterGeneric)를 씁니다. 특수 로직이 필요한 몬스터만 지정하세요."))
	TSubclassOf<ACAP_EnemyCharacter> MonsterClassOverride;

	/* ---------- Visual ---------- */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2. Visual", meta=(DisplayName="스켈레탈 메시"))
	TObjectPtr<USkeletalMesh> SkeletalMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2. Visual", meta=(DisplayName="메시 상대 위치/회전"))
	FTransform MeshRelativeTransform = FTransform(FRotator(0.f, -90.f, 0.f), FVector(0.f, 0.f, -90.f));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2. Visual", meta=(DisplayName="애님 블루프린트"))
	TSubclassOf<UAnimInstance> AnimClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2. Visual", meta=(ClampMin="1.0", DisplayName="캡슐 반지름"))
	float CapsuleRadius = 34.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2. Visual", meta=(ClampMin="1.0", DisplayName="캡슐 절반 높이"))
	float CapsuleHalfHeight = 88.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2. Visual", meta=(DisplayName="체력바 높이"))
	float HealthBarZOffset = 120.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2. Visual", meta=(DisplayName="사망 몽타주"))
	TObjectPtr<UAnimMontage> DeathMontage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2. Visual", meta=(DisplayName="사망 몽타주 종료 시점 보정"))
	float DeathMontageFinishTimeShift = -0.8f;

	/* ---------- Stats ---------- */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3. Stats", meta=(DisplayName="기본 스탯"))
	FBaseStatRow BaseStats;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3. Stats", meta=(RowType="/Script/P_CAP.BaseStatRow", DisplayName="스탯 테이블 행 (선택)", ToolTip="지정하면 위 기본 스탯 대신 DT_BaseStat의 행을 씁니다."))
	FDataTableRowHandle StatRowOverride;

	/* ---------- Combat ---------- */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4. Combat", meta=(DisplayName="공격 어빌리티 (선택)", ToolTip="비워두면 유형에 맞는 기본 C++ 어빌리티(GA_MonsterBasicAttack / GA_MonsterRangedAttack)를 씁니다."))
	TSubclassOf<UGameplayAbility> AttackAbilityClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4. Combat", meta=(DisplayName="공격 목록", ToolTip="몽타주마다 근접은 AN_HitBox/ANS_MeleeHitCheck, 원거리는 AN_SpawnProjectile 노티파이가 있어야 피해가 들어갑니다."))
	TArray<FMonsterBasicAttackEntry> AttackEntries;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4. Combat", meta=(DisplayName="투사체", EditCondition="Archetype==ECAPMonsterArchetype::Ranged", EditConditionHides))
	FCAPMonsterProjectileSettings Projectile;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4. Combat", meta=(ClampMin="0.0", DisplayName="공격 사거리"))
	float AttackRange = 180.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4. Combat", meta=(ClampMin="0.0", DisplayName="공격 쿨다운"))
	float AttackCooldown = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4. Combat", meta=(ClampMin="0.0", DisplayName="유지 최소 거리", ToolTip="원거리 BT에서 이보다 가까우면 후퇴합니다. (BT 노드에서 '몬스터 데이터' 거리 사용 시)"))
	float PreferredMinDistance = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4. Combat", meta=(ClampMin="0.0", DisplayName="후퇴 목표 거리", ToolTip="원거리 BT에서 후퇴할 때 대상과 이 거리까지 벌어지면 멈춥니다. (BT 노드에서 '몬스터 데이터' 거리 사용 시)"))
	float PreferredMaxDistance = 900.f;

	/* ---------- AI / Reward / Spawn ---------- */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5. AI", meta=(DisplayName="행동 트리", ToolTip="근접은 BT_MonsterBase, 원거리는 BT_ArcherMonster를 재사용하면 됩니다."))
	TObjectPtr<UBehaviorTree> BehaviorTree;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6. Reward", meta=(DisplayName="보상 그룹"))
	ECAPMonsterRewardGroup RewardGroup = ECAPMonsterRewardGroup::Normal;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7. Spawn", meta=(DisplayName="스폰 설정"))
	FCAPMonsterSpawnSettings Spawn;

	/** AttackAbilityClass가 비어 있으면 유형별 기본 C++ 어빌리티를 돌려줍니다. */
	TSubclassOf<UGameplayAbility> ResolveAttackAbilityClass() const;

	/** StatRowOverride가 유효하면 그 행, 아니면 인라인 BaseStats. */
	FBaseStatRow ResolveBaseStats() const;

	float ResolveDistance(ECAPMonsterDataDistance Source, float NodeValue) const;

	/** 액터가 데이터 기반 몬스터면 그 데이터를, 아니면 nullptr. */
	static const UCAP_MonsterDataAsset* FindForActor(const AActor* Actor);

	/** 어빌리티 스펙의 SourceObject → 아바타 순으로 몬스터 데이터를 찾습니다. */
	static const UCAP_MonsterDataAsset* FindForAbility(const UGameplayAbility* Ability);

	/** 데이터가 없거나 Source가 NodeValue면 NodeValue를 그대로 돌려줍니다. */
	static float ResolveDistanceForActor(const AActor* Actor, ECAPMonsterDataDistance Source, float NodeValue);

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
