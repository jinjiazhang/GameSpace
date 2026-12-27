#include "TypeceptorWordLibrary.h"
#include "Math/UnrealMathUtility.h"

bool FTypeceptorWordLibrary::IsReservedCodeword(const FString& UpperWord)
{
	static const TSet<FString> Reserved = {
		TEXT("FLARE"), TEXT("FOCUS"), TEXT("REPAIR"), TEXT("SALVO"),
		TEXT("ALPHA"), TEXT("BRAVO"), TEXT("CHARLIE"), TEXT("RETRY")
	};
	return Reserved.Contains(UpperWord);
}

FString FTypeceptorWordLibrary::PickUniqueWord(ETypeceptorEnemyKind Kind, int32 WaveNumber, const TSet<FString>& ActiveWords, bool bTrimOneLetter)
{
	static const TArray<FString> MissileCodes = {
		TEXT("IR"), TEXT("FOX"), TEXT("HIT"), TEXT("AIM"), TEXT("SAM"), TEXT("HOT"),
		TEXT("RED"), TEXT("AIR"), TEXT("JAM"), TEXT("GUN"), TEXT("EMP"), TEXT("ARC"),
		TEXT("HUD"), TEXT("JET"), TEXT("SKY"), TEXT("ACE"), TEXT("WAR"), TEXT("TAG")
	};

	static const TArray<FString> ShortDroneWords = {
		TEXT("WING"), TEXT("LOCK"), TEXT("FIRE"), TEXT("BURN"), TEXT("DASH"), TEXT("ROLL"),
		TEXT("BANK"), TEXT("ZOOM"), TEXT("DIVE"), TEXT("WAVE"), TEXT("APEX"), TEXT("BOLT"),
		TEXT("CORE"), TEXT("DATA"), TEXT("FLUX"), TEXT("HALO"), TEXT("MACH"), TEXT("NODE"),
		TEXT("PING"), TEXT("VOID"), TEXT("ZERO"), TEXT("BEAM"), TEXT("CODE"), TEXT("LOOP"),
		TEXT("MESH"), TEXT("PAWN"), TEXT("TICK"), TEXT("HAWK"), TEXT("GALE"), TEXT("NOVA"),
		TEXT("STAR"), TEXT("WIND"), TEXT("AERO"), TEXT("BYTE"), TEXT("FAST"), TEXT("GLOW")
	};

	static const TArray<FString> MediumFighterWords = {
		TEXT("FALCON"), TEXT("RADAR"), TEXT("VECTOR"), TEXT("MISSILE"), TEXT("STEALTH"),
		TEXT("COCKPIT"), TEXT("TURBINE"), TEXT("CANOPY"), TEXT("SEEKER"), TEXT("AVIONIC"),
		TEXT("SONIC"), TEXT("STRIKE"), TEXT("TARGET"), TEXT("VIPER"), TEXT("RAPTOR"),
		TEXT("EAGLE"), TEXT("THRUST"), TEXT("FLIGHT"), TEXT("SORTIE"), TEXT("PYLON"),
		TEXT("STATIC"), TEXT("STRUCT"), TEXT("VIRTUAL"), TEXT("RENDER"), TEXT("SHADER"),
		TEXT("ACTOR"), TEXT("POINTER"), TEXT("THREAD"), TEXT("MATRIX"), TEXT("ENGINE"),
		TEXT("OBJECT"), TEXT("MODULE"), TEXT("HORNET"), TEXT("MIRAGE"), TEXT("CONDOR"),
		TEXT("VORTEX"), TEXT("PLASMA"), TEXT("ORBIT"), TEXT("ZENITH"), TEXT("METEOR")
	};

	static const TArray<FString> JammerWords = {
		TEXT("CIPHER"), TEXT("JAMMER"), TEXT("SIGNAL"), TEXT("SCRAMBLE"), TEXT("PHANTOM"),
		TEXT("SPECTRUM"), TEXT("ENCRYPT"), TEXT("QUANTUM"), TEXT("DOPPLER"), TEXT("PARADOX"),
		TEXT("ANOMALY"), TEXT("ECLIPSE"), TEXT("DECIBEL"), TEXT("STATIC"), TEXT("FIREWALL"),
		TEXT("PACKET"), TEXT("NOISE"), TEXT("GLITCH")
	};

	static const TArray<FString> HeavyAndBossWords = {
		TEXT("SUPERSONIC"), TEXT("AFTERBURNER"), TEXT("INTERCEPTOR"), TEXT("STRATOSPHERE"),
		TEXT("SHOCKWAVE"), TEXT("OVERDRIVE"), TEXT("TELEMETRY"), TEXT("FIREPOWER"),
		TEXT("BLUEPRINT"), TEXT("INTERFACE"), TEXT("COMPONENT"), TEXT("SUBSYSTEM"),
		TEXT("FRAMEWORK"), TEXT("HYPERDRIVE"), TEXT("VANGUARD"), TEXT("FORTRESS"),
		TEXT("ARSENAL"), TEXT("TITANIUM"), TEXT("AIRSPACE"), TEXT("DOMINION"),
		TEXT("VELOCITY"), TEXT("ALTITUDE"), TEXT("SQUADRON"), TEXT("CROSSHAIR")
	};

	const TArray<FString>* Pool = &MediumFighterWords;
	switch (Kind)
	{
	case ETypeceptorEnemyKind::IncomingMissile:
		Pool = &MissileCodes;
		break;
	case ETypeceptorEnemyKind::SwarmDrone:
		Pool = (WaveNumber >= 6 && FMath::FRand() < 0.25f) ? &MediumFighterWords : &ShortDroneWords;
		break;
	case ETypeceptorEnemyKind::LightInterceptor:
		Pool = (WaveNumber >= 7 && FMath::FRand() < 0.25f) ? &HeavyAndBossWords : &MediumFighterWords;
		break;
	case ETypeceptorEnemyKind::EWJammer:
		Pool = &JammerWords;
		break;
	case ETypeceptorEnemyKind::HeavyGunship:
	case ETypeceptorEnemyKind::ArsenalBoss:
	case ETypeceptorEnemyKind::BossSubPart:
		Pool = &HeavyAndBossWords;
		break;
	}

	// Shuffle scan for an unused, non-reserved word
	const int32 Count = Pool->Num();
	const int32 StartIdx = FMath::RandRange(0, FMath::Max(0, Count - 1));
	for (int32 Offset = 0; Offset < Count; ++Offset)
	{
		FString Candidate = (*Pool)[(StartIdx + Offset) % Count];
		if (bTrimOneLetter && Candidate.Len() >= 5)
		{
			Candidate = Candidate.LeftChop(1);
		}
		if (!IsReservedCodeword(Candidate) && !ActiveWords.Contains(Candidate))
		{
			return Candidate;
		}
	}

	// Fallback: append single pure alpha suffix A..Z to guarantee screen uniqueness
	const FString Base = (*Pool)[StartIdx];
	for (TCHAR Suffix = TEXT('A'); Suffix <= TEXT('Z'); ++Suffix)
	{
		FString Fallback = Base + FString::Chr(Suffix);
		if (!IsReservedCodeword(Fallback) && !ActiveWords.Contains(Fallback))
		{
			return Fallback;
		}
	}
	return TEXT("TARGETX");
}

