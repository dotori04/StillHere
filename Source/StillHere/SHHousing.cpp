#include "SHPlayerCharacter.h"
#include "SHLanguage.h"
#include "SHCabinStove.h"
#include "SHHousingItem.h"
#include "SHWeatherHUD.h"
#include "Camera/CameraComponent.h"
#include "SHCabinSky.h"
#include "SHCabinFinishes.h"
#include "SHSeat.h"
#include "Components/BoxComponent.h"
#include "OrientedBoxTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const TCHAR* LayoutSlot = TEXT("StillHere_CabinLayout_v1");
    constexpr double SelectDistance = 1100.0;
    constexpr double RingSize = 68.0;
    constexpr int32 RingSteps = 64;
    constexpr double MoveGrid = 10.0;
    constexpr double RotationGrid = 10.0;
    constexpr double HousingLiftSpeed = 80.0;
    constexpr double FloorBoundsPadding = 0.75;
    constexpr double FloorCoveringClearance = 0.15;
    constexpr double FloorCoveringContact = 3.0;
    constexpr double WallClearance = 0.15;
    const FVector Axes[] = {FVector::ForwardVector, FVector::RightVector, FVector::UpVector};
    const FLinearColor AxisColors[] = {{0.95f, 0.16f, 0.14f}, {0.27f, 0.84f, 0.17f}, {0.18f, 0.51f, 1.0f}};
    const FName HousingFloorTag(TEXT("SHHousingFloor"));
    constexpr int32 PlacementStencil = 71; // Matches M_SH_PlacementOutline.
    const FName PlacementFillTint(TEXT("Tint"));
    const FName PlacementOutlineTint(TEXT("OutlineTint"));
    const FName PlacementTextureReveal(TEXT("TextureReveal"));
    const FName PlacementOriginalAlbedo(TEXT("OriginalAlbedo"));
    const FName PlacementOriginalColor(TEXT("OriginalColor"));
    const FName PlacementHasOriginal(TEXT("HasOriginal"));

    bool IsPreviewColorTexture(const UTexture* Texture)
    {
        return Texture && Texture->IsA<UTexture2D>() && Texture->SRGB && !Texture->VirtualTextureStreaming;
    }

    void CopyPlacementAlbedo(const UMaterialInterface& Source, UMaterialInstanceDynamic& Preview)
    {
        TArray<FMaterialParameterInfo> Parameters;
        TArray<FGuid> ParameterIds;
        Source.GetAllTextureParameterInfo(Parameters, ParameterIds);
        for (const FMaterialParameterInfo& Parameter : Parameters)
        {
            const FString Name = Parameter.Name.ToString().Replace(TEXT(" "), TEXT("")).Replace(TEXT("_"), TEXT(""));
            UTexture* Albedo = nullptr;
            if ((Name.Contains(TEXT("BaseColor")) || Name.Contains(TEXT("Albedo")) || Name.Contains(TEXT("Diffuse")))
                && Source.GetTextureParameterValue(Parameter, Albedo) && IsPreviewColorTexture(Albedo))
            {
                Preview.SetTextureParameterValue(PlacementOriginalAlbedo, Albedo);
                Preview.SetScalarParameterValue(PlacementHasOriginal, 1.0f);
                return;
            }
        }

        TArray<UTexture*> Textures;
        Source.GetUsedTextures(Textures);
        for (UTexture* Texture : Textures)
        {
            if (!IsPreviewColorTexture(Texture)) { continue; }
            const FString Name = Texture->GetName();
            if (Name.Contains(TEXT("Albedo")) || Name.Contains(TEXT("BaseColor")) || Name.Contains(TEXT("Diffuse"))
                || Name.EndsWith(TEXT("_D")) || Name.EndsWith(TEXT("_DO")) || Name.EndsWith(TEXT("_BC")))
            {
                Preview.SetTextureParameterValue(PlacementOriginalAlbedo, Texture);
                Preview.SetScalarParameterValue(PlacementHasOriginal, 1.0f);
                return;
            }
        }

        for (const FName Parameter : {FName(TEXT("BaseColor")), FName(TEXT("Base Color")), FName(TEXT("Color"))})
        {
            FLinearColor Color;
            if (Source.GetVectorParameterValue(FHashedMaterialParameterInfo(Parameter), Color))
            {
                Preview.SetVectorParameterValue(PlacementOriginalColor, Color);
                Preview.SetScalarParameterValue(PlacementHasOriginal, 1.0f);
                return;
            }
        }
    }

    FName USHHousingSave::* FinishSelectionField(ESHCabinSurface Surface)
    {
        switch (Surface)
        {
        case ESHCabinSurface::Floor: return &USHHousingSave::FloorFinish;
        case ESHCabinSurface::Walls: return &USHHousingSave::WallFinish;
        case ESHCabinSurface::Ceiling: return &USHHousingSave::CeilingFinish;
        }
        return nullptr;
    }

    struct FFurnitureProduct { FName Id; const TCHAR* Label; int32 Price; int32 Bonus; const TCHAR* MeshPath = nullptr; };
    const FFurnitureProduct Catalog[] = {
        {TEXT("DiningChair"), TEXT("방석 식탁 의자"), 18, 2},
        {TEXT("LivingSofa"), TEXT("거실 소파"), 85, 7},
        {TEXT("CoffeeTable"), TEXT("낮은 원목 탁자"), 32, 3},
        {TEXT("DiningTable"), TEXT("원목 식탁"), 54, 5},
        {TEXT("EntryShoeCabinet"), TEXT("현관 수납장"), 46, 4},
        {TEXT("Nightstand_L"), TEXT("침대 옆 협탁"), 24, 2},
        {TEXT("LivingFloorLamp"), TEXT("거실 장스탠드"), 28, 3},
        {TEXT("BedRug"), TEXT("침실 러그"), 12, 1},
        {TEXT("LivingRug"), TEXT("거실 러그"), 16, 2},
        {TEXT("DiningMug"), TEXT("머그컵 두 개"), 10, 1},
        {TEXT("LowBookshelf"), TEXT("칸 나눔 책장"), 48, 4, TEXT("/Game/Fab/Storage/Mesh/JapaneseFurniture_Modern/SM_Bookshelf_03_Low")},
        {TEXT("UmbrellaStand"), TEXT("현관 우산꽂이"), 16, 2, TEXT("/Game/Fab/Furniture/Mesh/JapaneseFurniture_Modern/SM_UmbrellaStand")},
        {TEXT("StorageBasket"), TEXT("손잡이 수납 바구니"), 14, 1, TEXT("/Game/Fab/Container/Mesh/JapaneseFurniture_Modern/SM_Basket_03")},
        {TEXT("Sideboard"), TEXT("네 단 서랍장"), 52, 4, TEXT("/Game/Fab/Storage/Mesh/JapaneseFurniture_Modern/SM_Sideboard_03_80")}
    };

    const FFurnitureProduct* ProductFor(FName Id)
    {
        for (const FFurnitureProduct& Product : Catalog) { if (Product.Id == Id) { return &Product; } }
        return nullptr;
    }

    void CopyFurnitureMesh(const ASHHousingItem& Model, ASHHousingItem& Item)
    {
        const UStaticMeshComponent* Source = Model.GetStaticMeshComponent();
        UStaticMeshComponent* Mesh = Item.GetStaticMeshComponent();
        Mesh->SetStaticMesh(Source->GetStaticMesh());
        for (int32 Index = 0; Index < Source->GetNumMaterials(); ++Index)
        {
            Mesh->SetMaterial(Index, Source->GetMaterial(Index));
        }
        Item.InitializeInteraction();
    }

    FString StorageLabel(const ASHHousingItem& Item)
    {
        const FName Type = Item.GetFurnitureType();
        if (const FFurnitureProduct* Product = ProductFor(Type)) { return Product->Label; }
        if (Type == TEXT("BedFrame")) { return TEXT("침대 세트"); }
        if (Type == TEXT("CoatRack")) { return TEXT("옷걸이"); }
        if (Type == TEXT("EntryMirror")) { return TEXT("현관 거울"); }
        if (Type == TEXT("Firewood")) { return TEXT("장작"); }
        return FName::NameToDisplayString(Type.ToString(), false);
    }

    UE::Geometry::FOrientedBox3d MeshBox(const UStaticMeshComponent& Mesh, const FTransform& Pose)
    {
        const FBox Box = Mesh.GetStaticMesh()->GetBoundingBox();
        return {UE::Geometry::FFrame3d(Pose.TransformPosition(Box.GetCenter()), Pose.GetRotation()),
            Box.GetExtent() * Pose.GetScale3D().GetAbs()};
    }

    UE::Geometry::FOrientedBox3d MeshBox(const UStaticMeshComponent& Mesh)
    {
        return MeshBox(Mesh, Mesh.GetComponentTransform());
    }

    // Intersect the time intervals where the two moving projections overlap on each axis.
    double FirstWallContact(const UE::Geometry::FOrientedBox3d& Moving,
        const UE::Geometry::FOrientedBox3d& Wall, const FVector& Movement)
    {
        double Entry = 0.0;
        double Exit = 1.0;
        const FVector FromWall = Moving.Frame.Origin - Wall.Frame.Origin;
        auto ClipInterval = [&](const FVector& Axis)
        {
            if (Axis.IsNearlyZero()) { return true; }
            double Radius = WallClearance * Axis.Length();
            for (int32 Index = 0; Index < 3; ++Index)
            {
                Radius += FMath::Abs(FVector::DotProduct(Moving.Frame.GetAxis(Index), Axis)) * Moving.Extents[Index];
                Radius += FMath::Abs(FVector::DotProduct(Wall.Frame.GetAxis(Index), Axis)) * Wall.Extents[Index];
            }
            const double Offset = FVector::DotProduct(FromWall, Axis);
            const double Speed = FVector::DotProduct(Movement, Axis);
            if (FMath::IsNearlyZero(Speed)) { return FMath::Abs(Offset) <= Radius; }
            const double A = (-Radius - Offset) / Speed;
            const double B = (Radius - Offset) / Speed;
            Entry = FMath::Max(Entry, FMath::Min(A, B));
            Exit = FMath::Min(Exit, FMath::Max(A, B));
            return Entry <= Exit;
        };
        for (int32 I = 0; I < 3; ++I)
        {
            if (!ClipInterval(Moving.Frame.GetAxis(I)) || !ClipInterval(Wall.Frame.GetAxis(I))) { return 1.0; }
            for (int32 J = 0; J < 3; ++J)
            {
                if (!ClipInterval(FVector::CrossProduct(Moving.Frame.GetAxis(I), Wall.Frame.GetAxis(J)))) { return 1.0; }
            }
        }
        return FMath::Max(0.0, Entry - 0.05 / FMath::Max(Movement.Length(), 1.0));
    }

    FVector FootprintCenter(const FBox& Bounds)
    {
        const FVector Center = Bounds.GetCenter();
        return FVector(Center.X, Center.Y, Bounds.Min.Z);
    }

    struct FGizmoSegment
    {
        FVector2D Start;
        FVector2D End;
        int32 Axis;
        bool bBack = false;
    };

    struct FHousingGizmo
    {
        TArray<FGizmoSegment, TInlineAllocator<RingSteps * 3>> Segments;
        FVector2D Center = FVector2D::ZeroVector;

        int32 Pick(const FVector2D& Mouse) const
        {
            int32 Best = INDEX_NONE;
            double BestDistance = FMath::Square(9.0);
            for (int32 Index = 0; Index < Segments.Num(); ++Index)
            {
                const FGizmoSegment& Segment = Segments[Index];
                const FVector2D Edge = Segment.End - Segment.Start;
                const double LengthSquared = Edge.SizeSquared();
                if (LengthSquared < 0.25) { continue; }
                const double Along = FMath::Clamp(FVector2D::DotProduct(Mouse - Segment.Start, Edge) / LengthSquared, 0.0, 1.0);
                const double Distance = FVector2D::DistSquared(Mouse, Segment.Start + Edge * Along) + (Segment.bBack ? 2.0 : 0.0);
                if (Distance < BestDistance)
                {
                    Best = Index;
                    BestDistance = Distance;
                }
            }
            return Best;
        }
    };

    FHousingGizmo BuildGizmo(const APlayerController& PC, const FVector& Pivot, bool bYawOnly)
    {
        FHousingGizmo Gizmo;
        FVector CameraOrigin;
        FRotator CameraRotation;
        PC.GetPlayerViewPoint(CameraOrigin, CameraRotation);
        FVector2D Reference;
        const FVector Right = FRotationMatrix(CameraRotation).GetScaledAxis(EAxis::Y);
        if (!PC.ProjectWorldLocationToScreen(Pivot, Gizmo.Center) ||
            !PC.ProjectWorldLocationToScreen(Pivot + Right * 100.0, Reference))
        {
            return Gizmo;
        }
        const double Radius = RingSize * 100.0 / FMath::Max(1.0, (Reference - Gizmo.Center).Size());
        for (int32 Axis = bYawOnly ? 2 : 0; Axis < UE_ARRAY_COUNT(Axes); ++Axis)
        {
            const FVector U = Axes[(Axis + 1) % 3];
            const FVector V = Axes[(Axis + 2) % 3];
            FVector2D Previous;
            FVector PreviousOffset = Radius * U;
            bool bPreviousVisible = PC.ProjectWorldLocationToScreen(Pivot + PreviousOffset, Previous);
            for (int32 Step = 1; Step <= RingSteps; ++Step)
            {
                const double Angle = 2.0 * UE_DOUBLE_PI * Step / RingSteps;
                FVector2D Current;
                const FVector Offset = Radius * (U * FMath::Cos(Angle) + V * FMath::Sin(Angle));
                const bool bVisible = PC.ProjectWorldLocationToScreen(Pivot + Offset, Current);
                if (bPreviousVisible && bVisible)
                {
                    const bool bBack = FVector::DotProduct(CameraOrigin - Pivot, PreviousOffset + Offset) < 0.0;
                    Gizmo.Segments.Add({Previous, Current, Axis, bBack});
                }
                PreviousOffset = Offset;
                Previous = Current;
                bPreviousVisible = bVisible;
            }
        }
        return Gizmo;
    }

    ASHHousingItem* GroupRoot(AActor* Actor)
    {
        ASHHousingItem* Item = nullptr;
        for (; Actor; Actor = Actor->GetAttachParentActor())
        {
            if (ASHHousingItem* Parent = Cast<ASHHousingItem>(Actor)) { Item = Parent; }
        }
        return Item;
    }

    TArray<AActor*> Members(ASHHousingItem* Item)
    {
        TArray<AActor*> Result;
        Item->GetAttachedActors(Result, true, true);
        Result.Add(Item);
        return Result;
    }

    bool OverlapsFootprint(const UE::Geometry::FOrientedBox3d& A, const UE::Geometry::FOrientedBox3d& B)
    {
        const FVector Offset = A.Frame.Origin - B.Frame.Origin;
        // The projected edges of both boxes provide the separating axes of their floor footprints.
        auto HasSeparatingAxis = [&](const UE::Geometry::FOrientedBox3d& Box)
        {
            for (int32 Index = 0; Index < 3; ++Index)
            {
                const FVector Axis = FVector::CrossProduct(Box.Frame.GetAxis(Index), FVector::UpVector).GetSafeNormal();
                if (Axis.IsNearlyZero()) { continue; }
                double Radius = 0.0;
                for (int32 Edge = 0; Edge < 3; ++Edge)
                {
                    Radius += A.Extents[Edge] * FMath::Abs(FVector::DotProduct(A.Frame.GetAxis(Edge), Axis));
                    Radius += B.Extents[Edge] * FMath::Abs(FVector::DotProduct(B.Frame.GetAxis(Edge), Axis));
                }
                if (FMath::Abs(FVector::DotProduct(Offset, Axis)) >= Radius) { return true; }
            }
            return false;
        };
        return !HasSeparatingAxis(A) && !HasSeparatingAxis(B);
    }
}

