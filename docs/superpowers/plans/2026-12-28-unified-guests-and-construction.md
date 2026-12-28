# Unified Guests and Construction Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task.
> No subagents: the owner asked for inline work only.

**Goal:** Make the unified line the game by moving the play behaviour of PRs #77 and #78 onto its guest and construction systems.

**Architecture:** `GuestPsychology` stays the only guest model; `Simulation` feeds it stay events. A new pure module,
`RoomTopology`, detects enclosed rooms on a copy of one floor; `Simulation` commits the result. Edges travel inside the
existing `ConstructionCommand`, so previews, instant builds and build jobs share one path.

**Tech stack:** C++20, CMake/CTest, Win32/D3D11 client.

**Spec:** `docs/superpowers/specs/2026-12-28-unified-guests-and-construction-design.md`

## Global constraints

- All 70 existing tests stay green; none skipped or weakened. The save-version literal 13 → 14 is the only allowed edit.
- Deterministic: same seed and commands give the same save; save, load and continue equals uninterrupted play.
- New random draws use their own `mixedSeed` stream and never touch existing ones.
- Headless 30-day run stays near the baseline measured before Task 1.
- Money is integer cents, and every cash movement has a counter the economy bridge can post.

## Review focus

- A guest checked out, relocated or upgraded while a complaint is open: recovery is refused, nothing is charged.
- A party larger than the room after a load or upgrade: never happens; upgrade needs enough beds.
- Furniture or a wall that would trap a person or cut off a room in use: rejected with no change.
- Merging or removing a room with open cleaning or repair work: rejected with no change.
- Old saves with player-built enclosed spaces: load, and show them as Incomplete rooms.

## Tasks

### Task 1: Complaint recovery in the guest model
Files: `GuestRecovery.{h,cpp}` (new), `GuestPsychology.{h,cpp}`, `tests/GuestRecoveryTests.cpp` (new).
Produces: `enum class GuestRecoveryOption {ApologyOnly, FreeDrink, PartialRoomRefund, FullNightRefund, RoomUpgrade}`;
`GuestRecoveryOutcome calculateGuestRecovery(const Complaint&, GuestRecoveryOption, const GuestRecoveryContext&)`;
`bool GuestPsychology::resolveComplaint(GuestId, std::size_t index, int reduction)`.
- [ ] Tests: base values and response bands (≤5 1.25, ≤15 1.0, ≤30 .8, ≤60 .6, else .4); apology needs a fixed cause;
  drink refused above medium; reduction never exceeds the complaint; resolving restores satisfaction once and only once.

### Task 2: Stay events, parties and recovery in the simulation
Files: `Simulation.{h,cpp}`, `SimulationPsychology.cpp`, `SimulationEconomyBridge.{h,cpp}`, `tests/GuestStayTests.cpp` (new).
Produces: `ReservationView::partySize`, `PersonView::partyIndex`, `EconomyView::guestCompensationCents`,
`CommandResult resolveGuestComplaint(EntityId reservationId, std::size_t complaintIndex, GuestRecoveryOption)`,
`GuestStayStage guestStayStage(const ReservationView&, const PersonView*)`.
- [ ] Tests: parties form, fit the beds and leave together; fast check-in and clean room are remembered; an unstaffed desk
  creates one queue memory; night work causes one noise memory a night; each recovery option's money and state effects;
  step size does not change results; save, load and continue matches; bridge ledger reconciles after a refund.

### Task 3: Room topology module
Files: `RoomTopology.{h,cpp}` (new), `tests/RoomTopologyTests.cpp` (new).
Produces: `GridSide`, `EdgeAxis`, `GridEdge`, `EdgeKind {Open, Wall, Door}`, `edgeForSide(Position, GridSide)`,
`class EdgeMap`, `struct FloorPlan`, `detectRegions(const FloorPlan&)`, `matchRegions(...)`.
- [ ] Tests: enclosure by edges, by tiles and mixed; gaps and special tiles prevent rooms; split and merge identity rules.

### Task 4: Rooms, edges and furniture in the simulation
Files: `Construction.{h,cpp}`, `BuildJobs.cpp`, `Simulation.{h,cpp}`, `tests/RoomConstructionTests.cpp` (new).
Produces: `ConstructionCommand::edges` (`std::vector<ConstructionEdgeChange{GridEdge, EdgeKind}>`),
`ConstructionSnapshot::edges`, `RoomView::{prefab, capacity, area, tiles, diagnostics}`.
- [ ] Tests: a room built from thin walls and furniture is sold and slept in; exact missing-item messages; every rejection
  in Review focus; build jobs build walls with labour and materials; removed rooms leave services; pathing respects edges.

### Task 5: Saves
Files: `Simulation.cpp`, save literals in existing tests, `tests/RoomConstructionTests.cpp`, `tests/GuestStayTests.cpp`.
- [ ] Tests: v14 byte-stable round trip with edges, parties and derived rooms; v13 loads; #77/#78 saves refused by name;
  corrupted edges, party sizes and room records refused.

### Task 6: Client
Files: `Client.h`, `BuildTool.h`, `ClientUi.cpp`, `GameMain.cpp`, `Final07Panels.cpp`, `GameUiBridge.cpp`,
`LiveBuildCatalog.h`, `WorldView.{h,cpp}`, and their portable tests.
- [ ] Tests: bridge exposes party, stage, needs, complaints and room diagnostics; world view draws edges and furniture and
  gives no fake bed to a player-built room. Windows-only files are compiled by Windows CI.

### Task 7: Finish
- [ ] Full suite, 30-day timing against baseline, long determinism run, README and status docs, push.
