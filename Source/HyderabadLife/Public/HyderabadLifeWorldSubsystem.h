#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HyderabadLifeSimulation.h"
#include "HyderabadLifeHistory.h"
#include "HyderabadLifeRelationships.h"
#include "HyderabadLifeWorldSubsystem.generated.h"

UENUM(BlueprintType)
enum class EHyderabadLifeActivity : uint8
{
    Home = 0,
    Work = 1,
    Leisure = 2,
    Travel = 3
};

UENUM(BlueprintType)
enum class EHyderabadLifeSimulationLod : uint8
{
    Near = 0,
    District = 1,
    Distant = 2,
    Inactive = 3
};

USTRUCT(BlueprintType)
struct FHyderabadLifeScheduleEntry
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hyderabad Life")
    int32 StartMinute = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hyderabad Life")
    EHyderabadLifeActivity Activity = EHyderabadLifeActivity::Home;
};

// World-scoped Unreal facade over the deterministic, engine-independent core.
// Game time advances only through explicit gameplay calls, never frame delta.
UCLASS()
class HYDERABADLIFE_API UHyderabadLifeWorldSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // Native C++ systems use the same world-owned event, memory and dialogue
    // stores; these are intentionally not exposed as direct Blueprint writes.
    HyderabadLife::WorldEventBus& GetEventBus() noexcept { return EventBus; }
    HyderabadLife::NPCMemoryStore& GetNPCMemoryStore() noexcept { return NPCMemories; }
    HyderabadLife::DialogueCache& GetDialogueCache() noexcept { return DialogueResponses; }
    HyderabadLife::RelationshipGraph& GetRelationshipGraph() noexcept { return Relationships; }
    HyderabadLife::ConsequenceEngine& GetConsequenceEngine() noexcept { return Consequences; }

    UFUNCTION(BlueprintCallable, Category = "Hyderabad Life|NPC")
    bool RegisterNPC(
        const FString& StableId,
        const TArray<FHyderabadLifeScheduleEntry>& Schedule,
        EHyderabadLifeSimulationLod InitialLod = EHyderabadLifeSimulationLod::District);

    UFUNCTION(BlueprintCallable, Category = "Hyderabad Life|NPC")
    bool SetNPCSimulationLod(const FString& StableId, EHyderabadLifeSimulationLod NewLod);

    UFUNCTION(BlueprintCallable, Category = "Hyderabad Life|World")
    bool AdvanceWorldMinutes(int64 DeltaMinutes);

    UFUNCTION(BlueprintPure, Category = "Hyderabad Life|World")
    int64 GetWorldMinutes() const;

    UFUNCTION(BlueprintPure, Category = "Hyderabad Life|World")
    int64 GetWorldDayIndex() const;

    UFUNCTION(BlueprintPure, Category = "Hyderabad Life|World")
    int32 GetMinuteOfDay() const;

    UFUNCTION(BlueprintPure, Category = "Hyderabad Life|NPC")
    bool TryGetNPCActivity(const FString& StableId, EHyderabadLifeActivity& OutActivity) const;

private:
    static std::string ToStableId(const FString& StableId);

    HyderabadLife::WorldClock Clock;
    HyderabadLife::NPCLifeSystem NPCLife;
    HyderabadLife::WorldEventBus EventBus;
    HyderabadLife::NPCMemoryStore NPCMemories;
    HyderabadLife::DialogueCache DialogueResponses;
    HyderabadLife::RelationshipGraph Relationships;
    HyderabadLife::ConsequenceEngine Consequences{3};
};
