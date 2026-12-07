#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ObeliskWorldTextActor.generated.h"

class UObeliskWorldTextComponent;

/**
 * Placeable actor with a UObeliskWorldTextComponent as its root.
 */
UCLASS()
class AObeliskWorldTextActor : public AActor
{
	GENERATED_BODY()

public:
	AObeliskWorldTextActor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Obelisk Text")
	TObjectPtr<UObeliskWorldTextComponent> WorldText;
};
