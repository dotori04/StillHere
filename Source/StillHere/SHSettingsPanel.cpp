#include "SHSettingsPanel.h"
#include "SHLanguage.h"
#include "SHGlass.h"

#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/FileHelper.h"
#include "Styling/CoreStyle.h"
#include "UnrealEngine.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SHSettings"

namespace
{
    const FSlateColorBrush Backdrop(FLinearColor(0.013f, 0.019f, 0.024f, 0.17f));
    const FSlateColorBrush Rule(SHGlass::White.CopyWithNewOpacity(0.18f));
    const FSlateRoundedBoxBrush Dropdown(FLinearColor(0.038f, 0.052f, 0.061f, 0.97f), 11.0f, SHGlass::Edge, 1.0f);
    constexpr float FrameLimits[] = {30, 60, 90, 120};
    constexpr int32 NoticesPageIndex = 3;

    int32 SupportedFrameChoice(float Limit)
    {
        constexpr int32 LastChoice = UE_ARRAY_COUNT(FrameLimits) - 1;
        return Limit > 0.0f ? FMath::Clamp(FMath::RoundToInt(FMath::Min(Limit, FrameLimits[LastChoice]) / 30.0f) - 1, 0, LastChoice)
            : LastChoice;
    }

    TSharedRef<SWidget> Separator()
    {
        return SNew(SBox).HeightOverride(1.0f)[SNew(SBorder).BorderImage(&Rule)];
    }

    const FCheckBoxStyle& ToggleStyle()
    {
        static const FCheckBoxStyle Style = []
        {
            const FButtonStyle& Off = SHGlass::ButtonStyle();
            const FButtonStyle& On = SHGlass::ButtonStyle(true);
            return FCheckBoxStyle().SetCheckBoxType(ESlateCheckBoxType::ToggleButton)
                .SetUncheckedImage(Off.Normal).SetUncheckedHoveredImage(Off.Hovered).SetUncheckedPressedImage(Off.Pressed)
                .SetCheckedImage(On.Normal).SetCheckedHoveredImage(On.Hovered).SetCheckedPressedImage(On.Pressed);
        }();
        return Style;
    }

    TSharedRef<STextBlock> Label(TAttribute<FText> Text, float Size = 15.0f, FLinearColor Color = SHGlass::White)
    {
        return SNew(STextBlock).Text(Text).Font(SHInterface::KoreanFont(Size)).ColorAndOpacity(Color)
            .ShadowOffset(FVector2D(0, 1)).ShadowColorAndOpacity(SHGlass::Shadow);
    }

    TSharedRef<SWidget> Button(TAttribute<FText> Text, FOnClicked Click, bool bAccent = false)
    {
        return SNew(SButton).ButtonStyle(&SHGlass::ButtonStyle(bAccent)).HAlign(HAlign_Center)
            .ContentPadding(FMargin(17, 8)).OnClicked(Click)
            [Label(Text)];
    }

