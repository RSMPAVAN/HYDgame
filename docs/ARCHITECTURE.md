# Hyderabad Life — Technical Architecture

## Product constraints
- PC-first, single-player Unreal Engine 5.
- Core gameplay works offline without network access or an LLM.
- Deterministic simulation owns authoritative game state.
- Cloud AI is optional, budget-capped, and never required for gameplay.
- First playable milestone: one dense, hand-authored Hyderabad district.

## Runtime layers
1. Presentation: Unreal actors, UI, animation, audio, camera and interaction feedback.
2. Gameplay: player needs, inventory, jobs, activities, missions and interaction rules.
3. Simulation: NPC schedules, relationships, economy, district activity and world time.
4. World state: authoritative state, event journal, save snapshots and consequence resolution.
5. Narrative adapter: optional LLM/local-model interface. It receives bounded context and returns dialogue or narrative proposals only.

## Core modules
- WorldState: authoritative clock, district state and persistent entities.
- EventBus: typed gameplay events with stable IDs and deterministic ordering.
- ConsequenceEngine: validates and applies rule-based consequences.
- NPCLife: schedules, needs, goals, relationships and simulation LOD.
- RelationshipGraph: directed social links, trust, respect, fear and history.
- CityDirector: selects authored situations using world state and pacing constraints.
- Economy: jobs, businesses, wages, prices and transactions.
- SaveSystem: versioned snapshots plus event journal.
- NarrativeService: provider-neutral interface; disabled by default.

## LLM safety and cost boundary
- No direct LLM writes to authoritative state.
- Structured proposals must pass schema validation and game-rule validation.
- Routine dialogue uses authored/local deterministic fallbacks.
- Cache eligible outputs and enforce per-session, per-account and global budgets.
- Timeouts, offline mode and provider failure always fall back to deterministic content.
- Do not send personal data or sensitive player information to providers.

## Simulation LOD
- Near player: full actor/animation and interaction simulation.
- Nearby district: lightweight schedule, needs and relationship updates.
- Distant districts: aggregated population/economy updates.
- Inactive entities: event-driven updates and deterministic catch-up.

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
