// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "Data/CAP_MonsterDataAsset.h"
#include "BTDecorator_CheckTargetDistance.generated.h"

UENUM(BlueprintType)
enum class ETargetDistanceCheckMode : uint8
{
	LessOrEqual,
	GreaterOrEqual,
	Between,
};

UCLASS()
class UBTDecorator_CheckTargetDistance : public UBTDecorator
{
	GENERATED_BODY()

public:
	UBTDecorator_CheckTargetDistance();

protected:
	virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;

private:
	UPROPERTY(EditAnywhere, Category="Blackboard")
	FName TargetBlackboardKeyName = TEXT("Target");

	UPROPERTY(EditAnywhere, Category="Distance")
	ETargetDistanceCheckMode CheckMode = ETargetDistanceCheckMode::LessOrEqual;

	UPROPERTY(EditAnywhere, Category="Distance", meta=(ClampMin="0.0"))
	float Distance = 450.f;

	UPROPERTY(EditAnywhere, Category="Distance", meta=(ClampMin="0.0", EditCondition="CheckMode==ETargetDistanceCheckMode::Between", EditConditionHides))
	float MinDistance = 450.f;

	UPROPERTY(EditAnywhere, Category="Distance", meta=(ClampMin="0.0", EditCondition="CheckMode==ETargetDistanceCheckMode::Between", EditConditionHides))
	float MaxDistance = 900.f;

	/* 몬스터 데이터에셋 거리 사용 (기본값 '노드 값 사용' = 기존 동작). 데이터가 없는 몬스터는 항상 노드 값을 씁니다. */
	UPROPERTY(EditAnywhere, Category="Distance|Monster Data")
	ECAPMonsterDataDistance DistanceSource = ECAPMonsterDataDistance::NodeValue;

	UPROPERTY(EditAnywhere, Category="Distance|Monster Data", meta=(EditCondition="CheckMode==ETargetDistanceCheckMode::Between", EditConditionHides))
	ECAPMonsterDataDistance MinDistanceSource = ECAPMonsterDataDistance::NodeValue;

	UPROPERTY(EditAnywhere, Category="Distance|Monster Data", meta=(EditCondition="CheckMode==ETargetDistanceCheckMode::Between", EditConditionHides))
	ECAPMonsterDataDistance MaxDistanceSource = ECAPMonsterDataDistance::NodeValue;
};