    TSharedRef<SWidget> Row(const FText& Name, const TSharedRef<SWidget>& Control)
    {
        return SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.2f).VAlign(VAlign_Center)[Label(Name)]
            + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Control];
    }

    using FOption = TSharedPtr<FText>;

    TSharedRef<SWidget> Choice(TArray<FText> Labels, TFunction<int32()> GetIndex, TFunction<void(int32)> SetIndex)
    {
        static const FComboBoxStyle Style = []
        {
            FComboBoxStyle Combo = FCoreStyle::Get().GetWidgetStyle<FComboBoxStyle>("ComboBox");
            Combo.ComboButtonStyle.SetButtonStyle(SHGlass::ButtonStyle()).SetMenuBorderBrush(Dropdown);
            return Combo;
        }();
        const TSharedRef<TArray<FOption>> Options = MakeShared<TArray<FOption>>();
        for (const FText& Text : Labels) { Options->Add(MakeShared<FText>(Text)); }
        const auto WeakCombo = MakeShared<TWeakPtr<SComboBox<FOption>>>();
        TSharedRef<SComboBox<FOption>> Combo = SNew(SComboBox<FOption>)
            .ComboBoxStyle(&Style)
            .OptionsSource(&Options.Get())
            .OnComboBoxOpening_Lambda([WeakCombo, Options, GetIndex]
            {
                if (const auto Pinned = WeakCombo->Pin())
                {
                    const int32 Index = GetIndex();
                    Pinned->SetSelectedItem(Options->IsValidIndex(Index) ? (*Options)[Index] : FOption());
                }
            })
            .OnGenerateWidget_Lambda([](FOption Option)
            {
                return SNew(SBox).Padding(FMargin(8, 4))[Label(*Option)];
            })
            .OnSelectionChanged_Lambda([Options, SetIndex](FOption Option, ESelectInfo::Type Selection)
            {
                if (Option && Selection != ESelectInfo::Direct) { SetIndex(Options->IndexOfByKey(Option)); }
            })
            .ContentPadding(FMargin(9, 5))
            [
                Label(TAttribute<FText>::CreateLambda([Options, GetIndex]
                {
                    const int32 Index = GetIndex();
                    return Options->IsValidIndex(Index) ? *(*Options)[Index] : SHLanguage::Text(TEXT("사용자 지정"));
                }))
            ];
        *WeakCombo = Combo;
        return Combo;
    }

    TArray<FText> QualityLabels()
    {
        return { SHLanguage::Text(TEXT("낮음")), SHLanguage::Text(TEXT("보통")), SHLanguage::Text(TEXT("높음")),
            SHLanguage::Text(TEXT("매우 높음")), SHLanguage::Text(TEXT("시네마틱")) };
    }

    FText ResolutionLabel(FIntPoint Resolution)
    {
        return FText::FromString(FString::Printf(TEXT("%d × %d"), Resolution.X, Resolution.Y));
    }
}

void SSHSettingsPanel::ApplySupportedFrameLimit()
{
    UGameUserSettings* UserSettings = GEngine->GetGameUserSettings();
    const float Current = UserSettings->GetFrameRateLimit();
    const float Supported = FrameLimits[SupportedFrameChoice(Current)];
    if (Current != Supported)
    {
        UserSettings->SetFrameRateLimit(Supported);
        UserSettings->ApplyNonResolutionSettings();
        UserSettings->SaveSettings();
    }
}

TSharedRef<SWidget> SSHSettingsPanel::MakeLanguagePicker()
{
    return Row(SHLanguage::Text(TEXT("언어")),
        Choice(SHLanguage::GetNames(), SHLanguage::GetSelectedIndex, SHLanguage::Select));
}

