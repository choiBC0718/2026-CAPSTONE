// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/AI/CAP_AIController.h"

#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Data/CAP_MonsterDataAsset.h"

ACAP_AIController::ACAP_AIController()
{
}

void ACAP_AIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// 폰의 몬스터 데이터에 BT가 있으면 그걸 쓰고, 없으면 이 컨트롤러(AIC_* 블루프린트)에 지정된 BT를 씁니다.
	StartBehaviorTreeForPawn(InPawn);
	SetAIEnabled(false);
}

void ACAP_AIController::BeginPlay()
{
	Super::BeginPlay();

	// 빙의 전에 BeginPlay가 먼저 오는 경우(스폰 직후)는 OnPossess에서 시작합니다.
	if (!bBehaviorTreeStarted && GetPawn())
	{
		StartBehaviorTreeForPawn(GetPawn());
	}
	ApplyBlackboardValues();
}

void ACAP_AIController::StartBehaviorTreeForPawn(const APawn* InPawn)
{
	UBehaviorTree* TreeToRun = BehaviorTree;
	if (const UCAP_MonsterDataAsset* MonsterData = UCAP_MonsterDataAsset::FindForActor(InPawn))
	{
		if (MonsterData->BehaviorTree)
		{
			TreeToRun = MonsterData->BehaviorTree;
		}
	}

	if (!TreeToRun)
	{
		UE_LOG(LogTemp, Warning, TEXT("[AIController] %s: no BehaviorTree for pawn %s."), *GetName(), *GetNameSafe(InPawn));
		return;
	}

	bBehaviorTreeStarted = RunBehaviorTree(TreeToRun);
}

void ACAP_AIController::SetAIEnabled(bool bEnabled)
{
	bAIEnabled = bEnabled;

	if (!bEnabled)
	{
		StopMovement();
		CachedTargetActor = nullptr;
	}

	ApplyBlackboardValues();
}

void ACAP_AIController::SetTargetActor(AActor* TargetActor)
{
	SetCurrentTarget(TargetActor);
}

void ACAP_AIController::ApplyBlackboardValues()
{
	if (UBlackboardComponent* BlackboardComponent = GetBlackboardComponent())
	{
		BlackboardComponent->SetValueAsBool(AIEnabledBlackboardKeyName, bAIEnabled);

		if (CachedTargetActor)
		{
			BlackboardComponent->SetValueAsObject(TargetBlackboardKeyName, CachedTargetActor);
		}
		else
		{
			BlackboardComponent->ClearValue(TargetBlackboardKeyName);
		}
	}
}

void ACAP_AIController::SetCurrentTarget(AActor* NewTarget)
{
	CachedTargetActor = NewTarget;
	ApplyBlackboardValues();
}
