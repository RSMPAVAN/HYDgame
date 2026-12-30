# Hyderabad Life

PC-first, single-player Unreal Engine 5 life simulation set in a geographically grounded, fictionalised Hyderabad. The V3 Definitive Game Design is the master product specification.

## Implemented: deterministic simulation foundation

The repository currently contains an Unreal runtime plugin and an engine-independent C++17 simulation core:

- Integer-minute authoritative world clock with monotonic advancement and overflow protection.
- Stable-ID-sorted NPC registry.
- Validated, cyclic daily schedules and deterministic activity resolution.
- V3 L0-L3 simulation-state classification, including inactive event-driven reconciliation.
- Targeted NPC catch-up when an inactive NPC is promoted.
- UHyderabadLifeWorldSubsystem, exposing clock and NPC schedule operations to Unreal C++ and Blueprints.
- Portable automated tests for clock, schedule, ID ordering, invalid data, repeat ticks and inactive reconciliation.

The core intentionally avoids Unreal dependencies so its deterministic rules can be tested outside the editor.

## V3 implementation boundaries

- V1 gameplay remains fully offline and does not require an LLM.
- The LLM policy in V3 is a later-phase capability; generated dialogue or proposals must never directly mutate authoritative state.
- The four runtime LOD bands correspond to V3's L0 nearby, L1 active district, L2 distant aggregate and L3 event-driven inactive model. District economy/crowd aggregation and full L0 navigation/animation behaviour remain separate runtime systems to be implemented and profiled.
- The first playable target remains one compact neighbourhood, 8-12 persistent Tier 1 NPCs, recurring and ambient population, one work activity, one business, relationships, memory, delayed consequences and save/load.

## Portable test

Run from the repository root:

```sh
cmake -S Tests -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Unreal integration

The plugin descriptor is HyderabadLife.uplugin. Enable the plugin in a UE5 game project. The UHyderabadLifeWorldSubsystem is world-scoped and advances only when gameplay explicitly calls AdvanceWorldMinutes; do not drive authoritative game time directly from frame delta.

This repository currently contains a runtime plugin foundation, not a finished playable project/map. Unreal Editor/UnrealBuildTool validation and target-PC profiling still need to be performed in an installed UE5 environment.
