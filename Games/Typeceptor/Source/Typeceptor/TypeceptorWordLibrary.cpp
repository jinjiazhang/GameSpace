#include "TypeceptorWordLibrary.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformFileManager.h"
#include "Math/UnrealMathUtility.h"

namespace
{
	TArray<FTypeceptorWordEntry> GTier1Words;
	TArray<FTypeceptorWordEntry> GTier2Words;
	TArray<FTypeceptorWordEntry> GTier3Words;
	TArray<FString> GRecentLowerWords;
	bool bGLoadedOnce = false;

	FString ExtractPureAlphaPreservingCase(const FString& Raw)
	{
		FString Out;
		for (TCHAR Ch : Raw.TrimStartAndEnd())
		{
			if (Ch >= TEXT('a') && Ch <= TEXT('z'))
			{
				Out.AppendChar(Ch);
			}
			else if (Ch >= TEXT('A') && Ch <= TEXT('Z'))
			{
				Out.AppendChar(Ch);
			}
		}
		return Out;
	}

	void PopulateBuiltInGrade3Fallback()
	{
		GTier1Words = {
			{ TEXT("cat"),  TEXT("小猫"), 1 }, { TEXT("dog"),  TEXT("小狗"), 1 }, { TEXT("pig"),  TEXT("小猪"), 1 },
			{ TEXT("bag"),  TEXT("书包"), 1 }, { TEXT("pen"),  TEXT("钢笔"), 1 }, { TEXT("book"), TEXT("书本"), 1 },
			{ TEXT("red"),  TEXT("红色"), 1 }, { TEXT("blue"), TEXT("蓝色"), 1 }, { TEXT("egg"),  TEXT("鸡蛋"), 1 },
			{ TEXT("milk"), TEXT("牛奶"), 1 }, { TEXT("cake"), TEXT("蛋糕"), 1 }, { TEXT("fish"), TEXT("鱼"),   1 },
			{ TEXT("bird"), TEXT("小鸟"), 1 }, { TEXT("duck"), TEXT("鸭子"), 1 }, { TEXT("bear"), TEXT("小熊"), 1 },
			{ TEXT("hand"), TEXT("手"),   1 }, { TEXT("head"), TEXT("头"),   1 }, { TEXT("face"), TEXT("脸"),   1 },
			{ TEXT("nose"), TEXT("鼻子"), 1 }, { TEXT("eye"),  TEXT("眼睛"), 1 }, { TEXT("ear"),  TEXT("耳朵"), 1 },
			{ TEXT("one"),  TEXT("一"),   1 }, { TEXT("two"),  TEXT("二"),   1 }, { TEXT("five"), TEXT("五"),   1 },
			{ TEXT("ten"),  TEXT("十"),   1 }, { TEXT("sun"),  TEXT("太阳"), 1 }, { TEXT("star"), TEXT("星星"), 1 }
		};
		GTier2Words = {
			{ TEXT("apple"), TEXT("苹果"), 2 }, { TEXT("grape"), TEXT("葡萄"), 2 }, { TEXT("bread"), TEXT("面包"), 2 },
			{ TEXT("water"), TEXT("水"),   2 }, { TEXT("juice"), TEXT("果汁"), 2 }, { TEXT("green"), TEXT("绿色"), 2 },
			{ TEXT("black"), TEXT("黑色"), 2 }, { TEXT("white"), TEXT("白色"), 2 }, { TEXT("panda"), TEXT("熊猫"), 2 },
			{ TEXT("tiger"), TEXT("老虎"), 2 }, { TEXT("ruler"), TEXT("尺子"), 2 }, { TEXT("mouth"), TEXT("嘴巴"), 2 },
			{ TEXT("three"), TEXT("三"),   2 }, { TEXT("seven"), TEXT("七"),   2 }, { TEXT("eight"), TEXT("八"),   2 },
			{ TEXT("happy"), TEXT("快乐的"),2 }, { TEXT("plane"), TEXT("飞机"), 2 }, { TEXT("train"), TEXT("火车"), 2 }
		};
		GTier3Words = {
			{ TEXT("banana"),   TEXT("香蕉"), 3 }, { TEXT("orange"),  TEXT("橙子"), 3 }, { TEXT("monkey"),  TEXT("猴子"), 3 },
			{ TEXT("rabbit"),   TEXT("兔子"), 3 }, { TEXT("elephant"),TEXT("大象"), 3 }, { TEXT("yellow"),  TEXT("黄色"), 3 },
			{ TEXT("pencil"),   TEXT("铅笔"), 3 }, { TEXT("crayon"),  TEXT("蜡笔"), 3 }, { TEXT("eraser"),  TEXT("橡皮"), 3 },
			{ TEXT("school"),   TEXT("学校"), 3 }, { TEXT("teacher"), TEXT("老师"), 3 }, { TEXT("friend"),  TEXT("朋友"), 3 },
			{ TEXT("family"),   TEXT("家庭"), 3 }, { TEXT("sister"),  TEXT("姐妹"), 3 }, { TEXT("brother"), TEXT("兄弟"), 3 }
		};
	}
}

