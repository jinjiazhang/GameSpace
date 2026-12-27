#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TypeceptorTypes.h"
#include "TypeceptorGameMode.generated.h"

class ATypeceptorJetPawn;
class ATypeceptorEnemy;
class ATypeceptorSkyScenery;
class ADirectionalLight;

UCLASS()
class TYPECEPTOR_API ATypeceptorGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATypeceptorGameMode();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	// --- Keyboard & Mouse Input API ---
	void OnAlphaKeyPressed(TCHAR InputLetter);
	void OnBackspacePressed();
	void OnClearBufferPressed();
	void OnSpaceLaunchPressed();

	/** Direct mouse-click triggers for HUD buttons, cards & click-to-pronounce word study. */
	bool TriggerSkillById(ETypeceptorSkillId Skill);
	void SelectUpgradeByIndex(int32 CardIndex);
	void TriggerRetrySortie();
	void PronounceEnemyWord(ATypeceptorEnemy* Enemy);

	// --- Combat Callbacks ---
	void SpawnEnemyIncomingMissile(const FVector& SpawnWorldPos);
	void HandleEnemyReachedPlayer(ATypeceptorEnemy* Enemy, float BaseDamage);
	void NotifyEnemyDestroyed(ATypeceptorEnemy* Enemy, const FVector& ImpactPos);
	void AssignNextStageWord(ATypeceptorEnemy* Enemy);

	// --- State Queries for HUD & Actors ---
	ETypeceptorGamePhase GetGamePhase() const { return GamePhase; }
	ATypeceptorJetPawn* GetPlayerJet() const { return PlayerJet.Get(); }
	const FString& GetInputBuffer() const { return InputBuffer; }
	const TArray<TObjectPtr<ATypeceptorEnemy>>& GetActiveEnemies() const { return ActiveEnemies; }
	int32 GetCurrentWave() const { return CurrentWave; }
	int32 GetWaveTotalQuota() const { return WaveTotalQuota; }
	int32 GetWaveClearedCount() const { return WaveClearedCount; }
	FString GetCurrentBiomeName() const;
	float GetPlayerHull() const { return PlayerHull; }
	float GetMaxPlayerHull() const { return MaxPlayerHull; }
	float GetTacticalEnergy() const { return TacticalEnergy; }
	int32 GetComboCount() const { return ComboCount; }
	int32 GetMaxComboCount() const { return MaxComboCount; }
	int32 GetTotalKills() const { return TotalKills; }
	int32 GetScore() const { return Score; }
	float GetLiveWPM() const { return LiveWPM; }
	float GetPeakWPM() const { return PeakWPM; }
	float GetAccuracyPercent() const;
	float GetEnemyTimeScale() const { return (FocusRemainingSeconds > 0.0f) ? 0.28f : 1.0f; }
	float GetFocusRemaining() const { return FocusRemainingSeconds; }
	bool IsEWJammerActive() const;
	const FString& GetStatusBannerText() const { return StatusBannerText; }
	float GetStatusBannerAlpha() const { return FMath::Clamp(StatusBannerTimer / 1.4f, 0.0f, 1.0f); }
	FLinearColor GetStatusBannerColor() const { return StatusBannerColor; }

	int32 GetSkillEnergyCost(ETypeceptorSkillId Skill) const;
	bool CanActivateSkill(ETypeceptorSkillId Skill) const;
	const TArray<FTypeceptorUpgradeDef>& GetOfferedUpgrades() const { return OfferedUpgrades; }
	int32 GetUpgradeRank(ETypeceptorUpgradeId Id) const;
	const TMap<TCHAR, FTypeceptorKeyStat>& GetKeyStats() const { return KeyStats; }

	ETypeceptorLockState EvaluateEnemyLockState(const ATypeceptorEnemy* Enemy) const;
	ATypeceptorEnemy* FindExactLockedEnemy() const;

private:
	void EnsureSkyEnvironment();
	void UpdateDynamicSkyLighting(float DeltaSeconds);
	void StartNextWave();
	void TickWaveReinforcements(float DeltaSeconds);
	void SpawnNextReinforcementAircraft(int32 SlotHint);
	void EnterUpgradePhase();
	void ApplyChosenUpgrade(const FTypeceptorUpgradeDef& Chosen);
	void RestartSortie();

	ATypeceptorEnemy* SpawnEnemyUnit(
		ETypeceptorEnemyKind Kind,
		const FVector& FormationOffset,
		ATypeceptorEnemy* ParentBoss = nullptr,
		FName AttachSocket = NAME_None);

	TSet<FString> GatherActiveLowerWords() const;
	void FireMissileAtEnemy(ATypeceptorEnemy* TargetEnemy, bool bFreeBonusMissile = false);
	bool TryExecuteTacticalSkill(const FString& LowerCmd);
	void PlayUiSound(const TCHAR* SoundAssetPath, float Volume = 0.70f, float Pitch = 1.0f);
	void ShowBanner(const FString& Text, const FLinearColor& Color, float Duration = 2.0f);

	UPROPERTY()
	TWeakObjectPtr<ATypeceptorJetPawn> PlayerJet;

	UPROPERTY()
	TWeakObjectPtr<ADirectionalLight> SunLightActor;

	UPROPERTY()
	TObjectPtr<ATypeceptorSkyScenery> SkyScenery;

	UPROPERTY()
	TArray<TObjectPtr<ATypeceptorEnemy>> ActiveEnemies;

	int32 WaveTotalQuota = 10;
	int32 WaveSpawnedCount = 0;
	int32 WaveClearedCount = 0;
	int32 WaveMaxConcurrent = 3;
	float ReinforceSpawnTimer = 0.0f;
	int32 ReinforceLaneCounter = 0;

	ETypeceptorGamePhase GamePhase = ETypeceptorGamePhase::Combat;
	FString InputBuffer; // Stored in friendly lowercase!
	bool bHadExactLockLastKey = false;

	int32 CurrentWave = 0;
	float PlayerHull = 120.0f;
	float MaxPlayerHull = 120.0f;
	float TacticalEnergy = 40.0f;
	int32 ComboCount = 0;
	int32 MaxComboCount = 0;
	int32 ConsecutiveCleanKeystrokes = 0;
	int32 ConsecutiveCleanLaunches = 0;
	int32 RemainingComboGuards = 0;
	TCHAR LastLockedInitial = 0;

	int32 TotalKills = 0;
	int32 Score = 0;
	float CombatElapsedSeconds = 0.0f;
	float WingmanAssistTimer = 0.0f;
	int32 TotalCorrectChars = 0;
	int32 TotalTypedChars = 0;
	float LiveWPM = 0.0f;
	float PeakWPM = 0.0f;
	double LastKeyTimestamp = 0.0;

	float FocusRemainingSeconds = 0.0f;
	float PendingWaveDelay = -1.0f;
	float StatusBannerTimer = 0.0f;
	FString StatusBannerText;
	FLinearColor StatusBannerColor = FLinearColor::White;

	TArray<TWeakObjectPtr<ATypeceptorEnemy>> PendingSalvoTargets;
	float SalvoTickAccum = 0.0f;

	TMap<ETypeceptorUpgradeId, int32> InstalledUpgrades;
	TArray<FTypeceptorUpgradeDef> OfferedUpgrades;
	TMap<TCHAR, FTypeceptorKeyStat> KeyStats;
};
