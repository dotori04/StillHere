#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SHGameMode.generated.h"

UCLASS()
class STILLHERE_API ASHGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ASHGameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    bool IsCabinStay() const { return bCabinStay; }

private:
    bool bCabinStay = false;
};
