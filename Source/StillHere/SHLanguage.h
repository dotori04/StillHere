#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SHLanguage.generated.h"

namespace SHLanguage
{
    FText Text(const FString& Source);
    FText Text(const FText& Source);
    TArray<FText> GetNames();
    int32 GetSelectedIndex();
    void Select(int32 Index);
}

UCLASS()
class USHLanguageSettings : public UGameInstanceSubsystem
{
    GENERATED_BODY()

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
};
