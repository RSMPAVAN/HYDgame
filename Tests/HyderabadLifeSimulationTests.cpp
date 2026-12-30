#include "HyderabadLifeSimulation.h"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <limits>

using namespace HyderabadLife;

int main()
{
    // Integer world clock: no wall-clock dependency and no rewind.
    WorldClock clock;
    assert(clock.TotalGameMinutes() == 360);
    assert(clock.Advance(360));
    assert(clock.DayIndex() == 0);
    assert(clock.MinuteOfDay() == 720);
    assert(clock.Advance(720));
    assert(clock.DayIndex() == 1);
    assert(clock.MinuteOfDay() == 0);
    assert(!clock.Advance(-1));

    WorldClock overflowClock(std::numeric_limits<std::int64_t>::max());
    assert(!overflowClock.Advance(1));
    WorldClock invalidStart(-20);
    assert(invalidStart.TotalGameMinutes() == 0);

    NPCLifeSystem life;

    NPCState worker;
    worker.StableId = "npc-002";
    // Intentionally unordered to verify normalisation on registration.
    worker.Schedule = {
        {17 * 60, Activity::Leisure},
        {0, Activity::Home},
        {22 * 60, Activity::Home},
        {8 * 60, Activity::Work}
    };
    assert(life.AddOrReplace(worker));

    WorldClock morning(9 * 60);
    life.Tick(morning);
    const auto* WorkerAtMorning = life.Find("npc-002");
    assert(WorkerAtMorning != nullptr);
    assert(WorkerAtMorning->CurrentActivity == Activity::Work);
    assert(WorkerAtMorning->SimulationSteps == 1);

    // Repeated calls at the same authoritative time must not double-step.
    life.Tick(morning);
    assert(life.Find("npc-002")->SimulationSteps == 1);

    // Inactive entities skip regular ticks and reconcile when requested.
    assert(life.SetLod("npc-002", SimulationLod::Inactive));
    WorldClock evening(19 * 60);
    life.Tick(evening);
    assert(life.Find("npc-002")->CurrentActivity == Activity::Work);
    assert(life.Find("npc-002")->SimulationSteps == 1);
    life.ReconcileInactive(evening);
    assert(life.Find("npc-002")->CurrentActivity == Activity::Leisure);
    assert(life.Find("npc-002")->SimulationSteps == 2);
    life.ReconcileInactive(evening);
    assert(life.Find("npc-002")->SimulationSteps == 2);

    // LOD values used by the schedule layer remain explicit and testable.
    NPCState distant;
    distant.StableId = "npc-001";
    distant.Lod = SimulationLod::Distant;
    distant.Schedule = {{0, Activity::Home}, {8 * 60, Activity::Work}};
    assert(life.AddOrReplace(distant));
    life.Tick(morning);
    assert(life.Find("npc-001")->CurrentActivity == Activity::Work);

    // A cyclic schedule carries the final previous-day activity past midnight.
    NPCState nightWorker;
    nightWorker.StableId = "npc-003";
    nightWorker.Schedule = {{8 * 60, Activity::Work}, {17 * 60, Activity::Leisure}};
    assert(life.AddOrReplace(nightWorker));
    WorldClock earlyMorning(3 * 60);
    life.Tick(earlyMorning);
    assert(life.Find("npc-003")->CurrentActivity == Activity::Leisure);

    // Invalid stable IDs, out-of-range minutes and duplicate transition
    // times are rejected without replacing valid existing records.
    NPCState emptyId;
    assert(!life.AddOrReplace(emptyId));

    NPCState invalidMinute;
    invalidMinute.StableId = "bad-minute";
    invalidMinute.Schedule = {{1440, Activity::Work}};
    assert(!life.AddOrReplace(invalidMinute));

    NPCState duplicateMinute;
    duplicateMinute.StableId = "duplicate-minute";
    duplicateMinute.Schedule = {{600, Activity::Work}, {600, Activity::Leisure}};
    assert(!life.AddOrReplace(duplicateMinute));
    assert(life.Find("duplicate-minute") == nullptr);

    // Targeted L3 catch-up must not update unrelated inactive NPCs.
    NPCLifeSystem targetedLife;
    NPCState inactiveA;
    inactiveA.StableId = "idle-a";
    inactiveA.Lod = SimulationLod::Inactive;
    inactiveA.Schedule = {{0, Activity::Home}, {8 * 60, Activity::Work}};
    NPCState inactiveB = inactiveA;
    inactiveB.StableId = "idle-b";
    assert(targetedLife.AddOrReplace(inactiveA));
    assert(targetedLife.AddOrReplace(inactiveB));
    WorldClock activationTime(9 * 60);
    assert(targetedLife.ReconcileInactive("idle-a", activationTime));
    assert(targetedLife.Find("idle-a")->CurrentActivity == Activity::Work);
    assert(targetedLife.Find("idle-b")->LastSimulatedMinute == -1);
    targetedLife.ReconcileInactive(activationTime);
    assert(targetedLife.Find("idle-b")->CurrentActivity == Activity::Work);

    // Stable ID ordering is independent of registration order.
    const auto& AllNpcs = life.GetNPCs();
    assert(AllNpcs.size() == 3);
    assert(AllNpcs[0].StableId == "npc-001");
    assert(AllNpcs[1].StableId == "npc-002");
    assert(AllNpcs[2].StableId == "npc-003");

    // Unknown NPC lookup and LOD changes fail safely.
    assert(life.Find("missing") == nullptr);
    assert(!life.SetLod("missing", SimulationLod::Near));

    std::cout << "HyderabadLife deterministic simulation tests passed\n";
    return 0;
}
