#include "SHCabinLoading.h"
#include "SHLanguage.h"
#include "SHInterfaceFont.h"

#include "Brushes/SlateColorBrush.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "MoviePlayer.h"
#include "ShaderCompiler.h"
#include "ShaderPipelineCache.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/Images/SThrobber.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SHCabinLoading"

DEFINE_LOG_CATEGORY_STATIC(LogSHCabinLoading, Log, All);

namespace
{
    constexpr TCHAR CabinMap[] = TEXT("/Game/StillHere/Maps/SH_LakesideCabin");
    constexpr int32 LoadingLayer = 1000;

    class SSHLoadingOverlay : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SSHLoadingOverlay) {}
            SLATE_ARGUMENT(FText, Status)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args)
        {
            static const FSlateColorBrush Background(SHInterface::Accent);
            const FLinearColor Paper(0.94f, 0.91f, 0.83f);
            ChildSlot
            [
                SNew(SBorder).BorderImage(&Background).Padding(28)
                .HAlign(HAlign_Center).VAlign(VAlign_Center)
                [
                    SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                    [
                        SNew(SVerticalBox)
                        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 14)
                        [
                            SNew(STextBlock).Text(LOCTEXT("Title", "Still Here"))
                            .Font(SHInterface::KoreanFont(34)).ColorAndOpacity(Paper)
                        ]
                        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 20)
                        [
                            SNew(STextBlock).Text(Args._Status)
                            .Font(SHInterface::KoreanFont(16)).ColorAndOpacity(Paper)
                        ]
                        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                        [SNew(SThrobber).NumPieces(3)]
                    ]
                ]
            ];
        }

        virtual bool SupportsKeyboardFocus() const override { return true; }
        virtual FReply OnKeyDown(const FGeometry&, const FKeyEvent&) override { return FReply::Handled(); }
    };

    void FocusOverlay(APlayerController& Controller, const TSharedPtr<SWidget>& Overlay)
    {
        Controller.SetShowMouseCursor(false);
        FInputModeUIOnly Mode;
        Mode.SetWidgetToFocus(Overlay);
        Controller.SetInputMode(Mode);
    }
}

void USHCabinLoading::Start(APlayerController& MenuPlayer, const TSharedPtr<SWidget>& ReturnFocus, bool bCabinStay)
{
    UGameViewportClient* GameViewport = MenuPlayer.GetWorld()->GetGameViewport();
    if (!GameViewport || IsLoading()) { return; }

    Viewport = GameViewport;
    MenuController = &MenuPlayer;
    MenuFocus = ReturnFocus;
    const FText LoadingText = SHLanguage::Text(TEXT("오두막 불러오는 중"));
    Overlay = SNew(SSHLoadingOverlay).Status(LoadingText);
    GameViewport->AddViewportWidgetContent(Overlay.ToSharedRef(), LoadingLayer);
    FocusOverlay(MenuPlayer, Overlay);

    MapLoadedHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &USHCabinLoading::OnMapLoaded);
    TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &USHCabinLoading::OnTravelFailure);

    // Give the viewport a chance to present before blocking travel, including in PIE.
    LoadTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this, LoadingText, bCabinStay](float)
    {
        if (!MenuController.IsValid())
        {
            LoadTicker.Reset();
            Finish();
            return false;
        }
        if (MenuController->GetWorld()->WorldType != EWorldType::PIE && IsMoviePlayerEnabled())
        {
            if (IGameMoviePlayer* MoviePlayer = GetMoviePlayer())
            {
                FLoadingScreenAttributes Attributes;
                Attributes.WidgetLoadingScreen = SNew(SSHLoadingOverlay).Status(LoadingText);
                Attributes.bAutoCompleteWhenLoadingCompletes = true;
                Attributes.bMoviesAreSkippable = false;
                MoviePlayer->SetupLoadingScreen(Attributes);
            }
        }
        UGameplayStatics::OpenLevel(MenuController.Get(), FName(CabinMap), true, bCabinStay ? TEXT("CabinStay") : TEXT(""));
        return false;
    }), 0.1f);
}