void SSHSettingsPanel::Construct(const FArguments& Args, UWorld* World)
{
    OnClosed = Args._OnClosed;
    OnQuit = Args._OnQuit;
    OnTitle = Args._OnTitle;
    UGameUserSettings* UserSettings = GEngine->GetGameUserSettings();
    Settings = UserSettings;
    Audio = USHGameAudioSettings::Get(World);
    if (Audio.IsValid()) { Volumes = Audio->GetSavedVolumes(); }
    bCanChangeWindow = World && World->WorldType != EWorldType::PIE;
    const bool bHasDisplay = bCanChangeWindow && GSystemResolution.ResX > 0 && GSystemResolution.ResY > 0;
    WindowMode = bHasDisplay ? GSystemResolution.WindowMode : UserSettings->GetFullscreenMode();
    DesktopResolution = UserSettings->GetDesktopResolution();
    const FIntPoint CurrentResolution = bHasDisplay ? FIntPoint(GSystemResolution.ResX, GSystemResolution.ResY)
        : UserSettings->GetScreenResolution();
    if (DesktopResolution.X <= 0 || DesktopResolution.Y <= 0) { DesktopResolution = CurrentResolution; }
    WindowedResolution = WindowMode == EWindowMode::Windowed
        ? CurrentResolution : FIntPoint(FMath::Min(1280, DesktopResolution.X), FMath::Min(720, DesktopResolution.Y));
    FullscreenResolution = WindowMode == EWindowMode::Fullscreen ? CurrentResolution : DesktopResolution;
    bVSync = UserSettings->IsVSyncEnabled();
    Quality = UserSettings->ScalabilityQuality;
    FrameChoice = SupportedFrameChoice(UserSettings->GetFrameRateLimit());

    TSharedRef<SHorizontalBox> Tabs = SNew(SHorizontalBox);
    const TArray<FText> TabNames = { SHLanguage::Text(TEXT("화면")), SHLanguage::Text(TEXT("그래픽")), SHLanguage::Text(TEXT("소리")) };
    for (int32 Index = 0; Index < TabNames.Num(); ++Index)
    {
        Tabs->AddSlot().FillWidth(1).Padding(0, 0, 6, 0)
        [
            SNew(SButton)
            .ButtonStyle(&SHGlass::ButtonStyle(true))
            .ButtonColorAndOpacity_Lambda([this, Index]
            {
                return SHGlass::White.CopyWithNewOpacity(Pages && Pages->GetActiveWidgetIndex() == Index ? 1.0f : 0.31f);
            })
            .HAlign(HAlign_Center).ContentPadding(FMargin(10, 7))
            .OnClicked(this, &SSHSettingsPanel::SelectPage, Index)
            [Label(TabNames[Index])]
        ];
    }
    Tabs->AddSlot().AutoWidth()
    [
        SNew(SButton)
        .ButtonStyle(&SHGlass::ButtonStyle())
        .ToolTipText(SHLanguage::Text(TEXT("크레딧 및 라이선스")))
        .AccessibleText(SHLanguage::Text(TEXT("크레딧 및 라이선스")))
        .HAlign(HAlign_Center)
        .ContentPadding(FMargin(15, 7))
        .OnClicked(this, &SSHSettingsPanel::ToggleNotices)
        [Label(FText::AsCultureInvariant(TEXT("!")), 17)]
    ];

    const TSharedRef<SWidget> SettingsContent =
    SNew(SOverlay)
    + SOverlay::Slot()
    [
        SNew(SVerticalBox)
        .Visibility_Lambda([this] { return ConfirmDeadline > 0.0 || bConfirmQuit ? EVisibility::Hidden : EVisibility::Visible; })
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
        [Label(SHLanguage::Text(TEXT("설정")), 26)]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)[Tabs]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)[MakeLanguagePicker()]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)[Separator()]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SBox).HeightOverride(215.0f)
            [
                SAssignNew(Pages, SWidgetSwitcher)
                + SWidgetSwitcher::Slot()[MakeDisplayPage()]
                + SWidgetSwitcher::Slot()[MakeQualityPage()]
                + SWidgetSwitcher::Slot()[MakeAudioPage()]
                + SWidgetSwitcher::Slot()[MakeNoticesPage()]
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 12)[Separator()]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth()
            [
                SNew(SBox).Visibility(OnQuit.IsBound() ? EVisibility::Visible : EVisibility::Collapsed)
                [Button(SHLanguage::Text(TEXT("게임 종료")), FOnClicked::CreateSP(this, &SSHSettingsPanel::RequestQuit))]
            ]
            + SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0)
            [
                SNew(SBox).Visibility(OnTitle.IsBound() ? EVisibility::Visible : EVisibility::Collapsed)
                [Button(SHLanguage::Text(TEXT("타이틀로")), FOnClicked::CreateSP(this, &SSHSettingsPanel::ReturnToTitle))]
            ]
            + SHorizontalBox::Slot().FillWidth(1)[SNullWidget::NullWidget]
            + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
            [Button(SHLanguage::Text(TEXT("돌아가기")), FOnClicked::CreateSP(this, &SSHSettingsPanel::Close))]
            + SHorizontalBox::Slot().AutoWidth()
            [Button(SHLanguage::Text(TEXT("적용")), FOnClicked::CreateSP(this, &SSHSettingsPanel::Apply), true)]
        ]
    ]
    + SOverlay::Slot().VAlign(VAlign_Center)
    [
        SNew(SVerticalBox)
        .Visibility_Lambda([this] { return ConfirmDeadline > 0.0 || bConfirmQuit ? EVisibility::Visible : EVisibility::Collapsed; })
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
        [
            Label(TAttribute<FText>::CreateLambda([this]
            {
                return bConfirmQuit ? SHLanguage::Text(TEXT("게임을 종료할까요?"))
                    : SHLanguage::Text(TEXT("이 화면 설정을 유지할까요?"));
            }), 23)
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 18)
        [
            SNew(SBox).Visibility_Lambda([this] { return bConfirmQuit ? EVisibility::Collapsed : EVisibility::Visible; })
            [
                Label(TAttribute<FText>::CreateLambda([this]
                {
                    const int32 Seconds = FMath::Max(0, FMath::CeilToInt(ConfirmDeadline - FPlatformTime::Seconds()));
                    return FText::Format(SHLanguage::Text(TEXT("{0}초 뒤 이전 화면 설정으로 돌아갑니다.")), FText::AsNumber(Seconds));
                }))
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
            [
                Button(TAttribute<FText>::CreateLambda([this]
                {
                    return bConfirmQuit ? SHLanguage::Text(TEXT("취소")) : SHLanguage::Text(TEXT("되돌리기"));
                }), FOnClicked::CreateSP(this, &SSHSettingsPanel::CancelConfirmation))
            ]
            + SHorizontalBox::Slot().AutoWidth()
            [
                Button(TAttribute<FText>::CreateLambda([this]
                {
                    return bConfirmQuit ? SHLanguage::Text(TEXT("종료")) : SHLanguage::Text(TEXT("유지"));
                }), FOnClicked::CreateSP(this, &SSHSettingsPanel::AcceptConfirmation), true)
            ]
        ]
    ];

    ChildSlot
    [
        SNew(SOverlay)
        + SOverlay::Slot()
        [SNew(SBorder).BorderImage(&Backdrop)]
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(24, 20, 24, 38)
        [
            SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
            [
                SNew(SDPIScaler).DPIScale_Lambda([this] { return SHGlass::ReadableScale(GetCachedGeometry()); })
                [
                    SNew(SBox).WidthOverride(580.0f)
                    [SHGlass::Panel(SettingsContent, FMargin(24, 20))]
                ]
            ]
        ]
    ];
}

