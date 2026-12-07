#include "ObeliskSubsystem.h"
#include "Obelisk.h"
#include "ObeliskTextComponent.h"
#include "PlanetMathLibrary.h"
#include "Engine/World.h"

void UObeliskSubsystem::SetMode(EObeliskMode NewMode)
{
	if (NewMode == Mode)
	{
		return;
	}

	Mode = NewMode;

	// Retarget so handlers see IsReversing() as true.
	if (AObelisk* ObeliskPtr = Obelisk.Get())
	{
		ObeliskPtr->NotifyModeChanged(Mode);
	}

	EvaluateAllTextComponents();

	OnObeliskModeChanged.Broadcast(Mode);
}

void UObeliskSubsystem::ToggleMode()
{
	switch (Mode)
	{
	case EObeliskMode::Default:
		SetMode(EObeliskMode::Translate);
		break;
	case EObeliskMode::Translate:
		SetMode(EObeliskMode::Default);
		break;
	default:
		UE_LOG(LogObelisk, Warning, TEXT("UObeliskSubsystem::ToggleMode has no defined toggle target for the current mode (%d) -- add a case here when a new EObeliskMode value is introduced. Falling back to Default."), static_cast<int32>(Mode));
		SetMode(EObeliskMode::Default);
		break;
	}
}

bool UObeliskSubsystem::IsReversing() const
{
	const AObelisk* ObeliskPtr = Obelisk.Get();
	return ObeliskPtr && ObeliskPtr->IsReversing();
}

float UObeliskSubsystem::GetBlendTAtLocation(FVector WorldLocation) const
{
	const AObelisk* ObeliskPtr = Obelisk.Get();
	if (!ObeliskPtr)
	{
		return 0.5f;
	}

	return UPlanetMathLibrary::GetBlendT(WorldLocation, ObeliskPtr->GetActorLocation(), ObeliskPtr->GetPlanetCenter());
}

void UObeliskSubsystem::RegisterObelisk(AObelisk* InObelisk)
{
	if (!InObelisk)
	{
		return;
	}

	AObelisk* ExistingObelisk = Obelisk.Get();
	if (ExistingObelisk && ExistingObelisk != InObelisk)
	{
		UE_LOG(LogObelisk, Error, TEXT("A second AObelisk ('%s') tried to register while '%s' is already registered -- ignoring the second one. Only one obelisk per world is supported."), *InObelisk->GetName(), *ExistingObelisk->GetName());
		return;
	}

	Obelisk = InObelisk;
}

void UObeliskSubsystem::UnregisterObelisk(AObelisk* InObelisk)
{
	if (Obelisk.Get() == InObelisk)
	{
		Obelisk.Reset();
	}
}

void UObeliskSubsystem::RegisterTextComponent(UObeliskTextComponent* Component)
{
	if (!Component)
	{
		return;
	}

	const TWeakObjectPtr<UObeliskTextComponent> WeakComponent(Component);
	if (TextComponents.Contains(WeakComponent))
	{
		return;
	}

	TextComponents.Add(WeakComponent);
	if (Component->bDisplayBlendT)
	{
		++NumDisplayBlendTRegistrations;
	}

	EvaluateTextComponent(*Component);
}

void UObeliskSubsystem::UnregisterTextComponent(UObeliskTextComponent* Component)
{
	if (Component && Component->bDisplayBlendT)
	{
		--NumDisplayBlendTRegistrations;
	}

	TextComponents.RemoveAll([Component](const TWeakObjectPtr<UObeliskTextComponent>& Weak)
	{
		UObeliskTextComponent* Resolved = Weak.Get();
		return Resolved == nullptr || Resolved == Component;
	});
}

void UObeliskSubsystem::UpdateTextComponents()
{
	if (Mode != EObeliskMode::Translate && NumDisplayBlendTRegistrations == 0)
	{
		return;
	}

	if (!Obelisk.IsValid())
	{
		return;
	}

	EvaluateAllTextComponents();
}

void UObeliskSubsystem::EvaluateAllTextComponents()
{
	for (int32 Index = TextComponents.Num() - 1; Index >= 0; --Index)
	{
		UObeliskTextComponent* Component = TextComponents[Index].Get();
		if (!Component)
		{
			TextComponents.RemoveAtSwap(Index);
			continue;
		}

		EvaluateTextComponent(*Component);
	}
}

void UObeliskSubsystem::EvaluateTextComponent(UObeliskTextComponent& Component)
{
	// Sample at component's own location, not the owning actor's.
	const float BlendT = GetBlendTAtLocation(Component.GetComponentLocation());
	Component.OnBlendTUpdated(BlendT, Mode);
}

void UObeliskSubsystem::Deinitialize()
{
	Obelisk.Reset();
	TextComponents.Reset();
	NumDisplayBlendTRegistrations = 0;

	Super::Deinitialize();
}
