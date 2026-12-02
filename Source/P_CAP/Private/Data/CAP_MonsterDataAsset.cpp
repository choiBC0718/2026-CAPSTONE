// Fill out your copyright notice in the Description page of Project Settings.

#include "Data/CAP_MonsterDataAsset.h"

#include "Abilities/GameplayAbility.h"
#include "Animation/AnimMontage.h"
#include "Character/AI/CAP_EnemyCharacter.h"
#include "Engine/SkeletalMesh.h"
#include "Monster/GA_MonsterRangedAttack.h"

#if WITH_EDITOR
#include "Animation/AnimBlueprintGeneratedClass.h"
#include "Animation/AN_HitBox.h"
#include "Animation/ANS_MeleeHitCheck.h"
#include "Animation/AN_SpawnProjectile.h"
#include "BehaviorTree/BehaviorTree.h"
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "CAP_MonsterDataAsset"

TSubclassOf<UGameplayAbility> UCAP_MonsterDataAsset::ResolveAttackAbilityClass() const
{
	if (AttackAbilityClass)
	{
		return AttackAbilityClass;
	}

	return Archetype == ECAPMonsterArchetype::Ranged
		? TSubclassOf<UGameplayAbility>(UGA_MonsterRangedAttack::StaticClass())
		: TSubclassOf<UGameplayAbility>(UGA_MonsterBasicAttack::StaticClass());
}

FBaseStatRow UCAP_MonsterDataAsset::ResolveBaseStats() const
{
	if (!StatRowOverride.IsNull())
	{
		if (const FBaseStatRow* Row = StatRowOverride.GetRow<FBaseStatRow>(TEXT("UCAP_MonsterDataAsset::ResolveBaseStats")))
		{
			return *Row;
		}

		UE_LOG(LogTemp, Warning, TEXT("[MonsterData] %s: StatRowOverride '%s' not found. Using inline BaseStats."),
			*GetName(), *StatRowOverride.RowName.ToString());
	}

	return BaseStats;
}

float UCAP_MonsterDataAsset::ResolveDistance(ECAPMonsterDataDistance Source, float NodeValue) const
{
	switch (Source)
	{
	case ECAPMonsterDataDistance::AttackRange:			return AttackRange;
	case ECAPMonsterDataDistance::PreferredMinDistance:	return PreferredMinDistance;
	case ECAPMonsterDataDistance::PreferredMaxDistance:	return PreferredMaxDistance;
	default:											return NodeValue;
	}
}

const UCAP_MonsterDataAsset* UCAP_MonsterDataAsset::FindForActor(const AActor* Actor)
{
	const ACAP_EnemyCharacter* Enemy = Cast<ACAP_EnemyCharacter>(Actor);
	return Enemy ? Enemy->GetMonsterData() : nullptr;
}

const UCAP_MonsterDataAsset* UCAP_MonsterDataAsset::FindForAbility(const UGameplayAbility* Ability)
{
	if (!Ability)
	{
		return nullptr;
	}

	if (const UCAP_MonsterDataAsset* FromSpec = Cast<UCAP_MonsterDataAsset>(Ability->GetCurrentSourceObject()))
	{
		return FromSpec;
	}

	return FindForActor(Ability->GetAvatarActorFromActorInfo());
}

float UCAP_MonsterDataAsset::ResolveDistanceForActor(const AActor* Actor, ECAPMonsterDataDistance Source, float NodeValue)
{
	if (Source == ECAPMonsterDataDistance::NodeValue)
	{
		return NodeValue;
	}

	const UCAP_MonsterDataAsset* Data = FindForActor(Actor);
	return Data ? Data->ResolveDistance(Source, NodeValue) : NodeValue;
}

#if WITH_EDITOR
namespace
{
	bool MontageHasNotifyOfClass(const UAnimMontage* Montage, std::initializer_list<UClass*> NotifyClasses)
	{
		if (!Montage)
		{
			return false;
		}

		for (const FAnimNotifyEvent& Event : Montage->Notifies)
		{
			const UObject* NotifyObject = Event.Notify
				? static_cast<const UObject*>(Event.Notify.Get())
				: static_cast<const UObject*>(Event.NotifyStateClass.Get());
			if (!NotifyObject)
			{
				continue;
			}

			for (UClass* NotifyClass : NotifyClasses)
			{
				if (NotifyObject->IsA(NotifyClass))
				{
					return true;
				}
			}
		}
		return false;
	}
}

