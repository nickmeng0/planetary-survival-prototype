#include "ObeliskWorldTextComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Font.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Kismet/KismetMathLibrary.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"

UObeliskWorldTextComponent::UObeliskWorldTextComponent()
{
	// Turn tick back on for TickBillboard.
	PrimaryComponentTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UMaterialParameterCollection> PlanetMPCFinder(
		TEXT("/Game/GameComponents/LandscapeMaterial/MPC_Planet.MPC_Planet"));
	if (PlanetMPCFinder.Succeeded())
	{
		PlanetMPC = PlanetMPCFinder.Object;
	}

}

void UObeliskWorldTextComponent::OnRegister()
{
	Super::OnRegister();

	// Remove TextRender components saved by previous version of this class.
	TArray<UObject*> LegacyChildren;
	GetObjectsWithOuter(this, LegacyChildren, /*bIncludeNestedObjects=*/false);
	for (UObject* Child : LegacyChildren)
	{
		if (UTextRenderComponent* Legacy = Cast<UTextRenderComponent>(Child))
		{
			Legacy->DestroyComponent();
		}
	}

	AActor* Owner = GetOwner();
	if (!TextRender && Owner && GetWorld())
	{
		TextRender = NewObject<UTextRenderComponent>(Owner, NAME_None, RF_Transient | RF_TextExportTransient | RF_DuplicateTransient);
		TextRender->SetupAttachment(this);
		TextRender->SetMobility(EComponentMobility::Movable);
		TextRender->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		TextRender->CreationMethod = CreationMethod;
		TextRender->RegisterComponentWithWorld(GetWorld());
	}

	RefreshEditorPreviewText();
	ApplyTextRenderSettings();

	SetComponentTickEnabled(Orientation == EObeliskTextOrientation::Billboard);
}

void UObeliskWorldTextComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	if (TextRender)
	{
		TextRender->DestroyComponent();
		TextRender = nullptr;
	}

	Super::OnComponentDestroyed(bDestroyingHierarchy);
}

#if WITH_EDITOR
void UObeliskWorldTextComponent::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	RefreshEditorPreviewText();
	ApplyTextRenderSettings();
	SetComponentTickEnabled(Orientation == EObeliskTextOrientation::Billboard);
}
#endif

void UObeliskWorldTextComponent::RefreshEditorPreviewText()
{
	const UWorld* World = GetWorld();
	if (World && !World->IsGameWorld())
	{
		CurrentText = DefaultText.IsEmpty() ? FText::FromString(TEXT("Text")) : DefaultText;
	}
}

void UObeliskWorldTextComponent::ApplyTextRenderSettings()
{
	if (!TextRender)
	{
		return;
	}

	if (Font)
	{
		TextRender->SetFont(Font);
	}
	if (TextMaterial)
	{
		TextRender->SetTextMaterial(TextMaterial);
	}
	TextRender->SetHorizontalAlignment(HorizontalAlignment);
	TextRender->SetVerticalAlignment(VerticalAlignment);
	TextRender->SetWorldSize(WorldSize);
	TextRender->SetTextRenderColor(TextRenderColor);
	TextRender->SetText(CurrentText);
}

void UObeliskWorldTextComponent::PushText(const FText& Text)
{
	// Only update TextRender when the text changes since SetText rebuilds the render proxy
	// and this is already called every evaluated frame.
	if (Text.IdenticalTo(CurrentText) || Text.EqualTo(CurrentText))
	{
		return;
	}

	CurrentText = Text;
	if (TextRender)
	{
		TextRender->SetText(CurrentText);
	}
}

void UObeliskWorldTextComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	TickBillboard();
}

void UObeliskWorldTextComponent::TickBillboard()
{
	if (Orientation != EObeliskTextOrientation::Billboard)
	{
		return;
	}

	// Skip work while not rendered, but keep ticking so it resumes when visible.
	if (!TextRender || !TextRender->WasRecentlyRendered())
	{
		return;
	}

	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return;
	}

	FVector CameraLocation;
	FRotator CameraRotation;
	PC->GetPlayerViewPoint(CameraLocation, CameraRotation);

	const FVector ToCamera = CameraLocation - GetComponentLocation();
	if (ToCamera.IsNearlyZero())
	{
		return;
	}

	// Use planet up as the roll reference.
	const FVector PlanetUp = GetPlanetUp();
	if (PlanetUp.IsNearlyZero())
	{
		// PlanetCenter can't be read, skip.
		return;
	}

	SetWorldRotation(UKismetMathLibrary::MakeRotFromXZ(ToCamera.GetSafeNormal(), PlanetUp));
}

FVector UObeliskWorldTextComponent::GetPlanetUp() const
{
	if (PlanetMPC)
	{
		if (const UWorld* World = GetWorld())
		{
			if (UMaterialParameterCollectionInstance* MPCI = World->GetParameterCollectionInstance(PlanetMPC))
			{
				FLinearColor PlanetCenter;
				if (MPCI->GetVectorParameterValue(PlanetCenterParamName, PlanetCenter))
				{
					const FVector ToUp = GetComponentLocation() - FVector(PlanetCenter);
					if (!ToUp.IsNearlyZero())
					{
						return ToUp.GetSafeNormal();
					}
				}
			}
		}
	}

	return FVector::ZeroVector;
}
