#include "ObeliskTextComponent.h"
#include "ObeliskSubsystem.h"
#include "Engine/World.h"

UObeliskTextComponent::UObeliskTextComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UObeliskTextComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UWorld* World = GetWorld())
	{
		if (UObeliskSubsystem* Subsystem = World->GetSubsystem<UObeliskSubsystem>())
		{
			Subsystem->RegisterTextComponent(this);
		}
	}
}

void UObeliskTextComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UObeliskSubsystem* Subsystem = World->GetSubsystem<UObeliskSubsystem>())
		{
			Subsystem->UnregisterTextComponent(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void UObeliskTextComponent::OnBlendTUpdated(float BlendT, EObeliskMode Mode)
{
	if (bDisplayBlendT)
	{
		PushText(FText::FromString(FString::Printf(TEXT("%.2f"), BlendT)));
		return;
	}

	PushText(ResolveText(BlendT, Mode));
}

FText UObeliskTextComponent::ResolveText(float BlendT, EObeliskMode Mode) const
{
	switch (Mode)
	{
	case EObeliskMode::Default:
		return DefaultText;

	case EObeliskMode::Translate:
	{
		// Pick the greatest key at or below BlendT, with later entries winning ties.
		const FObeliskTextKey* Active = nullptr;
		for (const FObeliskTextKey& Key : TranslateKeys)
		{
			if (Key.BlendT <= BlendT && (!Active || Key.BlendT >= Active->BlendT))
			{
				Active = &Key;
			}
		}
		return Active ? Active->Text : FText::GetEmpty();
	}

	default:
		return FText::GetEmpty();
	}
}

#if WITH_EDITOR
void UObeliskTextComponent::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	// Re-sort only when a key's BlendT is set so a new row stays put until it has a value.
	if (PropertyChangedEvent.GetMemberPropertyName() == GET_MEMBER_NAME_CHECKED(UObeliskTextComponent, TranslateKeys)
		&& PropertyChangedEvent.GetPropertyName() == GET_MEMBER_NAME_CHECKED(FObeliskTextKey, BlendT))
	{
		TranslateKeys.StableSort([](const FObeliskTextKey& A, const FObeliskTextKey& B)
		{
			return A.BlendT < B.BlendT;
		});
	}
}
#endif