void ASHPlayerCharacter::LoadShopFurnitureAssets()
{
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Preview(TEXT("/Game/StillHere/Housing/M_HousingPreview"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Fill(TEXT("/Game/StillHere/Housing/M_SH_PlacementFill"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Outline(TEXT("/Game/StillHere/Housing/M_SH_PlacementOutline"));
    ShopPreviewMaterial = Preview.Object;
    PlacementFillMaterial = Fill.Object;
    PlacementOutlineMaterial = Outline.Object;
    for (const FFurnitureProduct& Product : Catalog)
    {
        if (!Product.MeshPath) { continue; }
        ConstructorHelpers::FObjectFinder<UStaticMesh> ProductMesh(Product.MeshPath);
        if (ProductMesh.Succeeded()) { ShopFurnitureMeshes.Add(Product.Id, ProductMesh.Object); }
    }
    for (const FSHCabinFinish& Finish : SHCabinFinishes::Options)
    {
        if (!Finish.MaterialPath) { continue; }
        ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(Finish.MaterialPath);
        if (Material.Succeeded()) { CabinFinishMaterials.Add(Finish.Id, Material.Object); }
    }
}

void ASHPlayerCharacter::RegisterCabinFinishSurfaces(AActor& Actor)
{
    if (Actor.IsHidden()) { return; }
    const auto* Structure = Cast<AStaticMeshActor>(&Actor);
    if (!Structure) { return; }
    UStaticMeshComponent* SurfaceMesh = Structure->GetStaticMeshComponent();
    if (!SurfaceMesh) { return; }

    const bool bFloor = Actor.ActorHasTag(HousingFloorTag);
    for (int32 Slot = 0; Slot < SurfaceMesh->GetNumMaterials(); ++Slot)
    {
        UMaterialInterface* Original = SurfaceMesh->GetMaterial(Slot);
        if (!Original) { continue; }
        const FName Name = Original->GetFName();
        ESHCabinSurface Surface;
        if (bFloor)
        {
            Surface = ESHCabinSurface::Floor;
        }
        else if (Name == TEXT("SH_M_CabinWallSidePBR") || Name == TEXT("SH_M_CabinWallEndPBR"))
        {
            Surface = ESHCabinSurface::Walls;
        }
        else if (Name == TEXT("SH_M_CabinCeilingPBR"))
        {
            Surface = ESHCabinSurface::Ceiling;
        }
        else { continue; }
        CabinFinishSurfaces.Add({SurfaceMesh, Slot, TStrongObjectPtr<UMaterialInterface>(Original), Surface});
    }
}

void ASHPlayerCharacter::LoadHousing()
{
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        RegisterCabinFinishSurfaces(**It);
        if (!It->IsHidden() && It->ActorHasTag(HousingFloorTag))
        {
            const FBox Bounds = It->GetComponentsBoundingBox(true);
            if (Bounds.IsValid) { HousingFloorBounds.Add(Bounds.ExpandBy(FloorBoundsPadding)); }
        }
        else if (AStaticMeshActor* Structure = Cast<AStaticMeshActor>(*It); Structure && !Structure->IsHidden())
        {
            const ASHHousingItem* Item = GroupRoot(Structure);
            if (Item && !Item->bFixedFixture) { continue; }
            UStaticMeshComponent* Panel = Structure->GetStaticMeshComponent();
            if (!Panel || !Panel->GetStaticMesh()) { continue; }
            const FVector Size = Panel->Bounds.BoxExtent * 2.0;
            // Older cabin partitions are untagged, thin upright wall panels.
            const bool bPartition = Size.Z >= 100.0
                && FMath::Min(Size.X, Size.Y) <= 35.0 && FMath::Max(Size.X, Size.Y) >= 75.0;
            if (Structure->ActorHasTag(TEXT("SHAFrameArchitecture")) || Structure->ActorHasTag(TEXT("SHHousingBarrier"))
                || Structure->ActorHasTag(TEXT("SHInteractDoor")) || bPartition)
            {
                HousingBarriers.Add(Panel);
            }
        }
    }
    HousingSave = Cast<USHHousingSave>(UGameplayStatics::LoadGameFromSlot(LayoutSlot, 0));
    if (!HousingSave)
    {
        HousingSave = CastChecked<USHHousingSave>(UGameplayStatics::CreateSaveGameObject(USHHousingSave::StaticClass()));
    }
    for (TActorIterator<ASHHousingItem> It(GetWorld()); It; ++It)
    {
        const FName Type = It->GetFurnitureType();
        const bool bRoot = GroupRoot(*It) == *It;
        // The mug model in the furnished cabin belongs to the original dining table.
        if ((bRoot || Type == TEXT("DiningMug")) && !It->bFixedFixture && ProductFor(Type) && !FurnitureModels.Contains(Type))
        {
            FurnitureModels.Add(Type, *It);
            FurnitureModelPoses.Add(Type, It->GetActorTransform());
        }
        if (!bRoot) { continue; }
        if (It->IsFloorCovering()) { HousingFloorCoverings.Add(*It); }
        if (It->bFixedFixture) { continue; }
        HousingItems.Add(It->GetFName(), *It);
        if (const FTransform* Saved = HousingSave->Placements.Find(It->GetFName()))
        {
            It->SetActorTransform(*Saved);
        }
    }
    for (const auto& Order : HousingSave->PurchasedItems)
    {
        SpawnPurchasedFurniture(Order.Key, Order.Value);
    }
    for (FName Id : HousingSave->StoredItems)
    {
        if (ASHHousingItem* Item = HousingItems.FindRef(Id).Get()) { SetFurnitureStored(Item, true); }
    }
    if (HousingSave->RestPoints < 0) { HousingSave->RestPoints = FMath::Max(0, HousingSave->FurnitureBudget / 1000); }
    if (!OwnsCabinSky(HousingSave->SkyTheme)) { HousingSave->SkyTheme = SHCabinSky::Themes[0].Id; }
    for (const SHCabinFinishes::FGroup& Group : SHCabinFinishes::Groups)
    {
        ApplyCabinFinish(Group.Surface);
    }
    RefreshFurnitureBonus();
}

void ASHPlayerCharacter::SHResetProgress()
{
    APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC || !PC->IsLocalController() || !HousingSave) { return; }

    USaveGame* Defaults = UGameplayStatics::CreateSaveGameObject(USHHousingSave::StaticClass());
    if (!UGameplayStatics::SaveGameToSlot(Defaults, LayoutSlot, 0))
    {
        PC->ClientMessage(SHLanguage::Text(TEXT("진행 초기화를 저장하지 못했어요.")).ToString());
        return;
    }

    // Keep the outgoing pawn's autosave from restoring the old layout during travel.
    HousingSave = nullptr;
    PointSaveElapsed = 0.0;
    SetStoryInputBlocked(true);
    PC->ClientMessage(SHLanguage::Text(TEXT("진행을 초기화했어요. 오두막을 다시 불러옵니다.")).ToString());
    const FString Map = UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName());
    UGameplayStatics::OpenLevel(this, FName(*Map));
}

FName ASHPlayerCharacter::GetCabinFinish(bool bWallpaper) const
{
    return GetCabinFinishForSurface(bWallpaper ? ESHCabinSurface::Walls : ESHCabinSurface::Floor);
}

FName ASHPlayerCharacter::GetCabinFinishForSurface(ESHCabinSurface Surface) const
{
    if (auto Field = FinishSelectionField(Surface); HousingSave && Field)
    {
        const FName Id = HousingSave.Get()->*Field;
        const FSHCabinFinish* Finish = SHCabinFinishes::Find(Id);
        if (Finish && Finish->Surface == Surface && CabinFinishMaterials.Contains(Id)) { return Id; }
    }
    for (const SHCabinFinishes::FGroup& Group : SHCabinFinishes::Groups)
    {
        if (Group.Surface == Surface) { return Group.Original; }
    }
    return NAME_None;
}

void ASHPlayerCharacter::ApplyCabinFinish(ESHCabinSurface SurfaceType)
{
    UMaterialInterface* Finish = CabinFinishMaterials.FindRef(GetCabinFinishForSurface(SurfaceType));
    for (const FFinishSurface& Surface : CabinFinishSurfaces)
    {
        UStaticMeshComponent* SurfaceMesh = Surface.Mesh.Get();
        if (SurfaceMesh && Surface.Surface == SurfaceType)
        {
            SurfaceMesh->SetMaterial(Surface.Slot, Finish ? Finish : Surface.Original.Get());
        }
    }
}

bool ASHPlayerCharacter::SetCabinFinish(FName Id)
{
    const FSHCabinFinish* Finish = SHCabinFinishes::Find(Id);
    if (!HousingSave || !Finish || (Finish->MaterialPath && !CabinFinishMaterials.Contains(Id))) { return false; }
    const auto Field = FinishSelectionField(Finish->Surface);
    if (!Field) { return false; }
    FName& Selection = HousingSave.Get()->*Field;
    if (Selection == Id) { return true; }
    const FName PreviouslySelected = Selection;
    Selection = Id;
    if (!UGameplayStatics::SaveGameToSlot(HousingSave, LayoutSlot, 0))
    {
        Selection = PreviouslySelected;
        return false;
    }
    ApplyCabinFinish(Finish->Surface);
    return true;
}

void ASHPlayerCharacter::ToggleHousing()
{
    if (bHousingOpen)
    {
        CloseHousing();
        return;
    }
    if (!CanWalk() || !IsLocallyControlled()) { return; }
    bHousingOpen = true;
}

ASHHousingItem* ASHPlayerCharacter::SpawnPurchasedFurniture(FName Id, FName Product)
{
    FActorSpawnParameters Params;
    Params.Name = Id;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ASHHousingItem* NewItem = nullptr;
    if (UStaticMesh* ProductMesh = ShopFurnitureMeshes.FindRef(Product))
    {
        if (!ShopPreviewMaterial) { return nullptr; }
        NewItem = GetWorld()->SpawnActor<ASHHousingItem>(ASHHousingItem::StaticClass(), FTransform::Identity, Params);
        if (!NewItem) { return nullptr; }
        NewItem->GetStaticMeshComponent()->SetStaticMesh(ProductMesh);
        NewItem->PlacementMaterial = ShopPreviewMaterial;
    }
    else if (ASHHousingItem* Model = FurnitureModels.FindRef(Product).Get())
    {
        NewItem = CloneCabinFurniture(Model, Product, Params);
    }
    if (!NewItem) { return nullptr; }
    NewItem->LayoutId = Product;
    if (const FTransform* Saved = HousingSave->Placements.Find(Id)) { NewItem->SetActorTransform(*Saved); }
    if (NewItem->IsFloorCovering()) { HousingFloorCoverings.Add(NewItem); }
    HousingItems.Add(Id, NewItem);
    return NewItem;
}

ASHHousingItem* ASHPlayerCharacter::CloneCabinFurniture(ASHHousingItem* Model, FName Product, const FActorSpawnParameters& Params)
{
    const FTransform& Pose = FurnitureModelPoses.FindChecked(Product);
    ASHHousingItem* NewItem = GetWorld()->SpawnActor<ASHHousingItem>(Model->GetClass(), Pose, Params);
    if (!NewItem) { return nullptr; }
    NewItem->SetActorScale3D(Pose.GetScale3D());
    NewItem->bFloorCovering = Model->IsFloorCovering();
    CopyFurnitureMesh(*Model, *NewItem);
    auto* ItemMesh = NewItem->GetStaticMeshComponent();
    if (Product == TEXT("DiningMug"))
    {
        UStaticMeshComponent* SecondMug = NewObject<UStaticMeshComponent>(NewItem);
        SecondMug->SetupAttachment(ItemMesh);
        SecondMug->SetMobility(EComponentMobility::Movable);
        SecondMug->SetStaticMesh(ItemMesh->GetStaticMesh());
        SecondMug->SetRelativeLocation(FVector(ItemMesh->GetStaticMesh()->GetBoundingBox().GetSize().X + 4.0, 0, 0));
        SecondMug->SetRelativeRotation(FRotator(0, 35, 0));
        SecondMug->SetCollisionProfileName(ItemMesh->GetCollisionProfileName());
        for (int32 Slot = 0; Slot < ItemMesh->GetNumMaterials(); ++Slot) { SecondMug->SetMaterial(Slot, ItemMesh->GetMaterial(Slot)); }
        NewItem->AddInstanceComponent(SecondMug);
        SecondMug->RegisterComponent();
    }

    TArray<AActor*> Attachments;
    Model->GetAttachedActors(Attachments);
    FActorSpawnParameters PartParams;
    PartParams.Owner = NewItem;
    PartParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    for (AActor* Part : Attachments)
    {
        AActor* NewPart = nullptr;
        if (const ASHSeat* Seat = Cast<ASHSeat>(Part))
        {
            ASHSeat* NewSeat = GetWorld()->SpawnActor<ASHSeat>(Seat->GetClass(), Pose, PartParams);
            if (NewSeat)
            {
                NewSeat->ViewAnchor->SetRelativeTransform(Seat->ViewAnchor->GetRelativeTransform());
                NewSeat->InteractionBounds->SetRelativeTransform(Seat->InteractionBounds->GetRelativeTransform());
                NewSeat->InteractionBounds->SetBoxExtent(Seat->InteractionBounds->GetUnscaledBoxExtent());
            }
            NewPart = NewSeat;
        }
        else if (const ASHHousingItem* Lamp = Cast<ASHHousingItem>(Part); Lamp && Lamp->IsFurnitureLamp())
        {
            ASHHousingItem* NewLamp = GetWorld()->SpawnActor<ASHHousingItem>(Lamp->GetClass(), Pose, PartParams);
            if (NewLamp) { CopyFurnitureMesh(*Lamp, *NewLamp); }
            NewPart = NewLamp;
        }
        else
        {
            continue;
        }
        if (!NewPart || !NewPart->AttachToActor(NewItem, FAttachmentTransformRules::KeepRelativeTransform))
        {
            if (NewPart) { NewPart->Destroy(); }
            for (AActor* Member : Members(NewItem)) { Member->Destroy(); }
            return nullptr;
        }
        NewPart->SetActorRelativeTransform(Part->GetRootComponent()->GetRelativeTransform());
        if (NewPart->IsA<ASHSeat>()) { NewItem->Tags.AddUnique(TEXT("SHSittable")); }
    }
    return NewItem;
}

void ASHPlayerCharacter::SetFurnitureStored(ASHHousingItem* Item, bool bStored)
{
    for (AActor* Part : Members(Item))
    {
        if (bStored && !StoredActorStates.Contains(Part))
        {
            if (ASHHousingItem* Fixture = Cast<ASHHousingItem>(Part))
            {
                if (ASHCabinStove* Stove = Fixture->GetStove(); Stove && Stove->IsLit()) { Stove->ToggleFire(); }
            }
            StoredActorStates.Add(Part, {Part->IsHidden(), Part->GetActorEnableCollision()});
            Part->SetActorHiddenInGame(true);
            Part->SetActorEnableCollision(false);
        }
        else if (!bStored)
        {
            FStoredActorState State;
            if (StoredActorStates.RemoveAndCopyValue(Part, State))
            {
                Part->SetActorHiddenInGame(State.bHidden);
                Part->SetActorEnableCollision(State.bCollision);
            }
        }
    }
}

int32 ASHPlayerCharacter::GetRestPoints() const { return HousingSave ? HousingSave->RestPoints : 0; }

float ASHPlayerCharacter::GetPointsPerMinute() const { return 6.0f * (1.0f + FurnitureBonusPercent / 100.0f); }

void ASHPlayerCharacter::RefreshFurnitureBonus()
{
    FurnitureBonusPercent = 0;
    for (const auto& Entry : HousingItems)
    {
        const ASHHousingItem* Item = Entry.Value.Get();
        if (!Item || HousingSave->StoredItems.Contains(Entry.Key)) { continue; }
        const FFurnitureProduct* Product = ProductFor(Item->GetFurnitureType());
        FurnitureBonusPercent += Product ? Product->Bonus : 1;
    }
}

void ASHPlayerCharacter::EarnRestPoints(float DeltaSeconds)
{
    if (!HousingSave || !IsLocallyControlled() || IsSleeping() || bCinematicBody || DeltaSeconds <= 0) { return; }
    HousingSave->FractionalPoint += DeltaSeconds * static_cast<double>(GetPointsPerMinute()) / 60.0;
    const int64 Whole = FMath::FloorToInt64(HousingSave->FractionalPoint);
    const int32 Award = static_cast<int32>(FMath::Min<int64>(MAX_int32 - HousingSave->RestPoints, Whole));
    if (Award > 0)
    {
        HousingSave->RestPoints += Award;
    }
    HousingSave->FractionalPoint -= Whole;
    PointSaveElapsed += DeltaSeconds;
    if (PointSaveElapsed >= 60.0)
    {
        PointSaveElapsed = 0;
        if (!UGameplayStatics::SaveGameToSlot(HousingSave, LayoutSlot, 0))
        {
            UE_LOG(LogTemp, Warning, TEXT("Could not checkpoint cabin points"));
        }
    }
}

FName ASHPlayerCharacter::GetCabinSky() const { return ActiveSky ? ActiveSky->Id : SHCabinSky::Themes[0].Id; }

bool ASHPlayerCharacter::OwnsCabinSky(FName Id) const
{
    const FSHCabinSky* Theme = SHCabinSky::Find(Id);
    return Theme && (Theme->Price == 0 || (HousingSave && HousingSave->PurchasedSkies.Contains(Id)));
}

bool ASHPlayerCharacter::BuyAndApplyCabinSky(FName Id)
{
    const FSHCabinSky* Theme = SHCabinSky::Find(Id);
    if (!HousingSave || !Theme) { return false; }
    if (OwnsCabinSky(Id)) { return SetCabinSky(Id); }
    if (HousingSave->RestPoints < Theme->Price) { return false; }

    HousingSave->RestPoints -= Theme->Price;
    HousingSave->PurchasedSkies.Add(Id);
    if (SetCabinSky(Id)) { return true; }
    HousingSave->PurchasedSkies.Remove(Id);
    HousingSave->RestPoints += Theme->Price;
    return false;
}

bool ASHPlayerCharacter::SetCabinSky(FName Id)
{
    if (!HousingSave || !OwnsCabinSky(Id)) { return false; }
    if (Id == GetCabinSky()) { return true; }
    const FName Previous = HousingSave->SkyTheme;
    HousingSave->SkyTheme = Id;
    if (!UGameplayStatics::SaveGameToSlot(HousingSave, LayoutSlot, 0))
    {
        HousingSave->SkyTheme = Previous;
        return false;
    }
    ApplyCabinSky();
    return true;
}

TArray<FSHFurnitureRow> ASHPlayerCharacter::GetFurnitureRows(bool bStorage) const
{
    TArray<FSHFurnitureRow> Rows;
    if (!HousingSave) { return Rows; }
    if (!bStorage)
    {
        for (const FFurnitureProduct& Product : Catalog)
        {
            if (ShopFurnitureMeshes.Contains(Product.Id) || FurnitureModels.FindRef(Product.Id).IsValid())
            {
                Rows.Add({Product.Id, Product.Label, Product.Id, Product.Price, 0, Product.Bonus});
            }
        }
        return Rows;
    }
    for (FName Id : HousingSave->StoredItems)
    {
        const ASHHousingItem* Item = HousingItems.FindRef(Id).Get();
        if (!Item) { continue; }
        const FName Type = Item->GetFurnitureType();
        // Authored sets may include attached tableware or a lamp. Keep those separate from shop furniture.
        const bool bOrder = HousingSave->PurchasedItems.Contains(Id);
        FSHFurnitureRow* Row = Rows.FindByPredicate([&](const FSHFurnitureRow& Entry) {
            return Entry.Product == Type && HousingSave->PurchasedItems.Contains(Entry.Id) == bOrder;
        });
        if (Row) { ++Row->Quantity; }
        else
        {
            FString Label = SHLanguage::Text(StorageLabel(*Item)).ToString();
            if (!bOrder && (Type == TEXT("CoffeeTable") || Type == TEXT("DiningTable") || Type == TEXT("Nightstand_L"))) { Label = FText::Format(SHLanguage::Text(TEXT("{0} 세트")), FText::FromString(Label)).ToString(); }
            const FFurnitureProduct* Product = ProductFor(Type);
            Rows.Add({Id, Label, Type, 0, 1, Product ? Product->Bonus : 1});
        }
    }
    Rows.Sort([](const FSHFurnitureRow& A, const FSHFurnitureRow& B) { return A.Label < B.Label; });
    return Rows;
}

bool ASHPlayerCharacter::HasPurchasedFurniture(FName Product) const
{
    return HousingSave && HousingSave->PurchasedItems.FindKey(Product) != nullptr;
}

FText ASHPlayerCharacter::BuyFurniture(FName Id)
{
    const FFurnitureProduct* Product = ProductFor(Id);
    if (!HousingSave || !Product) { return SHLanguage::Text(TEXT("상품을 불러올 수 없어요.")); }
    if (HousingSave->RestPoints < Product->Price) { return SHLanguage::Text(TEXT("쉼 포인트가 부족해요.")); }
    const FName Instance(*FString::Printf(TEXT("SHOrder_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
    ASHHousingItem* Item = SpawnPurchasedFurniture(Instance, Id);
    if (!Item) { return SHLanguage::Text(TEXT("가구를 준비할 수 없어요.")); }
    const bool bFirstPurchase = !HasPurchasedFurniture(Id);
    HousingSave->RestPoints -= Product->Price;
    HousingSave->PurchasedItems.Add(Instance, Id);
    HousingSave->StoredItems.Add(Instance);
    if (!UGameplayStatics::SaveGameToSlot(HousingSave, LayoutSlot, 0))
    {
        HousingSave->RestPoints += Product->Price;
        HousingSave->PurchasedItems.Remove(Instance);
        HousingSave->StoredItems.Remove(Instance);
        HousingItems.Remove(Instance);
        HousingFloorCoverings.Remove(Item);
        for (AActor* Part : Members(Item)) { Part->Destroy(); }
        return SHLanguage::Text(TEXT("구매를 저장할 수 없어요."));
    }
    SetFurnitureStored(Item, true);
    if (bFirstPurchase)
    {
        const auto* PC = Cast<APlayerController>(Controller);
        if (auto* HUD = PC ? PC->GetHUD<ASHWeatherHUD>() : nullptr) { HUD->NotifyFurnitureMemo(Id); }
    }
    return FText::Format(SHLanguage::Text(TEXT("{0} 1개를 보관함에 담았어요.")), SHLanguage::Text(Product->Label));
}

bool ASHPlayerCharacter::TakeStoredFurniture(FName Id)
{
    ASHHousingItem* Item = HousingItems.FindRef(Id).Get();
    if (!HousingSave || !HousingSave->StoredItems.Contains(Id) || !Item || SelectedItem || !IsOnFoot()) { return false; }
    BeginFurniturePreview(Item);
    if (!SelectedItem) { return false; }
    bHousingOpen = true;
    return true;
}

bool ASHPlayerCharacter::IsTakingStoredFurniture() const
{
    return SelectedItem && HousingSave && HousingSave->StoredItems.Contains(SelectedItem->GetFName());
}

void ASHPlayerCharacter::StoreSelectedFurniture()
{
    if (!bHousingOpen || !CanWalk() || !SelectedItem || !HousingSave || IsTakingStoredFurniture()) { return; }
    const FName Id = SelectedItem->GetFName();
    HousingSave->StoredItems.Add(Id);
    if (!UGameplayStatics::SaveGameToSlot(HousingSave, LayoutSlot, 0))
    {
        HousingSave->StoredItems.Remove(Id);
        return;
    }
    ASHHousingItem* Item = SelectedItem;
    CancelPlacement();
    SetFurnitureStored(Item, true);
    RefreshFurnitureBonus();
}

void ASHPlayerCharacter::CloseHousing()
{
    CancelPlacement();
    bHousingClickHeld = false;
    bHousingOpen = false;
}

void ASHPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    bHousingPrecise = false;
    CancelPlacement();
    if (HousingSave && PointSaveElapsed > 0) { UGameplayStatics::SaveGameToSlot(HousingSave, LayoutSlot, 0); }
    Super::EndPlay(EndPlayReason);
}

void ASHPlayerCharacter::BeginHousingPrecision()
{
    if (!bHousingOpen || bHousingPrecise || !bHousingHasAim || !IsValid(SelectedItem) || !IsValid(PlacementGhost)) { return; }
    APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC || !PC->IsLocalController()) { return; }
    bHousingPrecise = true;
    HousingHeightDirection = 0;
    HousingHeightRemainder = 0.0;
    PC->bShowMouseCursor = true;
    FInputModeGameAndUI Input;
    Input.SetHideCursorDuringCapture(false);
    PC->SetInputMode(Input);
}

void ASHPlayerCharacter::EndHousingPrecision()
{
    if (!bHousingPrecise) { return; }
    if (IsValid(SelectedItem) && IsValid(PlacementGhost)) { HousingRelease(); }
    bHousingPrecise = false;
    HousingDragAxis = INDEX_NONE;
    if (APlayerController* PC = Cast<APlayerController>(GetController()); PC && PC->IsLocalController())
    {
        PC->bShowMouseCursor = false;
        FInputModeGameOnly Input;
        Input.SetConsumeCaptureMouseDown(false);
        PC->SetInputMode(Input);
    }
}

void ASHPlayerCharacter::CancelPlacement()
{
    HousingDragAxis = INDEX_NONE;
    EndHousingPrecision();
    bHousingHasAim = false;
    bHousingWallBlocked = false;
    HousingHeightOffset = 0.0;
    HousingHeightDirection = 0;
    HousingHeightRemainder = 0.0;
    for (const TWeakObjectPtr<AActor>& Actor : HousingHiddenActors)
    {
        if (Actor.IsValid()) { Actor->SetActorHiddenInGame(false); }
    }
    HousingHiddenActors.Reset();
    if (PlacementGhost) { PlacementGhost->Destroy(); }
    PlacementGhost = nullptr;
    SelectedItem = nullptr;
    GhostMaterials.Reset();
    if (GhostOutline)
    {
        ViewCamera->RemoveBlendable(GhostOutline);
        GhostOutline = nullptr;
    }
    bPlacementValid = false;
}

void ASHPlayerCharacter::RotateHousingWithWheel(FKey Key)
{
    if (!bHousingOpen || HousingDragAxis != INDEX_NONE || !IsValid(SelectedItem)) { return; }
    const double Angle = FMath::DegreesToRadians(Key == EKeys::MouseScrollUp ? RotationGrid : -RotationGrid);
    SetHousingPreviewRotation(FQuat(FVector::UpVector, Angle) * PendingPlacement.GetRotation());
    UpdatePlacement();
}

void ASHPlayerCharacter::ConfirmPlacement()
{
    if (!bHousingOpen || !CanWalk() || !IsValid(SelectedItem) || !HousingSave || HousingDragAxis != INDEX_NONE) { return; }
    TickHousing(0.0f);
    if (!bPlacementValid) { return; }
    const FName ItemName = SelectedItem->GetFName();
    const FTransform Previous = SelectedItem->GetActorTransform();
    if (!Previous.Equals(PendingPlacement) && !SelectedItem->SetActorTransform(PendingPlacement))
    {
        return;
    }
    const FTransform* PreviousEntry = HousingSave->Placements.Find(ItemName);
    const TOptional<FTransform> PreviousSave = PreviousEntry ? TOptional<FTransform>(*PreviousEntry) : TOptional<FTransform>();
    HousingSave->Placements.Add(ItemName, PendingPlacement);
    const bool bWasStored = HousingSave->StoredItems.Remove(ItemName) != 0;
    if (!UGameplayStatics::SaveGameToSlot(HousingSave, LayoutSlot, 0))
    {
        SelectedItem->SetActorTransform(Previous);
        if (bWasStored) { HousingSave->StoredItems.Add(ItemName); }
        if (PreviousSave.IsSet()) { HousingSave->Placements.Add(ItemName, PreviousSave.GetValue()); }
        else { HousingSave->Placements.Remove(ItemName); }
        UE_LOG(LogTemp, Warning, TEXT("Could not save housing placement"));
        return;
    }
    ASHHousingItem* Item = SelectedItem;
    CancelPlacement();
    if (bWasStored)
    {
        SetFurnitureStored(Item, false);
        RefreshFurnitureBonus();
    }
}

void ASHPlayerCharacter::HousingPress()
{
    if (!bHousingOpen || !CanWalk() || bHousingClickHeld || HousingDragAxis != INDEX_NONE) { return; }
    bHousingClickHeld = true;
    const APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC) { return; }
    if (IsValid(SelectedItem))
    {
        if (!bHousingPrecise)
        {
            ConfirmPlacement();
            return;
        }
        FVector2D Mouse;
        if (!PC->GetMousePosition(Mouse.X, Mouse.Y)) { return; }
        const FVector Anchor = PendingPlacement.GetLocation() + FootprintCenter(GetHousingPreviewBoundsAtOrigin());
        const FHousingGizmo Gizmo = BuildGizmo(*PC, Anchor, IsPlacingFloorCovering());
        const int32 Picked = Gizmo.Pick(Mouse);
        if (Picked == INDEX_NONE) { return; }
        const FGizmoSegment& Segment = Gizmo.Segments[Picked];
        HousingDragAxis = Segment.Axis;
        HousingDragDelta = 0.0;
        HousingDragMouseStart = Mouse;
        HousingDragStartRotation = PendingPlacement.GetRotation();
        HousingDragDirection = (Segment.End - Segment.Start).GetSafeNormal();
        return;
    }

    FVector Start;
    FRotator View;
    PC->GetPlayerViewPoint(Start, View);
    const FVector End = Start + View.Vector() * SelectDistance;
    FHitResult Hit;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HousingSelect), true, this);
    GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Query);
    ASHHousingItem* Target = GroupRoot(Hit.GetActor());
    double Closest = Hit.bBlockingHit ? Hit.Distance : SelectDistance;
    // Decorative meshes can have no collision. Pick their visible bounds up to the first blocker.
    for (TActorIterator<ASHHousingItem> It(GetWorld()); It; ++It)
    {
        if (It->IsHidden()) { continue; }
        TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
        for (UStaticMeshComponent* Piece : Meshes)
        {
            if (!Piece->GetStaticMesh() || !Piece->IsVisible()) { continue; }
            const FTransform& World = Piece->GetComponentTransform();
            const FVector LocalStart = World.InverseTransformPosition(Start);
            const FVector LocalEnd = World.InverseTransformPosition(End);
            FVector Point, Normal;
            float Time;
            if (FMath::LineExtentBoxIntersection(Piece->GetStaticMesh()->GetBoundingBox(), LocalStart,
                LocalEnd, FVector::ZeroVector, Point, Normal, Time) && Time * SelectDistance < Closest)
            {
                Closest = Time * SelectDistance;
                Target = GroupRoot(*It);
            }
        }
    }
    if (!Target || Target->IsHidden() || Target->bFixedFixture) { return; }
    if (CrossesHousingBarrier(Start, Start + View.Vector() * Closest)) { return; }
    BeginFurniturePreview(Target);
}