FString FTypeceptorWordLibrary::GetEditableWordListFilePath()
{
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("WordLists/WordList_Grade3.csv"));
}

bool FTypeceptorWordLibrary::IsReservedCodeword(const FString& InWord)
{
	const FString Lower = InWord.ToLower();
	return Lower == TEXT("flare") || Lower == TEXT("focus") || Lower == TEXT("repair") || Lower == TEXT("salvo")
		|| Lower == TEXT("retry");
}

void FTypeceptorWordLibrary::ReloadExternalWordList()
{
	bGLoadedOnce = true;
	GTier1Words.Reset();
	GTier2Words.Reset();
	GTier3Words.Reset();

	const FString FilePath = GetEditableWordListFilePath();
	TArray<FString> Lines;
	if (FPlatformFileManager::Get().GetPlatformFile().FileExists(*FilePath) && FFileHelper::LoadFileToStringArray(Lines, *FilePath))
	{
		for (const FString& RawLine : Lines)
		{
			FString Trimmed = RawLine.TrimStartAndEnd();
			if (Trimmed.IsEmpty() || Trimmed.StartsWith(TEXT("#")) || Trimmed.StartsWith(TEXT("//")))
			{
				continue;
			}

			// Support comma, Chinese comma, or tab delimiters for easy Notepad/Excel editing!
			Trimmed.ReplaceInline(TEXT("，"), TEXT(","));
			Trimmed.ReplaceInline(TEXT("\t"), TEXT(","));

			TArray<FString> Parts;
			Trimmed.ParseIntoArray(Parts, TEXT(","), false);
			if (Parts.Num() == 0) continue;

			const FString CleanWord = ExtractPureAlphaPreservingCase(Parts[0]);
			if (CleanWord.Len() < 2 || IsReservedCodeword(CleanWord))
			{
				continue;
			}

			FTypeceptorWordEntry Entry;
			Entry.Word = CleanWord;
			Entry.ChineseMeaning = (Parts.Num() >= 2) ? Parts[1].TrimStartAndEnd() : TEXT("");

			if (Parts.Num() >= 3 && !Parts[2].TrimStartAndEnd().IsEmpty())
			{
				Entry.DifficultyTier = FMath::Clamp(FCString::Atoi(*Parts[2].TrimStartAndEnd()), 1, 3);
			}
			else
			{
				// Auto-classify tier by word length if user only wrote "apple,苹果" or "apple"
				Entry.DifficultyTier = (CleanWord.Len() <= 4) ? 1 : ((CleanWord.Len() <= 5) ? 2 : 3);
			}

			if (Entry.DifficultyTier == 1) GTier1Words.Add(Entry);
			else if (Entry.DifficultyTier == 2) GTier2Words.Add(Entry);
			else GTier3Words.Add(Entry);
		}
	}

	// Ensure every tier has fallback entries even if user edited a tiny 3-word custom list
	if (GTier1Words.Num() == 0 && GTier2Words.Num() == 0 && GTier3Words.Num() == 0)
	{
		PopulateBuiltInGrade3Fallback();
	}
	else
	{
		if (GTier1Words.Num() == 0) GTier1Words = (GTier2Words.Num() > 0) ? GTier2Words : GTier3Words;
		if (GTier2Words.Num() == 0) GTier2Words = (GTier1Words.Num() > 0) ? GTier1Words : GTier3Words;
		if (GTier3Words.Num() == 0) GTier3Words = (GTier2Words.Num() > 0) ? GTier2Words : GTier1Words;
	}
}

