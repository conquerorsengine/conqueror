# AI & Navigation
<!-- icon: ai | summary: NavMesh baking, agents, obstacles, links and modifiers, 2D navigation, Behavior Trees with blackboards, State Graphs, Environment Queries and the AI script API. -->

## NavMesh

1. Add a **NavMesh Surface** (GameObject > AI > NavMesh Surface). Its agent radius, height, max slope and step height decide where
   characters can walk.
2. Open **Window > AI > Navigation** and press **Bake NavMesh** (or turn on the surface's Bake On Play: it bakes again
   automatically when the scene changed). The baked area is drawn in blue in the Scene view while the window is open; the window
   also shows the walkable cell count, the grid size and the link count. **Clear** removes the bake.
3. Add a **NavMesh Agent** to every character that should walk on it.

| Component | What it does |
|-----------|--------------|
| NavMesh Surface | Bakes the walkable NavMesh from the scene geometry (voxelized: slopes, steps, ceilings and agent radius) |
| NavMesh Agent | Moves along the NavMesh to a destination: acceleration, braking, turning, links (jumps) and avoidance of other agents |
| NavMesh Obstacle | A moving obstacle; Carve cuts a hole in the NavMesh so agents path around it |
| NavMesh Link | Connects two points (gaps, ledges, ladders); agents traverse it automatically, jumping on Jump links |
| NavMesh Modifier | Changes the area of an object's geometry (and its children), or leaves it out of the bake |
| NavMesh Modifier Volume | Marks the NavMesh inside a box with an area: water and mud (expensive), forbidden zones (Not Walkable) |

2D games use **Navigation Region 2D**, **Navigation Agent 2D**, **Navigation Obstacle 2D** and **Navigation Link 2D**.

```
NavAgentSetDestination(GetEntityId(), target.x, target.y, target.z);
if (NavRemainingDistance() < 0.5) { print("arrived"); }
```

| Function | What it does |
|----------|--------------|
| `NavAgentSetDestination(target, x, y, z)` | Sends an agent to a point (a partial path to the closest reachable point if blocked) |
| `NavRemainingDistance([target])`, `NavResume([target])`, `NavWarp([target,] x, y, z)` | The agent's path, resume, teleport |
| `NavFindPath(x0, y0, z0, x1, y1, z1)` | The corner points of the shortest path |
| `NavSamplePosition(x, y, z, maxDistance = 2)` | The closest point on the NavMesh |
| `NavRaycast(x0, y0, z0, x1, y1, z1)` | Walks a straight line on the NavMesh, stops at the first edge |
| `NavIsOnNavMesh([target])` | Whether the object stands on the NavMesh |

## Behavior Trees

**Content Browser > Create > AI > Behavior Tree** makes a `.cqbt`: AI logic as a tree of composites, decorators and tasks. The
root flows down through composites and decorators to tasks; children run left to right. Double-click it to edit it in the graph
editor, then add a **Behavior Tree** component to the character. Move To tasks use the object's NavMesh Agent.

The tree's **blackboard** holds its memory: `BlackboardSet(target, "Key", value)`, `BlackboardSetVector(target, "Key", x, y, z)`
and `BlackboardGet(target, "Key")`.

## State Graphs

**Create > Scripting > State Graph** makes a state machine for gameplay logic. `StateGraphTrigger(target, "Name")` sends a
trigger to the State Graphs on an object.

## Environment Queries

**Create > AI > Environment Query** (`.cqeqs`, like Unreal's EQS) finds the best spots or objects around an AI: a generator (grid,
ring, entities) makes candidates, tests (distance, visibility ...) filter and score them. Run it from a Behavior Tree task or with
`EQSRunAsset("Assets/AI/FindCover.cqeqs", querier)`; `EQSQuery(querier, {...})` builds a query in code and `EQSDebugDraw()` shows
the last result (green = best, red = filtered out).

## Debugging

**Debug > Visible Navigation** and **Debug > Visible Paths** draw the NavMesh and the agents' paths in the Game view while playing.

## Fields and defaults

Every field of these components with the value a new component starts with.

### NavMesh Surface

Bakes the walkable NavMesh from the scene geometry (voxelized: slopes, steps, ceilings and agent radius). Bake from Window > Navigation or automatically on Play.

| Field | Default | Meaning |
|-------|---------|---------|
| Collect Objects | All Game Objects | Options: All Game Objects, Children. |
| Default Area | 0 | Options: Walkable, Not Walkable, Jump, User 3, User 4, User 5, User 6, User 7. |
| Agent Radius | 0.5 |  |
| Agent Height | 2 |  |
| Max Slope | 45 |  |
| Step Height | 0.4 |  |
| Override Voxel Size | false |  |
| Voxel Size | 0.166 |  |
| Bake On Play | true |  |

