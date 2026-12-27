#pragma once

#include "CoreMinimal.h"
#include "TypeceptorTypes.h"

class TYPECEPTOR_API FTypeceptorWordLibrary
{
public:
	/** Reloads Content/WordLists/WordList_Grade3.csv from disk so user edits apply immediately without recompiling! */
	static void ReloadExternalWordList();

	/** Returns absolute file path to the editable CSV word bank. */
	static FString GetEditableWordListFilePath();

	/** Picks a screen-unique vocabulary entry (natural lowercase + Chinese meaning) scaled smoothly by wave difficulty. */
	static FTypeceptorWordEntry PickUniqueWordEntry(ETypeceptorEnemyKind Kind, int32 WaveNumber, const TSet<FString>& ActiveLowerWords);

	/** Returns the full catalog of 12 kid-friendly Chinese Roguelite avionics upgrades. */
	static const TArray<FTypeceptorUpgradeDef>& GetAllUpgrades();

	/** Checks whether a word is reserved by tactical commands or UI prompts (case-insensitive). */
	static bool IsReservedCodeword(const FString& InWord);
};
