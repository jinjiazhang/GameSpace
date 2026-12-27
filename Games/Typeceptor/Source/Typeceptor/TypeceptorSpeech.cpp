#include "TypeceptorSpeech.h"
#include "HAL/PlatformProcess.h"
#include "HAL/Runnable.h"
#include "HAL/RunnableThread.h"
#include "HAL/Event.h"
#include "Misc/ScopeLock.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <sapi.h>
#include "Windows/HideWindowsPlatformTypes.h"
#elif PLATFORM_MAC || PLATFORM_IOS
#include "Apple/PreAppleSystemHeaders.h"
#pragma push_macro("FVector")
#define FVector AppleCarbonFVector
#import <AVFoundation/AVFoundation.h>
#import <dispatch/dispatch.h>
#pragma pop_macro("FVector")
#include "Apple/PostAppleSystemHeaders.h"
#endif

namespace
{
#if PLATFORM_WINDOWS
	using FCoInitializeExFn   = HRESULT(STDAPICALLTYPE*)(LPVOID, DWORD);
	using FCoUninitializeFn   = void(STDAPICALLTYPE*)();
	using FCoCreateInstanceFn = HRESULT(STDAPICALLTYPE*)(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID*);

	/**
	 * Dedicated Background Speech Worker Thread!
	 * Completely isolates Windows SAPI / WASAPI audio-stream flushing off the UE5 Game Thread (0.001ms dispatch!).
	 */
	class FTypeceptorSpeechWorker final : public FRunnable
	{
	public:
		FTypeceptorSpeechWorker()
		{
			WakeEvent = FPlatformProcess::GetSynchEventFromPool(false);
			Thread = FRunnableThread::Create(this, TEXT("TypeceptorSpeechWorker"), 0, TPri_Normal);
		}

		virtual ~FTypeceptorSpeechWorker() override
		{
			Stop();
			if (Thread)
			{
				Thread->WaitForCompletion();
				delete Thread;
				Thread = nullptr;
			}
			if (WakeEvent)
			{
				FPlatformProcess::ReturnSynchEventToPool(WakeEvent);
				WakeEvent = nullptr;
			}
		}

		void EnqueueWord(const FString& InWord)
		{
			{
				FScopeLock Lock(&Mutex);
				PendingWord = InWord;
				bHasPendingWord = true;
			}
			if (WakeEvent)
			{
				WakeEvent->Trigger();
			}
		}

		virtual uint32 Run() override
		{
			void* Ole32 = FPlatformProcess::GetDllHandle(TEXT("ole32.dll"));
			auto CoInitFn   = Ole32 ? reinterpret_cast<FCoInitializeExFn>(FPlatformProcess::GetDllExport(Ole32, TEXT("CoInitializeEx"))) : nullptr;
			auto CoUninitFn = Ole32 ? reinterpret_cast<FCoUninitializeFn>(FPlatformProcess::GetDllExport(Ole32, TEXT("CoUninitialize"))) : nullptr;
			auto CoCreateFn = Ole32 ? reinterpret_cast<FCoCreateInstanceFn>(FPlatformProcess::GetDllExport(Ole32, TEXT("CoCreateInstance"))) : nullptr;

			const bool bComInited = (CoInitFn != nullptr) && SUCCEEDED(CoInitFn(nullptr, 0x2 /* COINIT_APARTMENTTHREADED */));

			ISpVoice* LocalVoice = nullptr;
			if (CoCreateFn)
			{
				if (FAILED(CoCreateFn(__uuidof(SpVoice), nullptr, CLSCTX_ALL, __uuidof(ISpVoice), reinterpret_cast<void**>(&LocalVoice))))
				{
					LocalVoice = nullptr;
				}
			}

			// Pre-warm SAPI voice once silently on background thread so first real word has zero startup delay!
			if (LocalVoice)
			{
				LocalVoice->Speak(TEXT("<voice required=\"Language=409\"><volume level=\"0\">a</volume></voice>"), SPF_ASYNC | SPF_IS_XML, nullptr);
			}

			while (!bStopping)
			{
				if (WakeEvent)
				{
					WakeEvent->Wait(250);
				}
				if (bStopping) break;

				FString NextWord;
				{
					FScopeLock Lock(&Mutex);
					if (bHasPendingWord)
					{
						NextWord = MoveTemp(PendingWord);
						bHasPendingWord = false;
					}
				}

				if (!NextWord.IsEmpty() && LocalVoice)
				{
					const FString XmlText = FString::Printf(
						TEXT("<voice required=\"Language=409\"><rate speed=\"-1\"><volume level=\"100\">%s</volume></rate></voice>"),
						*NextWord);
					HRESULT Hr = LocalVoice->Speak(*XmlText, SPF_ASYNC | SPF_IS_XML | SPF_PURGEBEFORESPEAK, nullptr);
					if (FAILED(Hr))
					{
						// If Bluetooth/USB audio endpoint changed mid-game (AUDCLNT_E_DEVICE_INVALIDATED), recreate ISpVoice on the new default device!
						LocalVoice->Release();
						LocalVoice = nullptr;
						if (CoCreateFn && SUCCEEDED(CoCreateFn(__uuidof(SpVoice), nullptr, CLSCTX_ALL, __uuidof(ISpVoice), reinterpret_cast<void**>(&LocalVoice))) && LocalVoice)
						{
							const FString FallbackXml = FString::Printf(TEXT("<rate speed=\"-1\">%s</rate>"), *NextWord);
							LocalVoice->Speak(*FallbackXml, SPF_ASYNC | SPF_IS_XML | SPF_PURGEBEFORESPEAK, nullptr);
						}
					}
				}
			}

			if (LocalVoice)
			{
				LocalVoice->Speak(nullptr, SPF_PURGEBEFORESPEAK, nullptr);
				LocalVoice->Release();
				LocalVoice = nullptr;
			}
			if (bComInited && CoUninitFn)
			{
				CoUninitFn();
			}
			return 0;
		}