TSharedRef<SWidget> SSHSettingsPanel::MakeDisplayPage()
{
    TArray<FText> FrameLabels;
    for (float Limit : FrameLimits)
    {
        FrameLabels.Add(FText::Format(LOCTEXT("FPS", "{0} FPS"), FText::AsNumber(Limit)));
    }
    const TArray<EWindowMode::Type> Modes = { EWindowMode::Windowed, EWindowMode::WindowedFullscreen, EWindowMode::Fullscreen };
    TSharedRef<SWidgetSwitcher> Resolutions = SNew(SWidgetSwitcher)
        .WidgetIndex_Lambda([this, Modes] { return Modes.IndexOfByKey(WindowMode); })
        + SWidgetSwitcher::Slot()[MakeResolutionPicker(EWindowMode::Windowed, WindowedResolution)]
        + SWidgetSwitcher::Slot()[Label(ResolutionLabel(DesktopResolution))]
        + SWidgetSwitcher::Slot()[MakeResolutionPicker(EWindowMode::Fullscreen, FullscreenResolution)];

    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0, 3, 0, 7)
        [
            Row(SHLanguage::Text(TEXT("화면 모드")),
                SNew(SBox).IsEnabled(bCanChangeWindow)
                [
                    Choice({SHLanguage::Text(TEXT("창 모드")), SHLanguage::Text(TEXT("테두리 없는 창")), SHLanguage::Text(TEXT("전체 화면"))},
                        [this, Modes] { return Modes.IndexOfByKey(WindowMode); },
                        [this, Modes](int32 Index) { WindowMode = Modes[Index]; })
                ])
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 7)
        [Row(SHLanguage::Text(TEXT("해상도")), SNew(SBox).IsEnabled(bCanChangeWindow)[Resolutions])]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 7)
        [Row(SHLanguage::Text(TEXT("프레임 제한")), Choice(MoveTemp(FrameLabels), [this] { return FrameChoice; }, [this](int32 Index) { FrameChoice = Index; }))]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 7)
        [
            Row(SHLanguage::Text(TEXT("수직 동기화")), SNew(SCheckBox).Style(&ToggleStyle())
                .HAlign(HAlign_Center).Padding(FMargin(9, 5))
                .IsChecked_Lambda([this] { return bVSync ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
                .OnCheckStateChanged_Lambda([this](ECheckBoxState State) { bVSync = State == ECheckBoxState::Checked; })
                [
                    Label(TAttribute<FText>::CreateLambda([this]
                    {
                        return bVSync ? SHLanguage::Text(TEXT("켜짐")) : SHLanguage::Text(TEXT("꺼짐"));
                    }))
                ])
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SBox).Visibility(bCanChangeWindow ? EVisibility::Collapsed : EVisibility::Visible)
            [Label(SHLanguage::Text(TEXT("화면 모드와 해상도는 독립 실행에서 변경할 수 있습니다.")), 12, SHGlass::Muted)]
        ];
}