FTypeceptorWordEntry FTypeceptorWordLibrary::PickUniqueWordEntry(
	ETypeceptorEnemyKind Kind,
	int32 WaveNumber,
	const TSet<FString>& ActiveLowerWords)
{
	if (!bGLoadedOnce)
	{
		ReloadExternalWordList();
	}

	// Smooth, kid-friendly elementary school curriculum progression!
	// Waves 1-2: 100% Tier 1 (3-4 letter easy words: cat, dog, red, book)
	// Waves 3-4: Tier 1 + Tier 2 (apple, green, panda, water)
	// Waves 5-7: Tier 2 + gentle introduction of Tier 3 (banana, monkey, pencil)
	// Waves 8+:  Full Tier 1/2/3 mix!
	const TArray<FTypeceptorWordEntry>* PrimaryPool = &GTier1Words;

	if (Kind == ETypeceptorEnemyKind::IncomingMissile)
	{
		PrimaryPool = &GTier1Words; // Incoming missiles always use short 3-4 letter words!
	}
	else if (WaveNumber <= 2)
	{
		PrimaryPool = &GTier1Words;
	}
	else if (WaveNumber <= 4)
	{
		PrimaryPool = (Kind == ETypeceptorEnemyKind::SwarmDrone || FMath::FRand() < 0.45f) ? &GTier1Words : &GTier2Words;
	}
	else if (WaveNumber <= 7)
	{
		if (Kind == ETypeceptorEnemyKind::HeavyGunship || Kind == ETypeceptorEnemyKind::ArsenalBoss)
		{
			PrimaryPool = &GTier3Words;
		}
		else
		{
			const float Roll = FMath::FRand();
			PrimaryPool = (Roll < 0.25f) ? &GTier1Words : ((Roll < 0.75f) ? &GTier2Words : &GTier3Words);
		}
	}
	else
	{
		if (Kind == ETypeceptorEnemyKind::SwarmDrone) PrimaryPool = &GTier1Words;
		else if (Kind == ETypeceptorEnemyKind::LightInterceptor) PrimaryPool = (FMath::FRand() < 0.5f) ? &GTier2Words : &GTier3Words;
		else PrimaryPool = &GTier3Words;
	}

	const TArray<const TArray<FTypeceptorWordEntry>*> SearchOrder = { PrimaryPool, &GTier1Words, &GTier2Words, &GTier3Words };

	// Pass 1: Prefer words that are neither on-screen NOR in the last 36 recently practiced words (true spaced repetition!)
	// Pass 2: Fall back to any word not currently on screen
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (const TArray<FTypeceptorWordEntry>* Pool : SearchOrder)
		{
			if (!Pool || Pool->Num() == 0) continue;
			const int32 N = Pool->Num();
			const int32 StartIdx = FMath::RandRange(0, N - 1);
			for (int32 Offset = 0; Offset < N; ++Offset)
			{
				const FTypeceptorWordEntry& Cand = (*Pool)[(StartIdx + Offset) % N];
				const FString Lower = Cand.Word.ToLower();
				if (ActiveLowerWords.Contains(Lower))
				{
					continue;
				}
				if (Pass == 0 && GRecentLowerWords.Contains(Lower))
				{
					continue;
				}
				GRecentLowerWords.Add(Lower);
				if (GRecentLowerWords.Num() > 36)
				{
					GRecentLowerWords.RemoveAt(0);
				}
				return Cand;
			}
		}
	}

	return { TEXT("star"), TEXT("星星"), 1 };
}

