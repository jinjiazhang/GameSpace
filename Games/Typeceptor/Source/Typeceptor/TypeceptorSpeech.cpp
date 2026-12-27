#include "TypeceptorSpeech.h"
#include "HAL/PlatformProcess.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <sapi.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace
{
#if PLATFORM_WINDOWS
	ISpVoice* GSpVoice = nullptr;
	bool bGVoiceInitialized = false;
	using FCoCreateInstanceFn = HRESULT(STDAPICALLTYPE*)(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID*);
#endif
	FString LastSpokenWord;
	double LastSpokenTime = 0.0;
}

void FTypeceptorSpeechEngine::Initialize()
{
#if PLATFORM_WINDOWS
	if (!bGVoiceInitialized)
	{
		bGVoiceInitialized = true;
		if (void* Ole32Handle = FPlatformProcess::GetDllHandle(TEXT("ole32.dll")))
		{
			if (auto CoCreateFn = reinterpret_cast<FCoCreateInstanceFn>(FPlatformProcess::GetDllExport(Ole32Handle, TEXT("CoCreateInstance"))))
			{
				HRESULT Hr = CoCreateFn(__uuidof(SpVoice), nullptr, CLSCTX_ALL, __uuidof(ISpVoice), reinterpret_cast<void**>(&GSpVoice));
				if (FAILED(Hr))
				{
					GSpVoice = nullptr;
				}
			}
		}
	}
#endif
}

void FTypeceptorSpeechEngine::Shutdown()
{
#if PLATFORM_WINDOWS
	if (GSpVoice)
	{
		GSpVoice->Speak(nullptr, SPF_PURGEBEFORESPEAK, nullptr);
		GSpVoice->Release();
		GSpVoice = nullptr;
	}
	bGVoiceInitialized = false;
#endif
}

void FTypeceptorSpeechEngine::SpeakEnglishWord(const UObject* WorldContext, const FString& Word)
{
	if (Word.IsEmpty())
	{
		return;
	}

	const double Now = FPlatformTime::Seconds();
	if (Word.Equals(LastSpokenWord, ESearchCase::IgnoreCase) && (Now - LastSpokenTime) < 0.35)
	{
		return;
	}
	LastSpokenWord = Word;
	LastSpokenTime = Now;

	FString CleanWord;
	for (TCHAR Ch : Word)
	{
		if (FChar::IsAlpha(Ch) || Ch == TEXT(' ') || Ch == TEXT('-'))
		{
			CleanWord.AppendChar(Ch);
		}
	}
	if (CleanWord.IsEmpty())
	{
		return;
	}

#if PLATFORM_WINDOWS
	Initialize();
	if (GSpVoice)
	{
		const FString XmlText = FString::Printf(
			TEXT("<voice required=\"Language=409\"><rate speed=\"-2\"><volume level=\"100\">%s</volume></rate></voice>"),
			*CleanWord);
		HRESULT Hr = GSpVoice->Speak(*XmlText, SPF_ASYNC | SPF_IS_XML | SPF_PURGEBEFORESPEAK, nullptr);
		if (SUCCEEDED(Hr))
		{
			return;
		}
		const FString FallbackXml = FString::Printf(TEXT("<rate speed=\"-2\">%s</rate>"), *CleanWord);
		GSpVoice->Speak(*FallbackXml, SPF_ASYNC | SPF_IS_XML | SPF_PURGEBEFORESPEAK, nullptr);
	}
#endif
}
