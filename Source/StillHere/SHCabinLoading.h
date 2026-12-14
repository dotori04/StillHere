#pragma once

#include "Containers/Ticker.h"
#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SHCabinLoading.generated.h"

class APlayerController;
class SWidget;
class UGameViewportClient;

UCLASS()
class USHCabinLoading : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    bool IsLoading() const { return Overlay.IsValid(); }
    void Start(APlayerController& MenuPlayer, const TSharedPtr<SWidget>& ReturnFocus, bool bCabinStay = false);
    virtual void Deinitialize() override;

private:
    void OnMapLoaded(UWorld* LoadedWorld);
    void OnTravelFailure(UWorld* World, ETravelFailure::Type Failure, const FString& Reason);
    bool CheckRenderingReady(float DeltaSeconds);
    void Finish();

    TWeakObjectPtr<UGameViewportClient> Viewport;
    TWeakObjectPtr<APlayerController> MenuController;
    TWeakObjectPtr<APlayerController> CabinController;
    TWeakPtr<SWidget> MenuFocus;
    TSharedPtr<SWidget> Overlay;
    FTSTicker::FDelegateHandle LoadTicker;
    FTSTicker::FDelegateHandle ShaderTicker;
    FDelegateHandle MapLoadedHandle;
    FDelegateHandle TravelFailureHandle;
    double ShadersReadySince = 0;
};