void ASHPlayerCharacter::BeginFurniturePreview(ASHHousingItem* Target)
{
    UMaterialInterface* Material = PlacementFillMaterial ? PlacementFillMaterial.Get() : Target->PlacementMaterial.Get();
    if (!Material) { return; }
    PlacementGhost = GetWorld()->SpawnActor<AActor>();
    if (!PlacementGhost) { return; }
    SelectedItem = Target;
    PendingPlacement = Target->GetActorTransform();
    USceneComponent* Root = NewObject<USceneComponent>(PlacementGhost);
    PlacementGhost->SetRootComponent(Root);
    Root->RegisterComponent();
    PlacementGhost->SetActorTransform(PendingPlacement);
    PlacementPreviewStartTime = GetWorld()->GetTimeSeconds();
    TMap<UMaterialInterface*, UMaterialInstanceDynamic*> PreviewByMaterial;
    if (PlacementOutlineMaterial && ViewCamera)
    {
        GhostOutline = UMaterialInstanceDynamic::Create(PlacementOutlineMaterial, this);
        ViewCamera->AddOrUpdateBlendable(GhostOutline, 1.0f);
    }
    const TArray<AActor*> Parts = Members(Target);
    for (AActor* Part : Parts)
    {
        const FStoredActorState* Stored = StoredActorStates.Find(Part);
        if (Stored ? Stored->bHidden : Part->IsHidden()) { continue; }
        TInlineComponentArray<UStaticMeshComponent*> Meshes(Part);
        for (UStaticMeshComponent* Source : Meshes)
        {
            if (!Source->GetStaticMesh() || !Source->IsVisible() || Source->bHiddenInGame) { continue; }
            UStaticMeshComponent* Copy = NewObject<UStaticMeshComponent>(PlacementGhost);
            Copy->SetupAttachment(Root);
            Copy->bDisallowNanite = true;
            Copy->SetStaticMesh(Source->GetStaticMesh());
            Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Copy->SetCastShadow(false);
            Copy->SetRenderCustomDepth(GhostOutline != nullptr);
            Copy->SetCustomDepthStencilValue(PlacementStencil);
            Copy->SetRelativeTransform(Source->GetComponentTransform().GetRelativeTransform(Root->GetComponentTransform()));
            for (int32 Slot = 0; Slot < Copy->GetNumMaterials(); ++Slot)
            {
                UMaterialInterface* Original = Source->GetMaterial(Slot);
                UMaterialInstanceDynamic*& Preview = PreviewByMaterial.FindOrAdd(Original);
                if (!Preview)
                {
                    Preview = UMaterialInstanceDynamic::Create(Material, PlacementGhost);
                    if (Original && PlacementFillMaterial) { CopyPlacementAlbedo(*Original, *Preview); }
                    GhostMaterials.Add(Preview);
                }
                Copy->SetMaterial(Slot, Preview);
            }
            Copy->RegisterComponent();
        }
    }
    if (GhostMaterials.IsEmpty())
    {
        CancelPlacement();
        return;
    }
    if (Target->IsFloorCovering())
    {
        PendingPlacement.SetRotation(FRotator(0.0, PendingPlacement.Rotator().Yaw, 0.0).Quaternion());
        SnapCoveringToFloor(PendingPlacement);
    }
    if (IsTakingStoredFurniture())
    {
        FVector Start;
        auto HasClearStart = [&](bool bAimDown)
        {
            if (!GetHousingAimPosition(Start, bAimDown)) { return false; }
            FTransform Candidate = PendingPlacement;
            Candidate.SetLocation(Start);
            return GetHousingWallTravelFraction(Candidate, FVector::ZeroVector) >= 1.0;
        };
        if (!HasClearStart(false) && !HasClearStart(true))
        {
            CancelPlacement();
            return;
        }
        PendingPlacement.SetLocation(Start);
    }
    for (AActor* Part : Parts)
    {
        if (Part->IsHidden() || StoredActorStates.Contains(Part)) { continue; }
        HousingHiddenActors.Add(Part);
        Part->SetActorHiddenInGame(true);
    }
    TickHousing(0.0f);
}