const TArray<FTypeceptorUpgradeDef>& FTypeceptorWordLibrary::GetAllUpgrades()
{
	static TArray<FTypeceptorUpgradeDef> Catalog;
	if (Catalog.Num() == 0)
	{
		const FLinearColor ColBarrage(0.15f, 0.80f, 1.00f, 1.0f);
		const FLinearColor ColHE(1.00f, 0.35f, 0.12f, 1.0f);
		const FLinearColor ColDefense(1.00f, 0.68f, 0.10f, 1.0f);
		const FLinearColor ColOverdrive(0.75f, 0.32f, 1.00f, 1.0f);

		Catalog.Add({ ETypeceptorUpgradeId::TwinPylonLink, TEXT("TWIN PYLON LINK"), TEXT("BARRAGE"),
			TEXT("7+ letter kills auto-launch a free bonus micro-missile"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_Barrage.T_Icon_Build_Barrage"), ColBarrage });
		Catalog.Add({ ETypeceptorUpgradeId::HiveMicroPod, TEXT("HIVE MICRO-POD"), TEXT("BARRAGE"),
			TEXT("Every 4th streak launch fires +1 extra homing missile"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_Barrage.T_Icon_Build_Barrage"), ColBarrage });
		Catalog.Add({ ETypeceptorUpgradeId::SalvoExpansion, TEXT("SALVO EXPANSION"), TEXT("BARRAGE"),
			TEXT("SALVO fires +4 missiles and costs 15 less energy"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Skill_Salvo.T_Icon_Skill_Salvo"), ColBarrage });

		Catalog.Add({ ETypeceptorUpgradeId::HEFragWarhead, TEXT("HE FRAG WARHEAD"), TEXT("HIGH EXPLOSIVE"),
			TEXT("Blast trims 1 letter off nearby enemies within shockwave"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_HighExplosive.T_Icon_Build_HighExplosive"), ColHE });
		Catalog.Add({ ETypeceptorUpgradeId::InitialResonance, TEXT("INITIAL RESONANCE"), TEXT("HIGH EXPLOSIVE"),
			TEXT("Same-initial consecutive locks stun nearby foes +15 Energy"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_HighExplosive.T_Icon_Build_HighExplosive"), ColHE });
		Catalog.Add({ ETypeceptorUpgradeId::SupersonicBooster, TEXT("SUPERSONIC BOOSTER"), TEXT("HIGH EXPLOSIVE"),
			TEXT("Missile velocity +75% and homing agility +80%"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_HighExplosive.T_Icon_Build_HighExplosive"), ColHE });

		Catalog.Add({ ETypeceptorUpgradeId::LaserCIWS, TEXT("LASER CIWS"), TEXT("CIWS DEFENSE"),
			TEXT("Every 16 clean keystrokes auto-zaps 1 incoming missile"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_CIWSDefense.T_Icon_Build_CIWSDefense"), ColDefense });
		Catalog.Add({ ETypeceptorUpgradeId::ReactiveAegis, TEXT("REACTIVE AEGIS"), TEXT("CIWS DEFENSE"),
			TEXT("+25 Max Hull Shield and restore +25 shield each wave"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Skill_Repair.T_Icon_Skill_Repair"), ColDefense });
		Catalog.Add({ ETypeceptorUpgradeId::FlareSiphon, TEXT("FLARE SIPHON"), TEXT("CIWS DEFENSE"),
			TEXT("Each missile intercepted by FLARE heals +10 Shield"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Skill_Flare.T_Icon_Skill_Flare"), ColDefense });

		Catalog.Add({ ETypeceptorUpgradeId::AfterburnerOverclock, TEXT("AFTERBURNER OVERCLOCK"), TEXT("OVERDRIVE"),
			TEXT("Tactical Skill energy gain +40% on every hit"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_Overdrive.T_Icon_Build_Overdrive"), ColOverdrive });
		Catalog.Add({ ETypeceptorUpgradeId::FCSPreReader, TEXT("FCS PRE-READER"), TEXT("OVERDRIVE"),
			TEXT("35% chance new enemies spawn with 1 fewer letter"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_Overdrive.T_Icon_Build_Overdrive"), ColOverdrive });
		Catalog.Add({ ETypeceptorUpgradeId::FaultStabilizer, TEXT("FAULT STABILIZER"), TEXT("OVERDRIVE"),
			TEXT("+1 Combo Guard per wave when pressing Space on mismatch"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_Overdrive.T_Icon_Build_Overdrive"), ColOverdrive });
	}
	return Catalog;
}