const TArray<FTypeceptorUpgradeDef>& FTypeceptorWordLibrary::GetAllUpgrades()
{
	static TArray<FTypeceptorUpgradeDef> Catalog;
	static int32 BuiltVersion = 0;
	if (BuiltVersion != 4 || Catalog.Num() == 0)
	{
		BuiltVersion = 4;
		Catalog.Reset();

		const FLinearColor ColBarrage(0.15f, 0.82f, 1.00f, 1.0f);
		const FLinearColor ColHE(1.00f, 0.42f, 0.14f, 1.0f);
		const FLinearColor ColDefense(1.00f, 0.72f, 0.12f, 1.0f);
		const FLinearColor ColOverdrive(0.75f, 0.36f, 1.00f, 1.0f);

		Catalog.Add({ ETypeceptorUpgradeId::TwinPylonLink, TEXT("双联装追踪弹"), TEXT("【弹幕齐射型】"),
			TEXT("拼出 5 个字母以上的单词时，自动免费多发射 1 枚追踪导弹！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_Barrage.T_Icon_Build_Barrage"), ColBarrage });
		Catalog.Add({ ETypeceptorUpgradeId::HiveMicroPod, TEXT("蜂巢微型弹舱"), TEXT("【弹幕齐射型】"),
			TEXT("每连续发射 3 次导弹，第 3 次自动齐射多打 1 枚副弹！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_Barrage.T_Icon_Build_Barrage"), ColBarrage });
		Catalog.Add({ ETypeceptorUpgradeId::SalvoExpansion, TEXT("全弹发射扩容"), TEXT("【弹幕齐射型】"),
			TEXT("释放【全齐射】大招时多打 4 枚导弹，且能量消耗减少 15 点！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Skill_Salvo.T_Icon_Skill_Salvo"), ColBarrage });

		Catalog.Add({ ETypeceptorUpgradeId::HEFragWarhead, TEXT("高爆电磁震荡弹"), TEXT("【重装高爆型】"),
			TEXT("导弹命中爆炸产生电磁冲击波，把周围敌机定身 2.5 秒！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_HighExplosive.T_Icon_Build_HighExplosive"), ColHE });
		Catalog.Add({ ETypeceptorUpgradeId::InitialResonance, TEXT("同首字母充能"), TEXT("【重装高爆型】"),
			TEXT("连续击中两个首字母相同的单词，额外奖励 20 点大招能量！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_HighExplosive.T_Icon_Build_HighExplosive"), ColHE });
		Catalog.Add({ ETypeceptorUpgradeId::SupersonicBooster, TEXT("超音速火箭引擎"), TEXT("【重装高爆型】"),
			TEXT("我方追踪导弹飞行速度与大角度转弯机动性能提升 75%！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_HighExplosive.T_Icon_Build_HighExplosive"), ColHE });

		Catalog.Add({ ETypeceptorUpgradeId::LaserCIWS, TEXT("机背自动激光炮"), TEXT("【近防装甲型】"),
			TEXT("每正确敲击 12 个字母，自动发射激光打爆 1 枚来袭导弹！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_CIWSDefense.T_Icon_Build_CIWSDefense"), ColDefense });
		Catalog.Add({ ETypeceptorUpgradeId::ReactiveAegis, TEXT("重型能量护盾"), TEXT("【近防装甲型】"),
			TEXT("战机护盾上限增加 30 点，并且每过一关自动回复 30 点护盾！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Skill_Repair.T_Icon_Skill_Repair"), ColDefense });
		Catalog.Add({ ETypeceptorUpgradeId::FlareSiphon, TEXT("热诱弹吸收护盾"), TEXT("【近防装甲型】"),
			TEXT("释放【热诱弹】时，每拦截 1 枚来袭导弹自动回复 12 点护盾！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Skill_Flare.T_Icon_Skill_Flare"), ColDefense });

		Catalog.Add({ ETypeceptorUpgradeId::AfterburnerOverclock, TEXT("加力涡轮充能"), TEXT("【王牌机动型】"),
			TEXT("每次发射导弹获得的技能能量提升 45%，更快释放强力大招！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_Overdrive.T_Icon_Build_Overdrive"), ColOverdrive });
		Catalog.Add({ ETypeceptorUpgradeId::FCSPreReader, TEXT("王牌僚机支援"), TEXT("【王牌机动型】"),
			TEXT("每过 12 秒呼叫僚机进场，免费帮你朗读并击落 1 架敌机！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_Overdrive.T_Icon_Build_Overdrive"), ColOverdrive });
		Catalog.Add({ ETypeceptorUpgradeId::FaultStabilizer, TEXT("连击失误保护罩"), TEXT("【王牌机动型】"),
			TEXT("每一关额外获得 2 次按错空格不断连击的护航保护机会！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_Overdrive.T_Icon_Build_Overdrive"), ColOverdrive });
	}
	return Catalog;
}