### NavMesh Agent

Moves along the baked NavMesh to a destination: acceleration, braking, turning, links (jumps) and avoidance of other agents.

| Field | Default |
|-------|---------|
| Speed | 3.5 |
| Angular Speed | 120 |
| Acceleration | 8 |
| Stopping Distance | 0.5 |
| Auto Braking | true |
| Radius | 0.5 |
| Height | 2 |
| Base Offset | 0 |
| Avoid Other Agents | true |
| Priority | 50 |
| Auto Traverse Links | true |
| Area Mask | 4294967295 |
| Is Stopped | false |
| Remaining Distance | 0 |
| Has Path | false |

### NavMesh Obstacle

A moving obstacle for agents. Carve cuts a hole in the NavMesh so agents path around it.

| Field | Default |
|-------|---------|
| Carve | true |
| Center | 0 0 0 |
| Size | 1 1 1 |
| Radius | 0.5 |

### NavMesh Link

Connects two points of the NavMesh (gaps, ledges, ladders); agents traverse it automatically, jumping on Jump links.

| Field | Default | Meaning |
|-------|---------|---------|
| Start Point | 0 0 -2 |  |
| End Point | 0 0 2 |  |
| Width | 0 |  |
| Bidirectional | true |  |
| Cost Modifier | -1 | -1 = use the area cost. |
| Area Type | 2 | Options: Walkable, Not Walkable, Jump, User 3, User 4, User 5, User 6, User 7. |

### NavMesh Modifier

Changes the area of this object's geometry (and its children) in the NavMesh, or leaves it out of the bake.

| Field | Default | Meaning |
|-------|---------|---------|
| Ignore From Build | false |  |
| Override Area | true |  |
| Area Type | 1 | Options: Walkable, Not Walkable, Jump, User 3, User 4, User 5, User 6, User 7. |
| Apply To Children | true |  |

### NavMesh Modifier Volume

Marks the NavMesh inside this box with an area: water and mud (expensive), forbidden zones (Not Walkable).

| Field | Default | Meaning |
|-------|---------|---------|
| Size | 4 4 4 |  |
| Center | 0 0 0 |  |
| Area Type | 1 | Options: Walkable, Not Walkable, Jump, User 3, User 4, User 5, User 6, User 7. |

### Behavior Tree

Runs a Behavior Tree (.cqbt) while the game plays. Move To tasks use this object's NavMesh Agent when it has one.

| Field | Default | Meaning |
|-------|---------|---------|
| Tree | none |  |
| Enabled | true |  |
| Tick Interval | 0 | Seconds between updates; 0 runs every frame. |
| Running Task | none |  |

### All Navigation functions

| Function | Description |
|---|---|
| `NavAgentSetDestination(target, x, y, z) -> bool` | Sends a NavMesh Agent to a point (partial path to the closest reachable point if blocked). |
| `NavBake() -> int` | Builds the scene's NavMesh; returns the number of cells. |
| `NavFindPath(x0, y0, z0, x1, y1, z1) -> [{x, y, z}]` | Corner points of the shortest path (empty if none). |
| `NavGetSpeed() -> float` | Speed of this entity's NavMesh Agent. |
| `NavHasPath() -> bool` | True if this entity's NavMesh Agent has a path. |
| `NavIsOnNavMesh([target]) -> bool` | True if the entity stands on the baked NavMesh. |
| `NavIsStopped() -> bool` | True if this entity's NavMesh Agent is stopped (or there is none). |
| `NavRaycast(x0, y0, z0, x1, y1, z1) -> {clear, x, y, z}` | Walks a straight line on the NavMesh; clear = false stops at the first edge / obstacle. |
| `NavRemainingDistance([target]) -> float` | Distance left along the agent's path. |
| `NavResume([target])` | Resumes a stopped NavMesh Agent. |
| `NavSamplePosition(x, y, z, maxDistance = 2) -> {x, y, z} \| null` | Closest point on the NavMesh. |
| `NavSetDestination(x, y, z) -> bool` | Sends this entity's NavMesh Agent to a point; false if it cannot get there. |
| `NavSetSpeed(speed)` | Sets the speed of this entity's NavMesh Agent. |
| `NavStop()` | Stops this entity's NavMesh Agent. |
| `NavWarp([target,] x, y, z) -> bool` | Teleports an agent onto the NavMesh and clears its path. |


## Related

- [Scripting API](../Reference/ScriptingAPI.md#navigation) (Navigation, Navigation 2D, AI)
- [2D, Tilemaps & Grids](19-2DAndTilemaps.md): grid pathfinding for board games.
