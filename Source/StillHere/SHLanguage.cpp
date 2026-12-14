#include "SHLanguage.h"

#include "Algo/IndexOf.h"
#include "Internationalization/TextLocalizationManager.h"
#include "Internationalization/TextLocalizationResource.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Algo/AnyOf.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "SHStoryPhoneData.h"
#endif

namespace
{
    constexpr const TCHAR* Cultures[] = {TEXT("en"), TEXT("ja"), TEXT("ko"), TEXT("es")};
    constexpr TCHAR LanguageSettingsSection[] = TEXT("StillHere.Language");
    constexpr TCHAR TranslationNamespace[] = TEXT("StillHere.Translations");
    int32 SelectedIndex = 0;

    bool ApplyLanguage(int32 Index)
    {
        if (Index < 0 || Index >= UE_ARRAY_COUNT(Cultures)) { return false; }
        constexpr int32 TranslationColumns[] = {1, 2, 0, 3};
        static_assert(UE_ARRAY_COUNT(Cultures) == UE_ARRAY_COUNT(TranslationColumns));

        FString CatalogContents;
        if (!FFileHelper::LoadFileToString(CatalogContents, *(FPaths::ProjectContentDir() / TEXT("StillHere/Localization/Translations.tsv"))))
        {
            UE_LOG(LogTemp, Error, TEXT("Still Here translation catalog could not be loaded."));
            return false;
        }

        TArray<FString> Lines;
        CatalogContents.ParseIntoArrayLines(Lines, true);
        FTextLocalizationResource Translations;
        for (int32 Line = 1; Line < Lines.Num(); ++Line)
        {
            TArray<FString> Fields;
            Lines[Line].ParseIntoArray(Fields, TEXT("\t"), false);
            if (Fields.Num() != 4)
            {
                UE_LOG(LogTemp, Warning, TEXT("Invalid Still Here translation catalog line %d."), Line + 1);
                continue;
            }
            for (FString& Field : Fields) { Field.ReplaceInline(TEXT("\\n"), TEXT("\n")); }
            Translations.AddEntry(TranslationNamespace, Fields[0], Fields[0], Fields[TranslationColumns[Index]], 0);
        }
        SelectedIndex = Index;
        FTextLocalizationManager::Get().UpdateFromLocalizationResource(Translations);
        return true;
    }
}

FText SHLanguage::Text(const FString& Source)
{
    FText Result;
    return FText::FindTextInLiveTable_Advanced(TranslationNamespace, Source, Result, &Source) ? Result : FText::FromString(Source);
}

FText SHLanguage::Text(const FText& Source)
{
    const FString* Original = FTextInspector::GetSourceString(Source);
    if (!Original || Original->IsEmpty()) { return Source; }
    const FString String = Original->Replace(TEXT("\r\n"), TEXT("\n"));
    FText Result;
    return FText::FindTextInLiveTable_Advanced(TranslationNamespace, String, Result, &String) ? Result : Source;
}

TArray<FText> SHLanguage::GetNames()
{
    return {FText::AsCultureInvariant(TEXT("English")), FText::AsCultureInvariant(TEXT("日本語")),
        FText::AsCultureInvariant(TEXT("한국어")), FText::AsCultureInvariant(TEXT("Español"))};
}

int32 SHLanguage::GetSelectedIndex()
{
    return SelectedIndex;
}

void SHLanguage::Select(int32 Index)
{
    if (Index == SelectedIndex || !ApplyLanguage(Index)) { return; }
    GConfig->SetString(LanguageSettingsSection, TEXT("Language"), Cultures[Index], GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
}

void USHLanguageSettings::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    FString SavedLanguage;
    GConfig->GetString(LanguageSettingsSection, TEXT("Language"), SavedLanguage, GGameUserSettingsIni);
    const int32 Index = Algo::IndexOfByPredicate(Cultures, [&SavedLanguage](const TCHAR* Culture) { return SavedLanguage == Culture; });
    ApplyLanguage(Index == INDEX_NONE ? 0 : Index);
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSHLanguageTest, "StillHere.Localization.SwitchLanguage",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSHLanguageTest::RunTest(const FString& Parameters)
{
    const int32 InitialIndex = SelectedIndex;
    ON_SCOPE_EXIT { ApplyLanguage(InitialIndex); };
    if (!TestTrue(TEXT("Catalog loads"), ApplyLanguage(0))) { return false; }

    const FText MenuLabel = SHLanguage::Text(TEXT("게임 시작"));
    const FText DayLabel = FText::Format(SHLanguage::Text(TEXT("여행 {0}일차")), 3);
    TestEqual(TEXT("English menu"), MenuLabel.ToString(), FString(TEXT("Start Game")));
    TestEqual(TEXT("English formatted text"), DayLabel.ToString(), FString(TEXT("Trip day 3")));
    ApplyLanguage(1);
    TestEqual(TEXT("Existing menu text updates to Japanese"), MenuLabel.ToString(), FString(TEXT("ゲームを始める")));
    ApplyLanguage(2);
    TestEqual(TEXT("Existing menu text updates to Korean"), MenuLabel.ToString(), FString(TEXT("게임 시작")));
    ApplyLanguage(3);
    TestEqual(TEXT("Existing menu text updates to Spanish"), MenuLabel.ToString(), FString(TEXT("Jugar")));
    TestEqual(TEXT("Existing formatted text also updates"), DayLabel.ToString(), FString(TEXT("Día 3 del viaje")));

    const UDataTable* Story = LoadObject<UDataTable>(nullptr,
        TEXT("/Game/StillHere/Story/Data/DT_SH_StoryPhone.DT_SH_StoryPhone"));
    if (!TestNotNull(TEXT("Story data table"), Story)) { return false; }
    for (const int32 Index : {0, 1, 3})
    {
        ApplyLanguage(Index);
        Story->ForeachRow<FSHStoryPhoneEntry>(TEXT("Localization coverage"), [this, Index](const FName& Name, const FSHStoryPhoneEntry& Row)
        {
            for (const FText* Field : {&Row.Title, &Row.Date, &Row.Body, &Row.Caption})
            {
                const FString Value = Field->ToString();
                if (Algo::AnyOf(FStringView(Value), [](TCHAR Character) { return Character >= 0xAC00 && Character <= 0xD7A3; }))
                {
                    TestNotEqual(FString::Printf(TEXT("%s story translation for %s: %.24s"), Cultures[Index], *Name.ToString(), *Value),
                        SHLanguage::Text(*Field).ToString(), Value);
                }
            }
        });
    }
    return true;
}
#endif