TSharedRef<SWidget> SSHSettingsPanel::MakeResolutionPicker(EWindowMode::Type ForMode, FIntPoint& Selected)
{
    TArray<FIntPoint> Available;
    if (ForMode == EWindowMode::Fullscreen)
    {
        UKismetSystemLibrary::GetSupportedFullscreenResolutions(Available);
    }
    else
    {
        UKismetSystemLibrary::GetConvenientWindowedResolutions(Available);
    }
    if (Available.IsEmpty() || ForMode == WindowMode) { Available.AddUnique(Selected); }
    if (!Available.Contains(Selected)) { Selected = Available.Last(); }
    Available.Sort([](FIntPoint A, FIntPoint B) { return A.X == B.X ? A.Y < B.Y : A.X < B.X; });
    TArray<FText> Labels;
    for (FIntPoint Resolution : Available) { Labels.Add(ResolutionLabel(Resolution)); }
    return Choice(MoveTemp(Labels), [Available, &Selected] { return Available.IndexOfByKey(Selected); },
        [Available, &Selected](int32 Index) { Selected = Available[Index]; });
}

TSharedRef<SWidget> SSHSettingsPanel::MakeQualityPage()
{
    TSharedRef<SScrollBox> Rows = SNew(SScrollBox);
    Rows->AddSlot().Padding(0, 3, 12, 8)
    [
        Row(SHLanguage::Text(TEXT("전체 화질")),
            Choice(QualityLabels(), [this] { return Quality.GetSingleQualityLevel(); },
                [this](int32 Index) { Quality.SetFromSingleQualityLevel(Index); }))
    ];
    const auto Add = [&Rows](const FText& Name, int32& Level)
    {
        Rows->AddSlot().Padding(0, 0, 12, 7)
        [Row(Name, Choice(QualityLabels(), [&Level] { return Level; }, [&Level](int32 Index) { Level = Index; }))];
    };
    Add(SHLanguage::Text(TEXT("시야 거리")), Quality.ViewDistanceQuality);
    Add(SHLanguage::Text(TEXT("안티앨리어싱")), Quality.AntiAliasingQuality);
    Add(SHLanguage::Text(TEXT("그림자")), Quality.ShadowQuality);
    Add(SHLanguage::Text(TEXT("전역 조명")), Quality.GlobalIlluminationQuality);
    Add(SHLanguage::Text(TEXT("반사")), Quality.ReflectionQuality);
    Add(SHLanguage::Text(TEXT("후처리")), Quality.PostProcessQuality);
    Add(SHLanguage::Text(TEXT("텍스처")), Quality.TextureQuality);
    Add(SHLanguage::Text(TEXT("시각 효과")), Quality.EffectsQuality);
    Add(SHLanguage::Text(TEXT("식생")), Quality.FoliageQuality);
    Add(SHLanguage::Text(TEXT("셰이딩")), Quality.ShadingQuality);
    Add(SHLanguage::Text(TEXT("지형")), Quality.LandscapeQuality);
    return Rows;
}