void ASHPlayerCharacter::HousingRelease()
{
    bHousingClickHeld = false;
    if (HousingDragAxis == INDEX_NONE) { return; }
    TickHousing(0.0f);
    HousingDragAxis = INDEX_NONE;
}

bool ASHPlayerCharacter::CrossesHousingBarrier(const FVector& Start, const FVector& End) const
{
    const FBox Path(Start.ComponentMin(End), Start.ComponentMax(End));
    for (const TWeakObjectPtr<UStaticMeshComponent>& Ref : HousingBarriers)
    {
        const UStaticMeshComponent* Panel = Ref.Get();
        if (!Panel || !Path.Intersect(Panel->Bounds.GetBox())) { continue; }
        const FTransform& Pose = Panel->GetComponentTransform();
        const FVector LocalStart = Pose.InverseTransformPosition(Start);
        const FVector LocalEnd = Pose.InverseTransformPosition(End);
        if (FMath::LineBoxIntersection(Panel->GetStaticMesh()->GetBoundingBox(), LocalStart, LocalEnd, LocalEnd - LocalStart))
        {
            return true;
        }
    }
    return false;
}

double ASHPlayerCharacter::GetHousingWallTravelFraction(const FTransform& Start, const FVector& Movement) const
{
    double Fraction = 1.0;
    TInlineComponentArray<UStaticMeshComponent*> Meshes(PlacementGhost);
    for (const UStaticMeshComponent* Piece : Meshes)
    {
        const FTransform Pose = Piece->GetRelativeTransform() * Start;
        const FBox Bounds = Piece->GetStaticMesh()->GetBoundingBox().TransformBy(Pose);
        const FBox Path = (Bounds + Bounds.ShiftBy(Movement)).ExpandBy(WallClearance);
        const auto Moving = MeshBox(*Piece, Pose);
        for (const TWeakObjectPtr<UStaticMeshComponent>& Ref : HousingBarriers)
        {
            const UStaticMeshComponent* Panel = Ref.Get();
            if (!Panel || !Panel->GetStaticMesh() || !Path.Intersect(Panel->Bounds.GetBox())) { continue; }
            const auto Wall = MeshBox(*Panel);
            if (!Movement.IsNearlyZero() && Moving.Intersects(Wall))
            {
                // Placements saved before wall checks can start inside a wall.
                auto Destination = Moving;
                Destination.Frame.Origin += Movement;
                if (!Destination.Intersects(Wall)) { continue; }
            }
            Fraction = FMath::Min(Fraction, FirstWallContact(Moving, Wall, Movement));
        }
        if (Fraction <= 0.0) { break; }
    }
    return Fraction;
}

