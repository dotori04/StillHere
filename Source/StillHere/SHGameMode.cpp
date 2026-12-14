#include "SHGameMode.h"
#include "SHPlayerCharacter.h"
#include "SHWeatherHUD.h"
#include "Kismet/GameplayStatics.h"

ASHGameMode::ASHGameMode()
{
    DefaultPawnClass = ASHPlayerCharacter::StaticClass();
    HUDClass = ASHWeatherHUD::StaticClass();
}

void ASHGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
    bCabinStay = UGameplayStatics::HasOption(Options, TEXT("CabinStay"));
}