TSharedRef<SWidget> SSHSettingsPanel::MakeVolumeSlider(const FText& Name, float& Volume)
{
    return Row(Name,
        SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
        [
            SNew(SSlider).Value_Lambda([&Volume] { return Volume; }).StepSize(0.01f)
            .SliderBarColor(SHGlass::White.CopyWithNewOpacity(0.6f)).SliderHandleColor(SHGlass::White)
            .OnValueChanged_Lambda([this, &Volume](float Value)
            {
                Volume = Value;
                if (Audio.IsValid()) { Audio->Apply(Volumes); }
            })
        ]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0, 0, 0)
        [
            SNew(SBox).WidthOverride(46.0f).HAlign(HAlign_Right)
            [
                Label(TAttribute<FText>::CreateLambda([&Volume]
                {
                    return FText::AsPercent(Volume);
                }))
            ]
        ]);
}

TSharedRef<SWidget> SSHSettingsPanel::MakeAudioPage()
{
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 14)[MakeVolumeSlider(SHLanguage::Text(TEXT("마스터 볼륨")), Volumes.Master)]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 14)[MakeVolumeSlider(SHLanguage::Text(TEXT("배경 음악")), Volumes.Music)]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 14)[MakeVolumeSlider(SHLanguage::Text(TEXT("효과음 · 환경음")), Volumes.Effects)];
}

FReply SSHSettingsPanel::SelectPage(int32 Index)
{
    Pages->SetActiveWidgetIndex(Index);
    return FReply::Handled();
}

TSharedRef<SWidget> SSHSettingsPanel::MakeNoticesPage()
{
    FString Notices;
    const TCHAR* NoticeFiles[] = {
        TEXT("StillHere/Legal/ThirdPartyNotices.txt"),
        TEXT("StillHere/UI/Phone/Fonts/NanumGothic_License.txt"),
        TEXT("StillHere/Legal/DroidSansFallback_License.txt")
    };
    for (const TCHAR* RelativePath : NoticeFiles)
    {
        FString Notice;
        if (FFileHelper::LoadFileToString(Notice, *(FPaths::ProjectContentDir() / RelativePath)))
        {
            Notices += Notice + TEXT("\n\n");
        }
    }

    const TSharedRef<STextBlock> NoticeText = Label(FText::AsCultureInvariant(Notices), 13);
    NoticeText->SetAutoWrapText(true);
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
        [Label(SHLanguage::Text(TEXT("크레딧 및 라이선스")), 17)]
        + SVerticalBox::Slot().FillHeight(1)
        [
            SNew(SScrollBox)
            + SScrollBox::Slot().Padding(0, 0, 12, 0)
            [NoticeText]
        ];
}

FReply SSHSettingsPanel::ToggleNotices()
{
    const int32 CurrentPage = Pages->GetActiveWidgetIndex();
    if (CurrentPage == NoticesPageIndex) { return SelectPage(PreviousPage); }
    PreviousPage = CurrentPage;
    return SelectPage(NoticesPageIndex);
}

FReply SSHSettingsPanel::Apply()
{
    UGameUserSettings* UserSettings = Settings.Get();
    if (!UserSettings) { return FReply::Handled(); }

    UserSettings->SetVSyncEnabled(bVSync);
    UserSettings->SetFrameRateLimit(FrameLimits[FrameChoice]);
    UserSettings->ScalabilityQuality = Quality;
    UserSettings->ApplyNonResolutionSettings();
    UserSettings->SaveSettings();
    if (Audio.IsValid()) { Audio->Save(Volumes); }

    const FIntPoint NewResolution = WindowMode == EWindowMode::Windowed ? WindowedResolution
        : WindowMode == EWindowMode::Fullscreen ? FullscreenResolution : DesktopResolution;
    PreviousSettingsResolution = UserSettings->GetScreenResolution();
    PreviousSettingsMode = UserSettings->GetFullscreenMode();
    PreviousResolution = FIntPoint(GSystemResolution.ResX, GSystemResolution.ResY);
    PreviousMode = GSystemResolution.WindowMode;
    if (bCanChangeWindow && (PreviousMode != WindowMode ||
        (WindowMode != EWindowMode::WindowedFullscreen && PreviousResolution != NewResolution)))
    {
        UserSettings->SetScreenResolution(NewResolution);
        UserSettings->SetFullscreenMode(WindowMode);
        UserSettings->ApplyResolutionSettings(false);
        ConfirmDeadline = FPlatformTime::Seconds() + 15.0;
        RegisterActiveTimer(0.1f, FWidgetActiveTimerDelegate::CreateSP(this, &SSHSettingsPanel::CheckVideoPreview));
    }
    return FReply::Handled().SetUserFocus(AsShared());
}

