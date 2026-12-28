# Unified guests and construction

**Status:** approved in conversation ("Take the best of both and make it the game")
**Base:** `integration/unified-checkpoint-2026-09-24`
**Ports:** PR #77 (guest lifecycle and psychology), PR #78 (construction and room topology)

## Intent

The unified line is the game. It has the larger guest model and the deeper construction back end,
but play barely touches either. PRs #77 and #78 have the opposite shape: smaller models that are wired
into play. Bring their behaviour onto the unified models so there is exactly one guest system and one
construction system.

## Approaches

1. **Fold both PRs into the unified systems (chosen).** Nothing unified has is lost, and there is one authority per concept.
2. Replace the unified systems with the PR versions. Simpler, but loses guest types, preferences, build jobs and materials.
3. Merge and keep both. Leaves duplicate systems that disagree, plus clashing type names and save versions.

## Guests

- `GuestPsychology` stays the only psychology model: 20 archetypes, 17 traits, one state per reservation.
- **Parties.** A booking has a `partySize`. Couples are 2; families 3–4; tour and sports groups 2–4; always limited
  by the room's bed capacity. Each member is a person in the building. The first is the leader and does the queueing;
  the others move with them. The party shares one psychology.
- **Stay events** come from things that really happened:
  | Cause | Event | Impact |
  |---|---|---|
  | check-in after waiting ≤ 5 min | FastCheckIn | +1..+10, 2 per minute saved |
  | wait passes tolerance + 10 min, or check-in after > 5 min | LongCheckInQueue (once) | −50, or −1..−45 at 2 per minute over |
  | room ≥ 85 % clean at check-in | ExcellentRoomCleanliness | +1..+12 |
  | room < 60 % clean at check-in | DirtyBathroom | −10..−50 |
  | room < 50 % condition at check-in | BrokenAC | −10..−50 |
  | building or repair work within 8 tiles on the same floor while asleep | NoiseDisturbance (once a night) | −5..−50 by distance and sensitivity |
- An event moves the guest's satisfaction by the change it makes to overall satisfaction, so reviews and reputation follow.
- **Complaints** can be resolved from the guest panel: apology, free drink, half-night refund, full-night refund,
  room upgrade. Effect = base (10/15/25/45/35) × hospitality × forgiveness × response speed.
  - Apology works only once the cause is fixed.
  - Free drink needs a bar and low or medium urgency, and costs $5.00.
  - Upgrade needs a free, ready, reachable room with a higher rate and enough beds; the old room goes to housekeeping.
  - Refunds and free drinks come out of cash and are totalled as guest compensation, so the ledger only ever moves forward.
- Reviews are written once, at checkout, from the psychology state.
- Need rates stay in points per hour. #77's 60× drain is not ported.

## Construction

- Geometry is the existing tile map plus **thin walls and doors on tile edges** (#78). Existing solid wall and door
  tiles keep working, so old hotels load unchanged.
- **Rooms come from enclosure.** Any connected area of floor or bathroom tiles closed off by walls or doors is a room.
  Prefab rooms are the same thing with built-in furniture. Lobby, staff and other special tiles never form guest rooms.
- Room IDs survive edits: on a split the largest part keeps the ID (ties go to the first tile by floor, y, x);
  on a merge the lowest ID wins. Removed rooms are retired from housekeeping, engineering and utilities.
- A room is ready to sell when it has a bed, toilet, sink, shower or bath, light, a door, a route from the entrance,
  and every required object can be reached. Otherwise it is Incomplete and says exactly what is missing.
- Furniture is added to the existing object catalogue. Objects that block movement now block walking.
- Edge changes and furniture share one `ConstructionCommand`, so preview, instant build and staffed build jobs with
  materials all work for both.
- Edits that would damage a room that is reserved, occupied or being serviced are rejected without side effects.
- Checks run on a copy of one floor, never on a copy of the simulation. Edge lookups are constant time.

## Saves

HHGS 14 adds party sizes, edges and room topology. Versions 2–13 load as before. Saves written by the #77 and #78
branches reused numbers 10 and 11 for other layouts; they are rejected with a clear message.

## Client

Guest panel: party, stay stage, needs, satisfaction, memories, complaints and recovery buttons.
Rooms panel: size, beds and what is missing. Build panel: thin wall, thin door and furniture tools; R rotates.
The world view draws edge walls, doors and placed furniture.

## Limits

- Prefab furniture is built in and cannot be moved piece by piece.
- Guests do not yet choose to dine or use amenities on their own.
- 30 simulated days must stay close to the current ~1 s.