EDataValidationResult UCAP_MonsterDataAsset::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	auto AddError = [&Context, &Result](const FText& Message)
	{
		Context.AddError(Message);
		Result = EDataValidationResult::Invalid;
	};

	if (!SkeletalMesh)			AddError(LOCTEXT("NoMesh", "스켈레탈 메시가 비어 있습니다."));
	if (!AnimClass)				AddError(LOCTEXT("NoAnim", "애님 블루프린트가 비어 있습니다."));
	if (!BehaviorTree)			AddError(LOCTEXT("NoBT", "행동 트리가 비어 있습니다."));
	if (AttackEntries.IsEmpty())	AddError(LOCTEXT("NoAttack", "공격 목록이 비어 있습니다."));

	const FBaseStatRow Stats = ResolveBaseStats();
	if (Stats.BaseMaxHealth <= 0.f)	AddError(LOCTEXT("NoHealth", "최대 체력(BaseMaxHealth)이 0입니다."));
	if (Stats.BaseMoveSpeed <= 0.f)	AddError(LOCTEXT("NoSpeed", "이동 속도(BaseMoveSpeed)가 0입니다."));

	const bool bRanged = Archetype == ECAPMonsterArchetype::Ranged;
	if (bRanged && !Projectile.ProjectileClass)
	{
		AddError(LOCTEXT("NoProjectile", "원거리 몬스터인데 투사체 클래스가 비어 있습니다."));
	}
	if (bRanged && Projectile.ProjectileType != EProjectileType::Straight && Projectile.ProjectileType != EProjectileType::Homing && Projectile.ExplosionRadius <= 0.f)
	{
		Context.AddWarning(LOCTEXT("NoExplosionRadius", "Arc/Falling 투사체인데 폭발 반경이 0이라 피해가 들어가지 않습니다."));
	}

	const USkeleton* MeshSkeleton = SkeletalMesh ? SkeletalMesh->GetSkeleton() : nullptr;
	if (MeshSkeleton)
	{
		if (const UAnimBlueprintGeneratedClass* AnimBPClass = Cast<UAnimBlueprintGeneratedClass>(AnimClass.Get()))
		{
			if (AnimBPClass->TargetSkeleton && AnimBPClass->TargetSkeleton != MeshSkeleton)
			{
				Context.AddWarning(FText::Format(LOCTEXT("AnimSkeleton", "애님 블루프린트의 스켈레톤({0})이 메시 스켈레톤({1})과 다릅니다."),
					FText::FromString(AnimBPClass->TargetSkeleton->GetName()), FText::FromString(MeshSkeleton->GetName())));
			}
		}

		auto CheckMontageSkeleton = [&Context, MeshSkeleton](const UAnimMontage* Montage, const FText& Label)
		{
			if (Montage && Montage->GetSkeleton() && Montage->GetSkeleton() != MeshSkeleton)
			{
				Context.AddWarning(FText::Format(LOCTEXT("MontageSkeleton", "{0} '{1}'의 스켈레톤이 메시 스켈레톤과 다릅니다. 재생되지 않을 수 있습니다."),
					Label, FText::FromString(Montage->GetName())));
			}
		};

		CheckMontageSkeleton(DeathMontage, LOCTEXT("DeathLabel", "사망 몽타주"));
		for (const FMonsterBasicAttackEntry& Entry : AttackEntries)
		{
			CheckMontageSkeleton(Entry.Montage, LOCTEXT("AttackLabel", "공격 몽타주"));
		}
	}

	for (const FMonsterBasicAttackEntry& Entry : AttackEntries)
	{
		if (!Entry.Montage)
		{
			AddError(LOCTEXT("EmptyAttackMontage", "공격 목록에 몽타주가 비어 있는 항목이 있습니다."));
			continue;
		}

		const bool bHasNotify = bRanged
			? MontageHasNotifyOfClass(Entry.Montage, { UAN_SpawnProjectile::StaticClass() })
			: MontageHasNotifyOfClass(Entry.Montage, { UAN_HitBox::StaticClass(), UANS_MeleeHitCheck::StaticClass() });
		if (!bHasNotify)
		{
			Context.AddWarning(FText::Format(
				bRanged
					? LOCTEXT("NoProjectileNotify", "공격 몽타주 '{0}'에 AN_SpawnProjectile 노티파이가 없어 투사체가 발사되지 않습니다.")
					: LOCTEXT("NoHitNotify", "공격 몽타주 '{0}'에 AN_HitBox / ANS_MeleeHitCheck 노티파이가 없어 피해가 들어가지 않습니다."),
				FText::FromString(Entry.Montage->GetName())));
		}
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