FReply SSHSettingsPanel::ConfirmVideoPreview()
{
    if (UGameUserSettings* UserSettings = Settings.Get())
    {
        UserSettings->ConfirmVideoMode();
        UserSettings->SaveSettings();
    }
    ConfirmDeadline = 0.0;
    return FReply::Handled().SetUserFocus(AsShared());
}

void SSHSettingsPanel::CancelVideoPreview()
{
    if (ConfirmDeadline <= 0.0) { return; }
    ConfirmDeadline = 0.0;
    WindowMode = PreviousMode;
    if (WindowMode == EWindowMode::Windowed) { WindowedResolution = PreviousResolution; }
    if (WindowMode == EWindowMode::Fullscreen) { FullscreenResolution = PreviousResolution; }
    if (UGameUserSettings* UserSettings = Settings.Get())
    {
        UserSettings->SetScreenResolution(PreviousSettingsResolution);
        UserSettings->SetFullscreenMode(PreviousSettingsMode);
        UserSettings->ConfirmVideoMode();
        UGameUserSettings::RequestResolutionChange(PreviousResolution.X, PreviousResolution.Y, PreviousMode,
            false, UserSettings->GetClosestMonitorIndex());
        IConsoleManager::Get().CallAllConsoleVariableSinks();
    }
}

EActiveTimerReturnType SSHSettingsPanel::CheckVideoPreview(double CurrentTime, float DeltaTime)
{
    if (ConfirmDeadline <= 0.0) { return EActiveTimerReturnType::Stop; }
    if (FPlatformTime::Seconds() < ConfirmDeadline) { return EActiveTimerReturnType::Continue; }
    CancelVideoPreview();
    return EActiveTimerReturnType::Stop;
}

FReply SSHSettingsPanel::Close()
{
    if (ConfirmDeadline > 0.0 || bConfirmQuit) { return CancelConfirmation(); }
    if (Audio.IsValid()) { Audio->Apply(Audio->GetSavedVolumes()); }
    const TSharedRef<SWidget> KeepAlive = AsShared();
    OnClosed.ExecuteIfBound();
    return FReply::Handled();
}

FReply SSHSettingsPanel::RequestQuit()
{
    bConfirmQuit = true;
    return FReply::Handled().SetUserFocus(AsShared());
}

FReply SSHSettingsPanel::ReturnToTitle()
{
    OnTitle.ExecuteIfBound();
    return FReply::Handled();
}

FReply SSHSettingsPanel::CancelConfirmation()
{
    bConfirmQuit = false;
    CancelVideoPreview();
    return FReply::Handled().SetUserFocus(AsShared());
}

FReply SSHSettingsPanel::AcceptConfirmation()
{
    if (!bConfirmQuit) { return ConfirmVideoPreview(); }

    bConfirmQuit = false;
    const TSharedRef<SWidget> KeepAlive = AsShared();
    OnQuit.ExecuteIfBound();
    return FReply::Handled();
}

FReply SSHSettingsPanel::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    const FKey Key = Event.GetKey();
    if ((Key != EKeys::Escape && Key != EKeys::F10) || Event.GetModifierKeys().AnyModifiersDown())
    {
        return FReply::Unhandled();
    }
    if (Event.IsRepeat()) { return FReply::Handled(); }
    if (Key == EKeys::Escape && Pages->GetActiveWidgetIndex() == NoticesPageIndex && ConfirmDeadline <= 0.0 && !bConfirmQuit)
    {
        return ToggleNotices();
    }
    return Close();
}

#undef LOCTEXT_NAMESPACE
