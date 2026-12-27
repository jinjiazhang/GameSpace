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
	return Lower == TEXT("flare") || Lower == TEXT("retry");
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
	if (BuiltVersion != 6 || Catalog.Num() == 0)
	{
		BuiltVersion = 6;
		Catalog.Reset();

		const FLinearColor ColMissile(0.22f, 0.78f, 0.96f, 1.0f);
		const FLinearColor ColWarhead(0.96f, 0.48f, 0.16f, 1.0f);
		const FLinearColor ColAirframe(0.32f, 0.88f, 0.54f, 1.0f);
		const FLinearColor ColAvionics(0.88f, 0.72f, 0.22f, 1.0f);

		// Pure Word-Typing Realistic J-20 Military Avionics Upgrades (ZERO auto-kill skipped words!)
		Catalog.Add({ ETypeceptorUpgradeId::SupersonicBooster, TEXT("霹雳-15 双脉冲推进"), TEXT("【空空导弹改装】"),
			TEXT("完整拼出单词发射的霹雳-15 导弹飞行速度与追踪过载提升 65%！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_HighExplosive.T_Icon_Build_HighExplosive"), ColMissile });
		Catalog.Add({ ETypeceptorUpgradeId::HEFragWarhead, TEXT("高爆破片战斗部"), TEXT("【空空导弹改装】"),
			TEXT("导弹命中爆炸产生强冲击波，震慑周围敌机减速停滞 2.5 秒！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_HighExplosive.T_Icon_Build_HighExplosive"), ColWarhead });
		Catalog.Add({ ETypeceptorUpgradeId::TwinPylonLink, TEXT("有源相控阵火控雷达"), TEXT("【歼-20 航电改装】"),
			TEXT("完整拼写 5 字母以上长单词并发射导弹时，自动微修 10 点机身装甲！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_Barrage.T_Icon_Build_Barrage"), ColAvionics });

		Catalog.Add({ ETypeceptorUpgradeId::HiveMicroPod, TEXT("精准连击自修系统"), TEXT("【歼-20 航电改装】"),
			TEXT("连续准确拼完 3 个单词发射导弹，自动维护恢复 12 点机身装甲！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Skill_Repair.T_Icon_Skill_Repair"), ColAirframe });
		Catalog.Add({ ETypeceptorUpgradeId::ReactiveAegis, TEXT("纳米隐身复合蒙皮"), TEXT("【机体结构改装】"),
			TEXT("歼-20 机身装甲上限增加 35 点，且每过一关自动维护恢复 30 点装甲！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Skill_Repair.T_Icon_Skill_Repair"), ColAirframe });
		Catalog.Add({ ETypeceptorUpgradeId::SalvoExpansion, TEXT("翼身融合装甲强化"), TEXT("【机体结构改装】"),
			TEXT("立即修复 45 点歼-20 机身装甲，并提升机身抗冲击能力！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_CIWSDefense.T_Icon_Build_CIWSDefense"), ColAirframe });

		Catalog.Add({ ETypeceptorUpgradeId::LaserCIWS, TEXT("综合电子对抗吊舱"), TEXT("【电子对抗改装】"),
			TEXT("对敌机实施电子压制，全场敌机与来袭导弹逼近速度减慢 18%！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_CIWSDefense.T_Icon_Build_CIWSDefense"), ColAvionics });
		Catalog.Add({ ETypeceptorUpgradeId::FCSPreReader, TEXT("光电瞄准系统 EOTS"), TEXT("【歼-20 航电改装】"),
			TEXT("抗干扰锁定升级，彻底免疫敌方 E-2D 预警机的字母遮挡干扰！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_Overdrive.T_Icon_Build_Overdrive"), ColAvionics });
		Catalog.Add({ ETypeceptorUpgradeId::FaultStabilizer, TEXT("电传飞控容错稳定器"), TEXT("【飞控系统改装】"),
			TEXT("每一关获得 2 次拼错按空格不断连击的飞控保护机会！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_Overdrive.T_Icon_Build_Overdrive"), ColMissile });

		Catalog.Add({ ETypeceptorUpgradeId::InitialResonance, TEXT("同首字母火控锁频"), TEXT("【歼-20 航电改装】"),
			TEXT("连续拼写两个首字母相同的单词命中，得分翻倍并充能 20 点热诱弹！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_Barrage.T_Icon_Build_Barrage"), ColAvionics });
		Catalog.Add({ ETypeceptorUpgradeId::AfterburnerOverclock, TEXT("涡扇-15 加力燃烧室"), TEXT("【动力系统改装】"),
			TEXT("每次拼完单词发射导弹得分提升 35%，且应急热诱弹充能加快 45%！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Build_Overdrive.T_Icon_Build_Overdrive"), ColWarhead });
		Catalog.Add({ ETypeceptorUpgradeId::FlareSiphon, TEXT("红外热诱干扰扩容"), TEXT("【电子对抗改装】"),
			TEXT("释放应急【热诱弹】偏转来袭导弹时，同时紧急修复 20 点机身装甲！"), TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Skill_Flare.T_Icon_Skill_Flare"), ColWarhead });
	}
	return Catalog;
}
