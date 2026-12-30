# Hyderabad Life

PC-first, single-player Unreal Engine 5 life simulation set in a geographically grounded, fictionalised Hyderabad. The V3 Definitive Game Design is the master product specification.

## Implemented runtime milestones

The repository contains an Unreal runtime plugin and an engine-independent C++17 simulation core.

### World clock and NPC life

- Integer-minute authoritative world clock with monotonic advancement and overflow protection.
- Stable-ID-sorted NPC registry.
- Validated, cyclic daily schedules and deterministic activity resolution.
- V3 L0-L3 simulation-state classification, including inactive event-driven reconciliation.
- Targeted NPC catch-up when an inactive NPC is promoted.

### World events, memory and dialogue cache

- Typed world-event records with schema version, stable event ID, game time, participants, location, source system, correlation ID and structured facts.
- Deterministic event sequence, duplicate-event rejection and stable handler order.
- Re-entrant event publication is queued until the current event finishes dispatching.
- NPC memories are stored per NPC with explicit knowledge source, category, event sequence and emotional significance; recording a memory for one NPC does not broadcast it to others.
- Bounded FIFO dialogue cache keyed by NPC, locale, situation, content version, memory revision and relationship revision.
- No LLM call path in the first playable release; the cache can support authored dialogue now and a later optional provider adapter.

### Unreal integration

- UHyderabadLifeWorldSubsystem owns the clock, NPC schedule system, event bus, NPC memory store and dialogue cache for each world.
- Blueprint access is provided for registering NPC schedules, advancing game minutes, changing simulation LOD and querying current NPC activity.
- Native C++ systems can access the world-owned event, memory and dialogue services.

The core intentionally avoids Unreal dependencies so its deterministic rules can be tested outside the editor.

## V3 implementation boundaries

- V1 gameplay remains fully offline and does not require an LLM.
- The optional, cost-controlled LLM policy is a later-phase capability. Generated dialogue or proposals must never directly mutate authoritative state.
- The four runtime LOD bands correspond to V3's L0 nearby, L1 active district, L2 distant aggregate and L3 event-driven inactive model. District economy/crowd aggregation and full L0 navigation/animation behaviour remain separate runtime systems to be implemented and profiled.
- The first playable target remains one compact neighbourhood, 8-12 persistent Tier 1 NPCs, recurring and ambient population, one work activity, one business, relationships, memory, delayed consequences and save/load.

## Portable tests

Run from the repository root:

```sh
cmake -S Tests -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

The test suite covers deterministic time/schedule/LOD rules and event/memory/cache behaviour.

## Unreal integration

The plugin descriptor is HyderabadLife.uplugin. Enable the plugin in a UE5 game project. UHyderabadLifeWorldSubsystem advances authoritative game time only when gameplay explicitly calls AdvanceWorldMinutes; do not drive it directly from frame delta.

This repository currently contains a runtime plugin foundation, not a finished playable project/map. Unreal Editor/UnrealBuildTool validation and target-PC profiling still need to be performed in an installed UE5 environment.
