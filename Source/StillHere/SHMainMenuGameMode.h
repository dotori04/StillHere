#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "Styling/SlateBrush.h"
#include "SHMainMenuGameMode.generated.h"

class SWidget;
class SSHSettingsPanel;

UCLASS()
class STILLHERE_API ASHMainMenuPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    ASHMainMenuPlayerController();
    UFUNCTION(BlueprintCallable, Category="SH|Menu")
    void StartGame();
    UFUNCTION(BlueprintCallable, Category="SH|Menu")
    void StartCabinStay();

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    void StartCabin(bool bCabinStay);
    void OpenSettings();
    void CloseSettings();

    UPROPERTY()
    TObjectPtr<UTexture2D> CabinPhoto;
    FSlateBrush Backdrop;
    TSharedPtr<SWidget> Menu;
    TSharedPtr<SWidget> SettingsButton;
    TSharedPtr<SSHSettingsPanel> SettingsPanel;
};

UCLASS()
class STILLHERE_API ASHMainMenuGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ASHMainMenuGameMode();
};
