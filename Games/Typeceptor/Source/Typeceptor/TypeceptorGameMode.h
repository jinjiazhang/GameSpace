#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TypeceptorTypes.h"
#include "TypeceptorGameMode.generated.h"

class ATypeceptorJetPawn;
class ATypeceptorEnemy;
class ADirectionalLight;
class USoundWave;

UCLASS()
class TYPECEPTOR_API ATypeceptorGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATypeceptorGameMode();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// --- Pure-Keyboard Fire Control Input API ---
	void OnAlphaKeyPressed(TCHAR UpperLetter);
	void OnBackspacePressed();
	void OnClearBufferPressed();
	void OnSpaceLaunchPressed();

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

private:
	void EnsureSkyEnvironment();
	void UpdateDynamicSkyLighting(float DeltaSeconds);
	void StartNextWave();
	void EnterUpgradePhase();
	void ApplyChosenUpgrade(const FTypeceptorUpgradeDef& Chosen);
	void RestartSortie();

	ATypeceptorEnemy* SpawnEnemyUnit(
		ETypeceptorEnemyKind Kind,
		const FVector& FormationOffset,
		ATypeceptorEnemy* ParentBoss = nullptr,
		FName AttachSocket = NAME_None);

	TSet<FString> GatherActiveWords() const;
	ATypeceptorEnemy* FindExactLockedEnemy() const;
	void FireMissileAtEnemy(ATypeceptorEnemy* TargetEnemy, bool bFreeBonusMissile = false);
	bool TryExecuteTacticalSkill(const FString& UpperCmd);
	void PlayUiSound(const TCHAR* SoundAssetPath, float Volume = 0.85f, float Pitch = 1.0f);
	void ShowBanner(const FString& Text, const FLinearColor& Color, float Duration = 1.8f);

	UPROPERTY()
	TWeakObjectPtr<ATypeceptorJetPawn> PlayerJet;

	UPROPERTY()
	TWeakObjectPtr<ADirectionalLight> SunLightActor;

	UPROPERTY()
	TArray<TObjectPtr<ATypeceptorEnemy>> ActiveEnemies;

	ETypeceptorGamePhase GamePhase = ETypeceptorGamePhase::Combat;
	FString InputBuffer;
	bool bHadExactLockLastKey = false;

	int32 CurrentWave = 0;
	float PlayerHull = 100.0f;
	float MaxPlayerHull = 100.0f;
	float TacticalEnergy = 40.0f; // Start with enough energy to test FLARE right away!
	int32 ComboCount = 0;
	int32 MaxComboCount = 0;
	int32 ConsecutiveCleanKeystrokes = 0;
	int32 ConsecutiveCleanLaunches = 0;
	int32 RemainingComboGuards = 0;
	TCHAR LastLockedInitial = 0;

	int32 TotalKills = 0;
	int32 Score = 0;
	float CombatElapsedSeconds = 0.0f;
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

	// Pending staggered SALVO micro-missiles
	TArray<TWeakObjectPtr<ATypeceptorEnemy>> PendingSalvoTargets;
	float SalvoTickAccum = 0.0f;

	TMap<ETypeceptorUpgradeId, int32> InstalledUpgrades;
	TArray<FTypeceptorUpgradeDef> OfferedUpgrades;
	TMap<TCHAR, FTypeceptorKeyStat> KeyStats;
};
