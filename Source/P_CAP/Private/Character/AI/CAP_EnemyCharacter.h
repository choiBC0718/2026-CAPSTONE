// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Character/CAP_Character.h"
#include "Data/CAP_MonsterRewardDataAsset.h"
#include "CAP_EnemyCharacter.generated.h"

/**
 * 
 */
UCLASS()
class ACAP_EnemyCharacter : public ACAP_Character
{
	GENERATED_BODY()

public:
	ACAP_EnemyCharacter();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	const class UCAP_MonsterDataAsset* GetMonsterData() const;

	/** 스폰 직후(FinishSpawning 전)에만 호출하세요. BeginPlay 이후에는 무시됩니다. */
	void SetMonsterData(class UCAP_MonsterDataAsset* InMonsterData);

	UFUNCTION(BlueprintCallable, Category="Enemy|AI")
	void SetEnemyAIEnabled(bool bEnabled, AActor* TargetActor = nullptr);

	UFUNCTION(BlueprintPure, Category="Enemy|AI")
	bool IsEnemyAIEnabled() const { return bEnemyAIEnabled; }

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Enemy|Room")
	void OnRoomActivated(AActor* TargetActor);
	virtual void OnRoomActivated_Implementation(AActor* TargetActor);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Enemy|Room")
	void OnRoomDeactivated();
	virtual void OnRoomDeactivated_Implementation();

	virtual void UpdateStackUI(const FGameplayTag& BehaviorTag, int32 CurrentStack, int32 MaxStack) override;
protected:
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnDead() override;
	virtual void OnDeathMontageFinished() override;

	/** 몬스터 정의 데이터. 지정되면 메시·캡슐·애님·스탯·공격·BT·보상 그룹을 이 데이터로 덮어씁니다. 비어 있으면 기존 블루프린트 설정을 그대로 씁니다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Enemy|Data", meta=(ExposeOnSpawn="true"))
	TObjectPtr<class UCAP_MonsterDataAsset> MonsterData;

	/** 이 거리 이내에서 처치하면 근접 킬로 집계합니다 (PlayerBehaviorLearner가 있는 맵 전용). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Analytics", meta=(ClampMin="0.0"))
	float MeleeKillDistanceThreshold = 300.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Enemy|UI")
	TObjectPtr<class UWidgetComponent> HealthBarWidgetComponent;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|UI")
	TSubclassOf<class UCAP_OverheadStatsGauge> HealthBarWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Reward")
	TSubclassOf<class ACAP_CoinRewardVFXActor> CoinRewardVFXActorClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Reward")
	TObjectPtr<class UNiagaraSystem> CoinRewardVFX;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Reward", meta=(ClampMin="0"))
	int32 CoinRewardAmount = 5;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Reward", meta=(ClampMin="0.0"))
	float CoinRewardAbsorbDelay = 0.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Reward", meta=(ClampMin="0.0"))
	float CoinRewardKillRadius = 8.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Reward", meta=(ClampMin="0.0"))
	float CoinRewardAbsorbSpeed = 1000.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Reward", meta=(ClampMin="0.0"))
	float CoinRewardFindRadius = 5000.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Reward")
	FVector CoinRewardSpawnOffset = FVector(0.f, 0.f, 45.f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Reward|Currency")
	ECAPMonsterRewardGroup RewardGroup = ECAPMonsterRewardGroup::Normal;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Death Dissolve")
	TObjectPtr<class UMaterialInterface> DeathDissolveMaterial;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Death Dissolve")
	FName DeathDissolveParameterName = TEXT("DissolveAmount");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Death Dissolve", meta=(ClampMin="0.0"))
	float DeathDissolveDuration = 0.8f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Death Dissolve")
	float DeathDissolveStartValue = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Enemy|Death Dissolve")
	float DeathDissolveEndValue = 1.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Enemy|AI")
	bool bEnemyAIEnabled = false;

private:
	void ApplyMonsterDataVisuals();
	void InitializeHealthBarWidget();
	void SpawnCoinRewardVFX();
	void GiveDeathCurrencyReward();
	void StartDeathDissolve();
	void FinishDeathDissolve();

	UPROPERTY()
	TObjectPtr<AActor> CurrentTargetActor;

	bool bDeathCurrencyRewardGranted = false;

	UPROPERTY()
	TArray<TObjectPtr<class UMaterialInstanceDynamic>> DeathDissolveDynamicMaterials;

	bool bPlayingDeathDissolve = false;
	float DeathDissolveElapsedTime = 0.f;
};