bool ASHPlayerCharacter::GetHousingAimPosition(FVector& Position, bool bAimDown) const
{
    const APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC) { return false; }
    FVector Start;
    FRotator View;
    PC->GetPlayerViewPoint(Start, View);
    const FVector Direction = bAimDown ? FRotator(-45.0, View.Yaw, 0.0).Vector() : View.Vector();
    if (Direction.Z >= -UE_DOUBLE_SMALL_NUMBER) { return false; }

    const bool bCovering = IsPlacingFloorCovering();
    double Closest = SelectDistance;
    bool bFound = false;
    if (!bCovering)
    {
        FCollisionQueryParams Query(SCENE_QUERY_STAT(HousingAim), true, this);
        Query.AddIgnoredActors(Members(SelectedItem));
        for (const TWeakObjectPtr<ASHHousingItem>& Covering : HousingFloorCoverings)
        {
            if (Covering.IsValid()) { Query.AddIgnoredActor(Covering.Get()); }
        }
        FHitResult Hit;
        const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Start, Start + Direction * SelectDistance,
            ECC_Visibility, Query);
        if (bHit) { Closest = Hit.Distance + 2.0; }
        const ASHHousingItem* Support = bHit ? Cast<ASHHousingItem>(Hit.GetActor()) : nullptr;
        if (SelectedItem->LayoutId == TEXT("DiningMug") && Support && Hit.ImpactNormal.Z > 0.95f &&
            (Support->GetFurnitureType() == TEXT("DiningTable") || Support->GetFurnitureType() == TEXT("CoffeeTable") ||
             Support->GetFurnitureType() == TEXT("Nightstand_L")))
        {
            Closest = Hit.Distance;
            bFound = true;
        }
    }
    for (const FBox& Floor : HousingFloorBounds)
    {
        const double Distance = (Floor.Max.Z - Start.Z) / Direction.Z;
        if (Distance < 0.0 || Distance > Closest) { continue; }
        const FVector Candidate = Start + Direction * Distance;
        if (!Floor.IsInsideOrOnXY(Candidate)) { continue; }
        Closest = Distance;
        bFound = true;
    }
    if (!bFound) { return false; }
    const FVector Point = Start + Direction * Closest;
    if (CrossesHousingBarrier(Start, Point)) { return false; }

    const FBox PreviewAtOrigin = GetHousingPreviewBoundsAtOrigin();
    if (!PreviewAtOrigin.IsValid) { return false; }
    Position = Point - FootprintCenter(PreviewAtOrigin);
    if (bCovering)
    {
        FTransform Pose = PendingPlacement;
        Pose.SetLocation(Position);
        if (!SnapCoveringToFloor(Pose)) { return false; }
        Position = Pose.GetLocation();
    }
    else { Position.Z += HousingHeightOffset; }
    return true;
}

