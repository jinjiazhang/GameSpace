#pragma once

#include "CoreMinimal.h"
#include "TypeceptorTypes.h"

class TYPECEPTOR_API FTypeceptorWordLibrary
{
public:
	/** Picks an uppercase pure-alpha (A-Z) word not present in ActiveWords or reserved tactical commands. */
	static FString PickUniqueWord(ETypeceptorEnemyKind Kind, int32 WaveNumber, const TSet<FString>& ActiveWords, bool bTrimOneLetter = false);

	/** Returns the full catalog of 12 Roguelite avionics upgrades across the 4 build archetypes. */
	static const TArray<FTypeceptorUpgradeDef>& GetAllUpgrades();

	/** Checks whether a word is reserved by tactical commands or UI prompts. */
	static bool IsReservedCodeword(const FString& UpperWord);
};
