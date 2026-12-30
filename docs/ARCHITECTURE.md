# Hyderabad Life — Technical Architecture

## Product constraints
- PC-first, single-player Unreal Engine 5.
- Core gameplay works offline without network access or an LLM.
- Deterministic simulation owns authoritative game state.
- The first playable release has no LLM dependency. A provider-neutral, optional AI adapter is a later-phase feature with strict budget and validation boundaries.
- First playable milestone: one dense, hand-authored Hyderabad district.

## Runtime layers
1. Presentation: Unreal actors, UI, animation, audio, camera and interaction feedback.
2. Gameplay: player needs, inventory, jobs, activities, missions and interaction rules.
3. Simulation: NPC schedules, relationships, economy, district activity and world time.
4. World state: authoritative state, event journal, save snapshots and consequence resolution.
5. Narrative adapter: later-phase optional LLM/local-model interface. It is excluded from the first playable release and can return proposals only.

## Core modules
- WorldState: authoritative clock, district state and persistent entities.
- EventBus: typed gameplay events with stable IDs and deterministic ordering.
- ConsequenceEngine: validates and applies rule-based consequences.
- NPCLife: schedules, needs, goals, relationships and simulation LOD.
- RelationshipGraph: directed social links, trust, respect, fear and history.
- CityDirector: selects authored situations using world state and pacing constraints.
- Economy: jobs, businesses, wages, prices and transactions.
- SaveSystem: versioned snapshots plus event journal.
- NarrativeService: later-phase provider-neutral interface; absent from the first playable release.

## LLM safety and cost boundary
- V1 and the first playable release do not call an LLM.
- When introduced in a later phase, no direct LLM writes to authoritative state.
- Structured proposals must pass schema validation and game-rule validation.
- Routine dialogue uses authored/local deterministic fallbacks.
- Cache eligible outputs and enforce per-session, per-account and global budgets.
- Timeouts, offline mode and provider failure always fall back to deterministic content.
- Do not send personal data or sensitive player information to providers.

## Simulation LOD (V3)
- L0 — player vicinity: full AI, animation, navigation and interaction.
- L1 — active district: simplified schedules and state transitions.
- L2 — distant district: aggregate population and economy simulation.
- L3 — inactive: event-driven changes and deterministic reconciliation on activation.

The runtime currently establishes deterministic clock/schedule state and L3 catch-up. District aggregation, full nearby AI and presentation workloads remain subsequent implementation work.

## Current implementation milestone
- UE5 runtime plugin module and world subsystem facade.
- Engine-independent deterministic world clock and NPC schedule core.
- Stable NPC ordering, schedule validation and targeted inactive reconciliation.
- Portable C++17 tests under `Tests/`.

## Initial vertical slice
Build one compact district with:
- Player movement and interaction.
- A small persistent cast of NPCs.
- Time-of-day and schedule transitions.
- Relationship and memory events.
- One job loop, one business loop and one authored situation.
- Save/load persistence.
- Offline operation and automated simulation tests.

## Non-goals for the first milestone
- Full Hyderabad city coverage.
- Multiplayer or shared persistent servers.
- Mandatory cloud AI.
- Real-money economy or player marketplace.
- Unbounded autonomous LLM agents.