void USHCabinLoading::OnMapLoaded(UWorld* LoadedWorld)
{
    if (!LoadedWorld || LoadedWorld->GetGameInstance() != GetGameInstance() ||
        UGameplayStatics::GetCurrentLevelName(LoadedWorld) != FPackageName::GetShortName(CabinMap))
    {
        return;
    }
    UGameViewportClient* GameViewport = Viewport.Get();
    if (!GameViewport) { Finish(); return; }

    UE_LOG(LogSHCabinLoading, Log, TEXT("Cabin map loaded; waiting for shader and PSO compilation."));
    GameViewport->RemoveViewportWidgetContent(Overlay.ToSharedRef());
    Overlay = SNew(SSHLoadingOverlay).Status(SHLanguage::Text(TEXT("셰이더 준비 중")));
    GameViewport->AddViewportWidgetContent(Overlay.ToSharedRef(), LoadingLayer);
    CabinController = GetGameInstance()->GetFirstLocalPlayerController(LoadedWorld);
    if (CabinController.IsValid()) { FocusOverlay(*CabinController, Overlay); }

    // Let the new world render under the overlay so materials can enqueue their PSOs.
    ShadersReadySince = 0;
    ShaderTicker = FTSTicker::GetCoreTicker().AddTicker(
        FTickerDelegate::CreateUObject(this, &USHCabinLoading::CheckRenderingReady), 0.1f);
}

bool USHCabinLoading::CheckRenderingReady(float DeltaSeconds)
{
    if ((GShaderCompilingManager && GShaderCompilingManager->GetNumRemainingJobs() > 0) ||
        FShaderPipelineCache::NumPrecompilesRemaining() > 0)
    {
        ShadersReadySince = 0;
        return true;
    }

    const double Now = FPlatformTime::Seconds();
    if (ShadersReadySince == 0) { ShadersReadySince = Now; }
    if (Now - ShadersReadySince < 0.4) { return true; }

    UE_LOG(LogSHCabinLoading, Log, TEXT("Cabin rendering is ready."));
    ShaderTicker.Reset();
    Finish();
    return false;
}

void USHCabinLoading::OnTravelFailure(UWorld* World, ETravelFailure::Type Failure, const FString& Reason)
{
    if (World && World->GetGameInstance() == GetGameInstance())
    {
        UE_LOG(LogSHCabinLoading, Warning, TEXT("Could not load cabin: %s"), *Reason);
        Finish();
    }
}

void USHCabinLoading::Finish()
{
    FTSTicker::RemoveTicker(LoadTicker);
    FTSTicker::RemoveTicker(ShaderTicker);
    LoadTicker.Reset();
    ShaderTicker.Reset();
    FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(MapLoadedHandle);
    if (GEngine) { GEngine->OnTravelFailure().Remove(TravelFailureHandle); }
    MapLoadedHandle.Reset();
    TravelFailureHandle.Reset();

    if (Viewport.IsValid() && Overlay) { Viewport->RemoveViewportWidgetContent(Overlay.ToSharedRef()); }
    Overlay.Reset();
    if (CabinController.IsValid())
    {
        CabinController->SetInputMode(FInputModeGameOnly());
    }
    else if (MenuController.IsValid())
    {
        MenuController->SetShowMouseCursor(true);
        FInputModeUIOnly Mode;
        Mode.SetWidgetToFocus(MenuFocus.Pin());
        MenuController->SetInputMode(Mode);
    }
    CabinController.Reset();
    MenuController.Reset();
    MenuFocus.Reset();
    Viewport.Reset();
}

void USHCabinLoading::Deinitialize()
{
    CabinController.Reset();
    MenuController.Reset();
    Finish();
    Super::Deinitialize();
}

#undef LOCTEXT_NAMESPACE
