#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "ObeliskMode.h"
#include "ObeliskTextComponent.generated.h"

// Holds one authored BlendT and text pair. In Translate mode, the key with the greatest BlendT
// at or below the current BlendT shows until the next key. Nothing shows below the first key.
USTRUCT(BlueprintType)
struct FObeliskTextKey
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Obelisk Text", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float BlendT = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Obelisk Text", meta = (MultiLine = true))
	FText Text;
};

/**
 * Base for the obelisk text families.
 *
 * Resolves the authored text from BlendT and mode, then gives each family
 * the text through PushText.
 */
UCLASS(Abstract, ClassGroup = (Obelisk))
class UObeliskTextComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UObeliskTextComponent();

	// Holds the text shown in Translate, sorted by BlendT in the editor.
	UPROPERTY(EditAnywhere, Category = "Obelisk Text", meta = (TitleProperty = "BlendT"))
	TArray<FObeliskTextKey> TranslateKeys;

	// Holds the text shown in Default (can be empty).
	UPROPERTY(EditAnywhere, Category = "Obelisk Text", meta = (MultiLine = true))
	FText DefaultText;

	// Debug tool that shows the live BlendT as a number.
	UPROPERTY(EditAnywhere, Category = "Obelisk Text")
	bool bDisplayBlendT = true;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// Returns DefaultText in Default, the active TranslateKeys entry in Translate,
	// and empty text in any other mode.
	FText ResolveText(float BlendT, EObeliskMode Mode) const;

	// Receives the resolved text. A family hides itself when the text is empty.
	// Has an empty body instead of being pure virtual because every UCLASS needs a constructible CDO.
	// UCLASS(Abstract) prevents instantiation instead.
	virtual void PushText(const FText& Text) {}

private:
	// Called by UObeliskSubsystem every frame its gate is open.
	void OnBlendTUpdated(float BlendT, EObeliskMode Mode);

	friend class UObeliskSubsystem;
};