bool ASHPlayerCharacter::IsPlacingFloorCovering() const
{
    return IsValid(SelectedItem) && SelectedItem->IsFloorCovering();
}

bool ASHPlayerCharacter::SnapCoveringToFloor(FTransform& Pose) const
{
    FBox Footprint(ForceInit);
    TArray<UE::Geometry::FOrientedBox3d, TInlineAllocator<4>> Pieces;
    TInlineComponentArray<UStaticMeshComponent*> Meshes(PlacementGhost);
    for (const UStaticMeshComponent* Piece : Meshes)
    {
        const FTransform PiecePose = Piece->GetRelativeTransform() * Pose;
        Footprint += Piece->GetStaticMesh()->GetBoundingBox().TransformBy(PiecePose);
        Pieces.Add(MeshBox(*Piece, PiecePose));
    }

    auto Overlaps = [&Pieces](const UE::Geometry::FOrientedBox3d& Support)
    {
        return Pieces.ContainsByPredicate([&Support](const auto& Piece) { return OverlapsFootprint(Piece, Support); });
    };
    double SupportZ = -TNumericLimits<double>::Max();
    for (const FBox& Floor : HousingFloorBounds)
    {
        if (Footprint.IntersectXY(Floor) &&
            Overlaps({UE::Geometry::FFrame3d(Floor.GetCenter()), Floor.GetExtent()}))
        {
            SupportZ = FMath::Max(SupportZ, Floor.Max.Z - FloorBoundsPadding);
        }
    }
    if (SupportZ == -TNumericLimits<double>::Max()) { return false; }

    TArray<FBox, TInlineAllocator<8>> CoveringLayers;
    for (const TWeakObjectPtr<ASHHousingItem>& Ref : HousingFloorCoverings)
    {
        ASHHousingItem* Covering = Ref.Get();
        if (!Covering || Covering == SelectedItem || Covering->IsHidden()) { continue; }
        FBox Layer(ForceInit);
        for (const AActor* Part : Members(Covering))
        {
            if (Part->IsHidden()) { continue; }
            TInlineComponentArray<UStaticMeshComponent*> Supports(Part);
            for (const UStaticMeshComponent* Support : Supports)
            {
                if (Support->GetStaticMesh() && Support->IsVisible() && !Support->bHiddenInGame &&
                    Footprint.IntersectXY(Support->Bounds.GetBox()) && Overlaps(MeshBox(*Support)))
                {
                    Layer += Support->Bounds.GetBox();
                }
            }
        }
        if (Layer.IsValid) { CoveringLayers.Add(Layer); }
    }
    // A saved covering floating above the floor cannot support a new layer.
    CoveringLayers.Sort([](const FBox& A, const FBox& B) { return A.Min.Z < B.Min.Z; });
    for (const FBox& Layer : CoveringLayers)
    {
        if (Layer.Min.Z > SupportZ + FloorCoveringContact) { break; }
        SupportZ = FMath::Max(SupportZ, Layer.Max.Z);
    }
    Pose.AddToTranslation(FVector(0.0, 0.0, SupportZ + FloorCoveringClearance - Footprint.Min.Z));
    return true;
}