		virtual void Stop() override
		{
			bStopping = true;
			if (WakeEvent)
			{
				WakeEvent->Trigger();
			}
		}

	private:
		FRunnableThread* Thread = nullptr;
		FEvent* WakeEvent = nullptr;
		FCriticalSection Mutex;
		FString PendingWord;
		bool bHasPendingWord = false;
		FThreadSafeBool bStopping = false;
	};

	FTypeceptorSpeechWorker* GSpeechWorker = nullptr;
#elif PLATFORM_MAC || PLATFORM_IOS
	/**
	 * Native Apple Speech Engine (macOS & iOS) using AVFoundation's AVSpeechSynthesizer.
	 * Runs on a dedicated serial GCD queue so the UE5 Game Thread never stalls,
	 * and supports immediate interruption when a new word arrives.
	 */
	class FTypeceptorAppleSpeechWorker final
	{
	public:
		FTypeceptorAppleSpeechWorker()
		{
			SpeechQueue = dispatch_queue_create("com.typeceptor.speech", DISPATCH_QUEUE_SERIAL);
			dispatch_async(SpeechQueue, ^{
				@autoreleasepool
				{
					Synthesizer = [[AVSpeechSynthesizer alloc] init];
#if PLATFORM_IOS
					if (@available(iOS 13.0, *))
					{
						Synthesizer.usesApplicationAudioSession = YES;
					}
#endif
					AVSpeechSynthesisVoice* Voice = [AVSpeechSynthesisVoice voiceWithLanguage:@"en-US"];
					if (Voice != nil)
					{
#if !__has_feature(objc_arc)
						CachedVoice = [Voice retain];
#else
						CachedVoice = Voice;
#endif
					}
				}
			});
		}

		~FTypeceptorAppleSpeechWorker()
		{
			if (SpeechQueue != nil)
			{
				dispatch_sync(SpeechQueue, ^{
					@autoreleasepool
					{
						if (Synthesizer != nil)
						{
							if ([Synthesizer isSpeaking])
							{
								[Synthesizer stopSpeakingAtBoundary:AVSpeechBoundaryImmediate];
							}
#if !__has_feature(objc_arc)
							[Synthesizer release];
#endif
							Synthesizer = nil;
						}
						if (CachedVoice != nil)
						{
#if !__has_feature(objc_arc)
							[CachedVoice release];
#endif
							CachedVoice = nil;
						}
					}
				});
#if !__has_feature(objc_arc)
				dispatch_release(SpeechQueue);
#endif
				SpeechQueue = nil;
			}
		}

		void EnqueueWord(const FString& InWord)
		{
			if (SpeechQueue == nil || InWord.IsEmpty())
			{
				return;
			}

			const FString WordCopy = InWord;
			dispatch_async(SpeechQueue, ^{
				@autoreleasepool
				{
					if (Synthesizer == nil)
					{
						return;
					}

					if ([Synthesizer isSpeaking])
					{
						[Synthesizer stopSpeakingAtBoundary:AVSpeechBoundaryImmediate];
					}

					NSString* NsWord = [NSString stringWithUTF8String:TCHAR_TO_UTF8(*WordCopy)];
					if (NsWord == nil || [NsWord length] == 0)
					{
						return;
					}

					AVSpeechUtterance* Utterance = [AVSpeechUtterance speechUtteranceWithString:NsWord];
					if (CachedVoice != nil)
					{
						Utterance.voice = CachedVoice;
					}
					Utterance.rate = AVSpeechUtteranceDefaultSpeechRate * 0.88f;
					Utterance.pitchMultiplier = 1.0f;
					Utterance.volume = 1.0f;
					[Synthesizer speakUtterance:Utterance];
				}
			});
		}

	private:
		dispatch_queue_t SpeechQueue = nil;
		AVSpeechSynthesizer* Synthesizer = nil;
		AVSpeechSynthesisVoice* CachedVoice = nil;
	};

	FTypeceptorAppleSpeechWorker* GSpeechWorker = nullptr;
#endif
	FString GLastSpokenWord;
	double GLastSpokenTime = 0.0;
}

void FTypeceptorSpeechEngine::Initialize()
{
#if PLATFORM_WINDOWS
	if (!GSpeechWorker)
	{
		GSpeechWorker = new FTypeceptorSpeechWorker();
	}
#elif PLATFORM_MAC || PLATFORM_IOS
	if (!GSpeechWorker)
	{
		GSpeechWorker = new FTypeceptorAppleSpeechWorker();
	}
#endif
}

void FTypeceptorSpeechEngine::Shutdown()
{
#if PLATFORM_WINDOWS || PLATFORM_MAC || PLATFORM_IOS
	if (GSpeechWorker)
	{
		delete GSpeechWorker;
		GSpeechWorker = nullptr;
	}
#endif
}

void FTypeceptorSpeechEngine::SpeakEnglishWord(const UObject* WorldContext, const FString& Word)
{
	if (Word.IsEmpty())
	{
		return;
	}

	const double Now = FPlatformTime::Seconds();
	if (Word.Equals(GLastSpokenWord, ESearchCase::IgnoreCase) && (Now - GLastSpokenTime) < 0.65)
	{
		return;
	}
	GLastSpokenWord = Word;
	GLastSpokenTime = Now;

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

#if PLATFORM_WINDOWS || PLATFORM_MAC || PLATFORM_IOS
	Initialize();
	if (GSpeechWorker)
	{
		GSpeechWorker->EnqueueWord(CleanWord);
	}
#endif
}
