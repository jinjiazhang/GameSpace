#pragma once

#include "CoreMinimal.h"

/**
 * Offline English Word Pronunciation Engine (Windows SAPI / macOS & iOS AVSpeechSynthesizer en-US TTS).
 * Automatically pronounces ANY English word added to Content/WordLists/WordList_Grade3.csv!
 */
class TYPECEPTOR_API FTypeceptorSpeechEngine
{
public:
	static void Initialize();
	static void Shutdown();

	/** Speaks an English word asynchronously in clear, slightly slower elementary-school American English. */
	static void SpeakEnglishWord(const UObject* WorldContext, const FString& Word);
};