FBox ASHPlayerCharacter::GetHousingPreviewBoundsAtOrigin() const
{
    FBox Bounds(ForceInit);
    const FTransform Origin(PendingPlacement.GetRotation(), FVector::ZeroVector, PendingPlacement.GetScale3D());
    TInlineComponentArray<UStaticMeshComponent*> Meshes(PlacementGhost);
    for (const UStaticMeshComponent* Piece : Meshes)
    {
        Bounds += Piece->GetStaticMesh()->GetBoundingBox().TransformBy(Piece->GetRelativeTransform() * Origin);
    }
    return Bounds;
}

void ASHPlayerCharacter::SetHousingPreviewRotation(const FQuat& Rotation)
{
    const FTransform Previous = PendingPlacement;
    const FQuat StartRotation = Previous.GetRotation();
    if (StartRotation.Equals(Rotation)) { return; }
    const FVector Anchor = Previous.GetLocation() + FootprintCenter(GetHousingPreviewBoundsAtOrigin());
    const double Degrees = FMath::RadiansToDegrees(StartRotation.AngularDistance(Rotation));
    const int32 Steps = FMath::Max(1, FMath::CeilToInt(Degrees / (RotationGrid * 0.5)));
    for (int32 Step = 1; Step <= Steps; ++Step)
    {
        PendingPlacement.SetRotation(FQuat::Slerp(StartRotation, Rotation, static_cast<double>(Step) / Steps));
        PendingPlacement.SetLocation(Anchor - FootprintCenter(GetHousingPreviewBoundsAtOrigin()));
        if ((IsPlacingFloorCovering() && !SnapCoveringToFloor(PendingPlacement)) ||
            GetHousingWallTravelFraction(PendingPlacement, FVector::ZeroVector) < 1.0)
        {
            PendingPlacement = Previous;
            bHousingWallBlocked = true;
            return;
        }
    }
    bHousingWallBlocked = false;
}

