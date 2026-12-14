#include "SHMainMenuGameMode.h"
#include "SHLanguage.h"
#include "SHCabinLoading.h"
#include "SHGlass.h"
#include "SHSettingsPanel.h"

#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UObject/ConstructorHelpers.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    class SSHMainMenuRoot : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SSHMainMenuRoot) {}
            SLATE_DEFAULT_SLOT(FArguments, Content)
            SLATE_EVENT(FSimpleDelegate, OnSettings)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args)
        {
            OnSettings = Args._OnSettings;
            ChildSlot[Args._Content.Widget];
        }

        FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override
        {
            const FKey Key = Event.GetKey();
            if ((Key != EKeys::Escape && Key != EKeys::F10) || Event.GetModifierKeys().AnyModifiersDown())
            {
                return FReply::Unhandled();
            }
            if (!Event.IsRepeat()) { OnSettings.ExecuteIfBound(); }
            return FReply::Handled();
        }

    private:
        FSimpleDelegate OnSettings;
    };
}

ASHMainMenuGameMode::ASHMainMenuGameMode()
{
    PlayerControllerClass = ASHMainMenuPlayerController::StaticClass();
    DefaultPawnClass = nullptr;
    HUDClass = nullptr;
    bStartPlayersAsSpectators = true;
}

ASHMainMenuPlayerController::ASHMainMenuPlayerController()
{
    static ConstructorHelpers::FObjectFinder<UTexture2D> Photo(TEXT("/Game/StillHere/UI/Phone/Photos/T_SH_CabinMorning"));
    CabinPhoto = Photo.Object;
}

void ASHMainMenuPlayerController::BeginPlay()
{
    Super::BeginPlay();
    UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
    if (!IsLocalController() || !Viewport) { return; }
    SSHSettingsPanel::ApplySupportedFrameLimit();
    if (USHGameAudioSettings* Audio = USHGameAudioSettings::Get(GetWorld())) { Audio->Apply(Audio->GetSavedVolumes()); }

    const FSlateFontInfo Korean = SHInterface::KoreanFont(18.0f);
    TSharedPtr<SButton> StartButton;
    TSharedPtr<SButton> OptionsButton;
    if (CabinPhoto)
    {
        Backdrop.SetResourceObject(CabinPhoto);
        Backdrop.ImageSize = FVector2D(CabinPhoto->GetSizeX(), CabinPhoto->GetSizeY());
    }
    const TSharedRef<SWidget> MenuContent =
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 22)
        [
            SNew(STextBlock).Text(NSLOCTEXT("SHMenu", "Title", "Still Here"))
            .Font(FCoreStyle::GetDefaultFontStyle("Light", 51)).ColorAndOpacity(SHGlass::White)
            .ShadowOffset(FVector2D(0, 1)).ShadowColorAndOpacity(SHGlass::Shadow)
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SAssignNew(StartButton, SButton).ButtonStyle(&SHGlass::ButtonStyle(true)).HAlign(HAlign_Center)
            .ContentPadding(FMargin(20, 11)).OnClicked_Lambda([this] { StartCabinStay(); return FReply::Handled(); })
            [
                SNew(STextBlock).Text(SHLanguage::Text(TEXT("오두막에 머물기")))
                .Font(Korean).ColorAndOpacity(FLinearColor::White)
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
        [
            SNew(SButton).ButtonStyle(&SHGlass::ButtonStyle()).HAlign(HAlign_Center)
            .ContentPadding(FMargin(20, 11)).OnClicked_Lambda([this] { StartGame(); return FReply::Handled(); })
            [
                SNew(STextBlock).Text(SHLanguage::Text(TEXT("이야기 시작")))
                .Font(Korean).ColorAndOpacity(FLinearColor::White)
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
        [
            SAssignNew(OptionsButton, SButton).ButtonStyle(&SHGlass::ButtonStyle()).HAlign(HAlign_Center)
            .ContentPadding(FMargin(20, 11)).OnClicked_Lambda([this] { OpenSettings(); return FReply::Handled(); })
            [
                SNew(STextBlock).Text(SHLanguage::Text(TEXT("설정")))
                .Font(Korean).ColorAndOpacity(FLinearColor::White)
            ]
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)
        [SSHSettingsPanel::MakeLanguagePicker()];

    const TSharedRef<SWidget> MenuWithBackdrop =
        SNew(SOverlay)
        + SOverlay::Slot()
        [
            SNew(SScaleBox).Stretch(EStretch::ScaleToFill).Clipping(EWidgetClipping::ClipToBounds)
            [SNew(SImage).Image(&Backdrop)]
        ]
        + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(30, 12)
        [
            SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
            .Visibility_Lambda([this] { return SettingsPanel ? EVisibility::Hidden : EVisibility::Visible; })
            [
                SHGlass::Panel(MenuContent, FMargin(34, 28))
            ]
        ];
    Menu = SNew(SSHMainMenuRoot)
        .OnSettings(FSimpleDelegate::CreateUObject(this, &ASHMainMenuPlayerController::OpenSettings))
        [MenuWithBackdrop];
    SettingsButton = OptionsButton;
    Viewport->AddViewportWidgetContent(Menu.ToSharedRef(), 100);
    SetShowMouseCursor(true);
    FInputModeUIOnly Input;
    Input.SetWidgetToFocus(StartButton);
    SetInputMode(Input);
}

void ASHMainMenuPlayerController::OpenSettings()
{
    UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
    const USHCabinLoading* Loading = GetGameInstance()->GetSubsystem<USHCabinLoading>();
    if (!Viewport || SettingsPanel || (Loading && Loading->IsLoading())) { return; }

    SettingsPanel = SNew(SSHSettingsPanel, GetWorld())
        .OnClosed(FSimpleDelegate::CreateUObject(this, &ASHMainMenuPlayerController::CloseSettings))
        .OnQuit(FSimpleDelegate::CreateWeakLambda(this, [this]
        {
            UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
        }));
    Menu->SetVisibility(EVisibility::HitTestInvisible);
    Viewport->AddViewportWidgetContent(SettingsPanel.ToSharedRef(), 200);
    FInputModeUIOnly Input;
    Input.SetWidgetToFocus(SettingsPanel);
    SetInputMode(Input);
}

void ASHMainMenuPlayerController::CloseSettings()
{
    if (!SettingsPanel) { return; }
    SettingsPanel->CancelVideoPreview();
    if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
    {
        Viewport->RemoveViewportWidgetContent(SettingsPanel.ToSharedRef());
    }
    SettingsPanel.Reset();
    if (Menu) { Menu->SetVisibility(EVisibility::Visible); }
    FInputModeUIOnly Input;
    Input.SetWidgetToFocus(SettingsButton);
    SetInputMode(Input);
}

void ASHMainMenuPlayerController::StartGame()
{
    StartCabin(false);
}

void ASHMainMenuPlayerController::StartCabinStay()
{
    StartCabin(true);
}

void ASHMainMenuPlayerController::StartCabin(bool bCabinStay)
{
    if (!IsLocalController() || SettingsPanel) { return; }
    if (USHCabinLoading* Loading = GetGameInstance()->GetSubsystem<USHCabinLoading>())
    {
        Loading->Start(*this, SettingsButton, bCabinStay);
    }
}

void ASHMainMenuPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    CloseSettings();
    SettingsButton.Reset();
    if (Menu)
    {
        if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
        {
            Viewport->RemoveViewportWidgetContent(Menu.ToSharedRef());
        }
        Menu.Reset();
    }
    Super::EndPlay(EndPlayReason);
}
