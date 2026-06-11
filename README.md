# FiveM Trajectory Trainer — TMRL-style Autonomous Driving AI

Standalone `.exe` that trains a neural network to drive anywhere on the GTA map — no injection, no FiveM resource, no track recording. Just press **F7** and it starts learning.

Like TMRL for Trackmania, but for FiveM:
- Sees the road through **screen capture** (simulated LIDAR via ray casting on pixels)
- Controls the car through a **virtual Xbox 360 gamepad** (ViGEmBus) or keyboard fallback
- Learns via **neuroevolution** — a population of neural networks, evolving over generations

---

## Quick Start

1. Install [ViGEmBus](https://github.com/nefarius/ViGEmBus/releases) (for analog steering — strongly recommended)
2. Build the project (see below)
3. Get in a vehicle on your FiveM server
4. Run `racing_ai.exe`
5. Alt-Tab back to FiveM
6. Press **F7** — training starts immediately

The AI runs 30 agents per generation, each trying to drive as far as possible. After each agent dies or times out, the car resets and the next one tries. After a full generation, the best brains breed the next one.

---

## How It Works

```
Screen Capture (320x180)
    ↓
9 LIDAR-style rays cast outward from car position
    ↓
[11 inputs: 9 sensors + speed + angle]
    ↓
Neural Network  (11 → 20 → 14 → 3)
    ↓
[steer, throttle, brake]
    ↓
Virtual Xbox 360 Gamepad → FiveM
    ↓
Fitness = distance × speed, penalized for crashes/stuck
    ↓
Neuroevolution: mutate + crossover → next generation
```

The AI has no map data, no waypoints, no checkpoints. It learns purely from what it sees on screen, exactly like a human player would.

---

## Controls

| Key | Action |
|-----|--------|
| **F7** | Start / Stop training |
| **F10** | Load best saved brain (play mode) |
| **F9** | Reset population (start fresh) |
| **F12** | Emergency stop (releases gamepad) |
| **ESC** | Quit |

All keys are configurable in `config.json` under `"keybinds"`.

---

## Car Reset Between Agents

When an agent finishes (crash, stuck, or timeout), the car needs to reset for the next agent. Configure this in `config.json`:

```json
"reset": {
    "method": "reverse",
    "chatCommand": "/resetcar",
    "keybind": 0,
    "waitTime": 2.0
}
```

**Methods:**
- `"reverse"` — backs up and steers, no server needed (default)
- `"chat_command"` — types a chat command like `/resetcar` (needs a server resource that handles it)
- `"keybind"` — presses a key that triggers a server-side teleport
- `"none"` — no reset (you handle it manually)

For best results, set up a FiveM resource that handles `/resetcar` and set method to `"chat_command"`.

---

## Config Reference (`config.json`)

```json
"training": {
    "populationSize": 30,     // Agents per generation (more = slower but better)
    "mutationRate": 0.25,     // Probability of mutating each weight
    "mutationStrength": 0.6,  // How much to mutate
    "maxRunTime": 30.0,       // Max seconds per agent before forced timeout
    "stuckTimeout": 6.0       // Kill agent if speed < 2 m/s for this long
}
```

```json
"capture": {
    "width": 320,             // Screen capture resolution (lower = faster)
    "height": 180,
    "tickRateMs": 33,         // ~30 Hz
    "rayLength": 100,         // LIDAR ray length in pixels
    "edgeThreshold": 30       // Color difference to detect road edge
}
```

---

## Building

```bash
mkdir build && cd build
cmake .. -G "Visual Studio 17 2022" -A x64
cmake --build . --config Release
```

Output: `build/Release/racing_ai.exe`

**Dependencies:**
- ViGEmBus driver (runtime, not build-time)
- Windows 10+ (uses Win32 APIs: BitBlt, SendInput, DeviceIoControl)

---

## Training Tips

- **Camera angle matters** — the 3rd-person camera slightly above and behind the car gives the best sensor readings. Don't change it while training.
- **First 10 generations** are mostly random. Don't expect much. By gen 20-30 you should see agents starting to follow roads.
- **`maxRunTime`** — start with 30s. Once agents are driving well, increase to 60s+ so they can explore more of the map.
- **`reverse` reset** works OK but isn't perfect — if the car gets in a bad spot it may not recover. A server-side `/resetcar` command is more reliable.
- **`best_brain.bin`** is saved automatically whenever a new best fitness is reached. You can quit and resume training — it loads the best brain on startup and continues from there.

---

## Overlay

A transparent window appears over the game showing:
- AI status (Training / Playing / Idle)
- Current generation and agent index
- Speed estimate
- Fitness score
- Sensor grip level bar
- Stability warnings (stuck / crashed)