void ASHPlayerCharacter::TickHousing(float DeltaSeconds)
{
    const APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC) { return; }

    if (!IsValid(SelectedItem) || !IsValid(PlacementGhost))
    {
        if (PlacementGhost || SelectedItem) { CancelPlacement(); }
        return;
    }

    if (HousingDragAxis != INDEX_NONE)
    {
        FVector2D Mouse;
        if (PC->GetMousePosition(Mouse.X, Mouse.Y))
        {
            const double Radians = FVector2D::DotProduct(Mouse - HousingDragMouseStart, HousingDragDirection) / RingSize;
            const FVector& Axis = Axes[HousingDragAxis];
            HousingDragDelta = FMath::GridSnap(FMath::RadiansToDegrees(Radians), RotationGrid);
            SetHousingPreviewRotation(FQuat(Axis, FMath::DegreesToRadians(HousingDragDelta)) * HousingDragStartRotation);
        }
        if (!PC->IsInputKeyDown(EKeys::LeftMouseButton)) { HousingDragAxis = INDEX_NONE; }
    }
    else if (!bHousingPrecise)
    {
        if (!IsPlacingFloorCovering())
        {
            const int32 Up = PC->IsInputKeyDown(EKeys::SpaceBar) ? 1 : 0;
            const int32 Down = (PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift)) ? 1 : 0;
            const int32 HeightDirection = Up - Down;
            if (HousingHeightDirection != HeightDirection)
            {
                HousingHeightDirection = HeightDirection;
                HousingHeightRemainder = 0.0;
                HousingHeightOffset += HeightDirection * MoveGrid;
            }
            else if (HeightDirection != 0)
            {
                HousingHeightRemainder += HousingLiftSpeed * DeltaSeconds;
                const double Distance = FMath::FloorToDouble(HousingHeightRemainder / MoveGrid) * MoveGrid;
                HousingHeightRemainder -= Distance;
                HousingHeightOffset += HeightDirection * Distance;
            }
        }
        FVector Aim;
        bHousingHasAim = GetHousingAimPosition(Aim);
        if (bHousingHasAim)
        {
            const FVector Movement = Aim - PendingPlacement.GetLocation();
            const double Fraction = GetHousingWallTravelFraction(PendingPlacement, Movement);
            PendingPlacement.AddToTranslation(Movement * Fraction);
            bHousingWallBlocked = Fraction < 1.0;
        }
    }
    UpdatePlacement();
}

void ASHPlayerCharacter::DrawHousingGizmo(AHUD& HUD) const
{
    const APlayerController* PC = Cast<APlayerController>(GetController());
    if (!bHousingPrecise || !IsValid(SelectedItem) || !PC) { return; }
    const FVector Anchor = PendingPlacement.GetLocation() + FootprintCenter(GetHousingPreviewBoundsAtOrigin());
    const FHousingGizmo Gizmo = BuildGizmo(*PC, Anchor, IsPlacingFloorCovering());
    if (Gizmo.Segments.IsEmpty()) { return; }
    FVector2D Mouse;
    const int32 Hover = PC->GetMousePosition(Mouse.X, Mouse.Y) ? Gizmo.Pick(Mouse) : INDEX_NONE;
    const int32 Active = HousingDragAxis != INDEX_NONE ? HousingDragAxis :
        (Hover != INDEX_NONE ? Gizmo.Segments[Hover].Axis : INDEX_NONE);
    for (const bool bBack : {true, false})
    {
        for (const FGizmoSegment& Segment : Gizmo.Segments)
        {
            if (Segment.bBack != bBack) { continue; }
            const bool bActive = Segment.Axis == Active;
            FLinearColor Color = bActive ? FLinearColor::Yellow : AxisColors[Segment.Axis];
            if (bBack)
            {
                Color *= 0.42f;
                Color.A = 1.0f;
            }
            HUD.DrawLine(Segment.Start.X, Segment.Start.Y, Segment.End.X, Segment.End.Y, Color,
                bBack ? 2.0f : (bActive ? 4.0f : 3.0f));
        }
    }
    if (HousingDragAxis != INDEX_NONE)
    {
        const FString Delta = FString::Printf(TEXT("%+.0f°"), HousingDragDelta);
        HUD.DrawText(Delta, FLinearColor::White, Gizmo.Center.X + 12.0, Gizmo.Center.Y + 12.0);
    }
}

void ASHPlayerCharacter::UpdatePlacement()
{
    if (!IsValid(SelectedItem) || !IsValid(PlacementGhost)) { return; }
    PlacementGhost->SetActorTransform(PendingPlacement);
    bPlacementValid = bHousingHasAim && !bHousingWallBlocked && CheckPlacement();
    const FLinearColor Fill = bPlacementValid ? FLinearColor(0.12f, 0.44f, 0.24f) : FLinearColor(0.61f, 0.130f, 0.10f);
    const float Phase = FMath::Fmod(GetWorld()->GetTimeSeconds() - PlacementPreviewStartTime, 4.8);
    const float Reveal = 0.68f * FMath::SmoothStep(0.8f, 1.9f, Phase) * (1.0f - FMath::SmoothStep(2.7f, 4.1f, Phase));
    for (UMaterialInstanceDynamic* Preview : GhostMaterials)
    {
        Preview->SetVectorParameterValue(PlacementFillTint, Fill);
        Preview->SetScalarParameterValue(PlacementTextureReveal, Reveal);
    }
    if (GhostOutline)
    {
        GhostOutline->SetVectorParameterValue(PlacementOutlineTint,
            bPlacementValid ? FLinearColor(0.58f, 0.94f, 0.34f) : FLinearColor(0.99f, 0.37f, 0.28f));
    }
}

bool ASHPlayerCharacter::CheckPlacement() const
{
    const bool bCovering = IsPlacingFloorCovering();
    FVector Eye;
    FRotator View;
    const APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC) { return false; }
    PC->GetPlayerViewPoint(Eye, View);
    const FVector Anchor = PendingPlacement.GetLocation() + FootprintCenter(GetHousingPreviewBoundsAtOrigin());
    if (CrossesHousingBarrier(Eye, Anchor)) { return false; }
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HousingPlacement), false);
    Query.AddIgnoredActors(Members(SelectedItem));
    TInlineComponentArray<UStaticMeshComponent*> Meshes(PlacementGhost);
    for (const UStaticMeshComponent* Piece : Meshes)
    {
        const FBox Box = Piece->GetStaticMesh()->GetBoundingBox();
        const FTransform& Transform = Piece->GetComponentTransform();
        const FVector Center = Transform.TransformPosition(Box.GetCenter());
        const FVector Extent = (Box.GetExtent() * Transform.GetScale3D().GetAbs() - FVector(1.0)).ComponentMax(FVector(0.25));
        const FBox Bounds = Piece->Bounds.GetBox();
        const auto PieceBox = MeshBox(*Piece);
        for (const TWeakObjectPtr<UStaticMeshComponent>& Ref : HousingBarriers)
        {
            const UStaticMeshComponent* Wall = Ref.Get();
            if (Wall && Bounds.Intersect(Wall->Bounds.GetBox()) && PieceBox.Intersects(MeshBox(*Wall))) { return false; }
        }
        for (const double X : {Bounds.Min.X, Bounds.Max.X})
        {
            for (const double Y : {Bounds.Min.Y, Bounds.Max.Y})
            {
                const FVector Bottom(X, Y, Bounds.Min.Z);
                const FBox* Floor = HousingFloorBounds.FindByPredicate([&](const FBox& Candidate)
                    { return Candidate.IsInsideOrOnXY(Bottom) && Bottom.Z >= Candidate.Max.Z - 3.0; });
                if (!Floor || (Bottom.Z > Floor->Max.Z + 1.0 &&
                    CrossesHousingBarrier(FVector(X, Y, Floor->Max.Z + 0.5), Bottom)))
                {
                    return false;
                }
            }
        }
        // Floor coverings already have floor support and wall checks. Feet and furniture may overlap them.
        if (bCovering) { continue; }
        TArray<FOverlapResult> Hits;
        GetWorld()->OverlapMultiByObjectType(Hits, Center, Transform.GetRotation(), FCollisionObjectQueryParams::AllObjects,
            FCollisionShape::MakeBox(Extent), Query);
        for (const FOverlapResult& Overlap : Hits)
        {
            UPrimitiveComponent* Other = Overlap.GetComponent();
            AActor* Actor = Overlap.GetActor();
            const ASHHousingItem* OtherItem = GroupRoot(Actor);
            if (!Other || !Actor || Actor->ActorHasTag(HousingFloorTag) || (OtherItem && OtherItem->IsFloorCovering()))
            {
                continue;
            }
            if (Other->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block || Cast<ASHHousingItem>(Actor))
            {
                return false;
            }
        }
        // Some props have no physics shapes at all.
        for (TActorIterator<ASHHousingItem> It(GetWorld()); It; ++It)
        {
            const ASHHousingItem* OtherItem = GroupRoot(*It);
            if (It->IsHidden() || OtherItem == SelectedItem || (OtherItem && OtherItem->IsFloorCovering())) { continue; }
            TInlineComponentArray<UStaticMeshComponent*> Others(*It);
            for (UStaticMeshComponent* Other : Others)
            {
                if (!Other->GetStaticMesh() || !Other->IsVisible()) { continue; }
                if (Bounds.Intersect(Other->Bounds.GetBox()) &&
                    Bounds.Overlap(Other->Bounds.GetBox()).GetSize().GetMin() > 1.0)
                {
                    return false;
                }
            }
        }
    }
    return !Meshes.IsEmpty();
}
