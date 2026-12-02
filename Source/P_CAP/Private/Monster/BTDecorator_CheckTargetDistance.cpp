// Fill out your copyright notice in the Description page of Project Settings.

#include "Monster/BTDecorator_CheckTargetDistance.h"

#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"

UBTDecorator_CheckTargetDistance::UBTDecorator_CheckTargetDistance()
{
	NodeName = TEXT("Check Target Distance");
}

bool UBTDecorator_CheckTargetDistance::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
	const AAIController* AIController = OwnerComp.GetAIOwner();
	const APawn* Pawn = AIController ? AIController->GetPawn() : nullptr;
	const UBlackboardComponent* BlackboardComponent = OwnerComp.GetBlackboardComponent();
	const AActor* TargetActor = BlackboardComponent
		? Cast<AActor>(BlackboardComponent->GetValueAsObject(TargetBlackboardKeyName))
		: nullptr;

	if (!Pawn || !IsValid(TargetActor))
	{
		return false;
	}

	const float Distance2D = FVector::Dist2D(Pawn->GetActorLocation(), TargetActor->GetActorLocation());
	const float EffectiveDistance = UCAP_MonsterDataAsset::ResolveDistanceForActor(Pawn, DistanceSource, Distance);
	const float EffectiveMinDistance = UCAP_MonsterDataAsset::ResolveDistanceForActor(Pawn, MinDistanceSource, MinDistance);
	const float EffectiveMaxDistance = UCAP_MonsterDataAsset::ResolveDistanceForActor(Pawn, MaxDistanceSource, MaxDistance);
	switch (CheckMode)
	{
	case ETargetDistanceCheckMode::LessOrEqual:
		return Distance2D <= EffectiveDistance;

	case ETargetDistanceCheckMode::GreaterOrEqual:
		return Distance2D >= EffectiveDistance;

	case ETargetDistanceCheckMode::Between:
		return Distance2D >= EffectiveMinDistance && Distance2D <= EffectiveMaxDistance;

	default:
		return false;
	}
}
