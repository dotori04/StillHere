#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "SHStoryPhoneData.generated.h"

class UTexture2D;

USTRUCT(BlueprintType)
struct FSHStoryPhoneEntry : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FName Section;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 Order = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1", ClampMax="7"))
    int32 UnlockDay = 1;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FText Date;

    // The sender label, page title, or message time, depending on the section.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FText Title;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(MultiLine="true"))
    FText Body;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FText Caption;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool bFromFather = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TObjectPtr<UTexture2D> Image;
};
