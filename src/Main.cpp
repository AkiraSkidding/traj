/// ═══════════════════════════════════════════════════════════════════════════════
/// FiveM Racing AI — Self-Learning via Screen + Virtual Gamepad (TMRL-style)
/// ═══════════════════════════════════════════════════════════════════════════════
///
/// Like TMRL for Trackmania: no memory access, no injection, no resource.
///   - Screen capture → simulated LIDAR (ray casting on pixels to find road edges)
///   - Virtual Xbox 360 gamepad → smooth analog steering/throttle/brake
///   - Neural network + neuroevolution → learns to drive over generations
///
/// The AI sees the road through the screen, just like a human would.
/// It controls the car through a virtual gamepad, just like a controller would.
///
/// REQUIRES: ViGEmBus driver installed (or falls back to keyboard)
///
/// PRESS F7 TO START TRAINING — one button, fully autonomous.
/// ═══════════════════════════════════════════════════════════════════════════════

#include "Evolution.h"
#include "ScreenCapture.h"
#include "VirtualGamepad.h"
#include "Overlay.h"
#include "RewardSystem.h"
#include "KeyBinds.h"
#include "ConfigLoader.h"
#include "CarReset.h"
#include "Vector3.h"
#include <iostream>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <Windows.h>

// ═══════════════════════════════════════════════════════════════════════════════
// Global State
// ═══════════════════════════════════════════════════════════════════════════════

static ScreenCapture g_screen;
static VirtualGamepad g_gamepad;
static Evolution g_evolution;
static Overlay g_overlay;
static RewardSystem g_reward;
static KeyBinds g_keys;
static CarReset g_carReset;
static ConfigLoader g_config;

static std::atomic<bool> g_running{ true };
static std::atomic<bool> g_training{ false };
static float g_runTimer = 0.0f;
static float g_prevAvgSensor = 1.0f;
static float g_stuckTimer = 0.0f;
static float g_distanceTraveled = 0.0f;
static float g_speedEstimate = 0.0f;

// Screen capture params — loaded from config.json, with fallback defaults
static int CAPTURE_W = 320;
static int CAPTURE_H = 180;
static int TICK_RATE_MS = 33;    // ~30 Hz (screen capture is expensive)
static int NUM_SENSORS = 9;      // Must match network topology input count - 2 (speed + angle)
static int RAY_LENGTH = 100;     // Max pixels per ray
static int EDGE_THRESHOLD = 30;  // Color diff to detect road edge
static float MAX_SPEED = 80.0f;

// Sensor angles (from car's perspective, looking forward from bottom-center)
// Negative = left, positive = right, in degrees from straight up
// 9 sensors: -80 to +80 in 20-degree steps (matches network topology)
static const float SENSOR_ANGLES[9] = { -80, -60, -40, -20, 0, 20, 40, 60, 80 };

// ═══════════════════════════════════════════════════════════════════════════════
// LIDAR Simulation from Screen
// ═══════════════════════════════════════════════════════════════════════════════

struct SensorReadings {
    float sensors[NUM_SENSORS] = {};
    float speed = 0.0f;
    float roadColor = 0.0f;
    bool valid = false;
};

SensorReadings ReadSensorsFromScreen() {
    SensorReadings readings;

    if (!g_screen.capture()) {
        readings.valid = false;
        return readings;
    }

    // Car position on screen: bottom center (where the car is in 3rd person view)
    int carX = CAPTURE_W / 2;
    int carY = CAPTURE_H * 7 / 10; // ~70% down the screen

    // Get the road color at the car's position
    uint8_t roadColor = g_screen.getRoadColorAtCar();
    readings.roadColor = roadColor / 255.0f;

    // Cast rays in sensor directions (always 9, matching the network topology)
    for (int i = 0; i < 9; ++i) {
        float angleRad = SENSOR_ANGLES[i] * 3.14159f / 180.0f;

        // Direction: up is negative Y in screen space, with angle offset
        float dirX = std::sin(angleRad);
        float dirY = -std::cos(angleRad); // Negative because screen Y goes down

        readings.sensors[i] = g_screen.castRay(carX, carY, dirX, dirY,
                                                RAY_LENGTH, roadColor, EDGE_THRESHOLD);
    }

    readings.valid = true;
    return readings;
}

/// Estimate speed from how fast the screen content changes between frames
/// (optical flow approximation — simple pixel difference)
static uint8_t g_prevFrame[CAPTURE_W * CAPTURE_H] = {};
static bool g_hasPrevFrame = false;

float EstimateSpeedFromScreen() {
    if (!g_hasPrevFrame) {
        // Store current frame for next comparison
        for (int y = CAPTURE_H / 3; y < CAPTURE_H * 2 / 3; ++y) {
            for (int x = 0; x < CAPTURE_W; ++x) {
                g_prevFrame[y * CAPTURE_W + x] = g_screen.getGray(x, y);
            }
        }
        g_hasPrevFrame = true;
        return 0.0f;
    }

    // Compare middle band of screen between frames
    float totalDiff = 0.0f;
    int samples = 0;

    for (int y = CAPTURE_H / 3; y < CAPTURE_H * 2 / 3; y += 3) {
        for (int x = 0; x < CAPTURE_W; x += 3) {
            int idx = y * CAPTURE_W + x;
            uint8_t curr = g_screen.getGray(x, y);
            int diff = std::abs((int)curr - (int)g_prevFrame[idx]);
            totalDiff += diff;
            samples++;
        }
    }

    // Update prev frame
    for (int y = CAPTURE_H / 3; y < CAPTURE_H * 2 / 3; ++y) {
        for (int x = 0; x < CAPTURE_W; ++x) {
            g_prevFrame[y * CAPTURE_W + x] = g_screen.getGray(x, y);
        }
    }

    // Normalize: more pixel change = higher speed
    float avgDiff = totalDiff / std::max(samples, 1);
    // Map to approximate m/s (tuned empirically)
    float speed = avgDiff * 0.8f; // Rough mapping
    return std::clamp(speed, 0.0f, MAX_SPEED);
}

// ═══════════════════════════════════════════════════════════════════════════════
// Agent Management
// ═══════════════════════════════════════════════════════════════════════════════

void ResetRun() {
    g_runTimer = 0.0f;
    g_stuckTimer = 0.0f;
    g_distanceTraveled = 0.0f;
    g_speedEstimate = 0.0f;
    g_reward.reset();
    g_hasPrevFrame = false;

    // Neutral gamepad — release all controls before resetting
    g_gamepad.update(0.0f, 0.0f, 0.0f);

    // Reset car position so the next agent starts fresh
    g_carReset.execute();

    // Give the game a moment to settle before we start reading sensors
    Sleep(500);
}

// ═══════════════════════════════════════════════════════════════════════════════
// Main Loop
// ═══════════════════════════════════════════════════════════════════════════════

void MainLoop() {
    auto lastTick = std::chrono::steady_clock::now();

    while (g_running.load()) {
        auto now = std::chrono::steady_clock::now();
        float deltaTime = std::chrono::duration<float>(now - lastTick).count();
        lastTick = now;
        if (deltaTime > 0.2f) deltaTime = 0.033f;

        // ─── Hotkeys ─────────────────────────────────────────────────────────
        // Poll must run every tick so edge detection works correctly
        g_keys.poll();

        if (g_keys.isJustPressed(KeyBinds::ACTION_TOGGLE_AI)) {
            bool newState = !g_training.load();
            g_training.store(newState);
            if (newState) {
                printf("  [*] Training STARTED — press F7 to stop.\n");
                g_evolution.setPlayMode(false);
                g_evolution.getCurrentAgent().reset();
                ResetRun();
            } else {
                printf("  [*] Training STOPPED.\n");
                g_gamepad.update(0.0f, 0.0f, 0.0f);
            }
        }
        if (g_keys.isJustPressed(KeyBinds::ACTION_AGGRO_UP)) {
            if (g_evolution.loadBrain("best_brain.bin")) {
                printf("  [*] Loaded best brain — play mode.\n");
                g_training.store(true);
                g_evolution.setPlayMode(true);
                g_evolution.getCurrentAgent().reset();
                ResetRun();
            } else {
                printf("  [!] No best_brain.bin found yet.\n");
            }
        }
        if (g_keys.isJustPressed(KeyBinds::ACTION_RECORD)) {
            // Reset population and start fresh
            EvolutionConfig cfg;
            cfg.populationSize = g_config.trainingPopulationSize();
            cfg.topology = { 11, 20, 14, 3 };
            cfg.mutationRate = g_config.trainingMutationRate();
            cfg.mutationStrength = g_config.trainingMutationStrength();
            cfg.eliteRatio = g_config.trainingEliteRatio();
            cfg.crossoverRate = g_config.trainingCrossoverRate();
            cfg.maxRunTime = g_config.trainingMaxRunTime();
            cfg.stuckTimeout = g_config.trainingStuckTimeout();
            g_evolution.initialize(cfg);
            g_training.store(false);
            g_gamepad.update(0.0f, 0.0f, 0.0f);
            printf("  [*] Population reset. Press F7 to start training.\n");
        }
        if (g_keys.isJustPressed(KeyBinds::ACTION_EMERGENCY_STOP)) {
            g_training.store(false);
            g_gamepad.update(0.0f, 0.0f, 0.0f);
            printf("  [!] Emergency stop.\n");
        }
        if (g_keys.isJustPressed(KeyBinds::ACTION_QUIT)) {
            g_training.store(false);
            g_gamepad.update(0.0f, 0.0f, 0.0f);
            g_running.store(false);
            break;
        }

        // ─── Overlay ─────────────────────────────────────────────────────────
        g_overlay.processMessages();

        // ─── Training ────────────────────────────────────────────────────────
        if (g_training.load()) {
            Agent& agent = g_evolution.getCurrentAgent();

            // Apply stuck timeout from evolution (progressive per generation)
            agent.setStuckTimeout(g_evolution.getStuckTimeout());

            // Read sensors from screen
            SensorReadings readings = ReadSensorsFromScreen();
            if (!readings.valid) {
                Sleep(TICK_RATE_MS);
                continue;
            }

            // Estimate speed from optical flow
            g_speedEstimate = EstimateSpeedFromScreen();
            g_distanceTraveled += g_speedEstimate * deltaTime;

            // Build neural net inputs — must match topology[0] = 11
            // (9 sensors + normalized speed + angle placeholder)
            AgentInputs inputs;
            inputs.numSensors = 9;
            for (int i = 0; i < 9; ++i) inputs.sensors[i] = readings.sensors[i];
            inputs.speed = std::min(g_speedEstimate / MAX_SPEED, 1.0f);
            inputs.angle = 0.0f; // Can't easily determine from screen alone

            // Neural network decides
            AgentOutputs outputs = agent.think(inputs);

            // Track steering for curiosity bonus
            agent.trackSteering(outputs.steering);

            // Send to virtual gamepad
            g_gamepad.update(outputs.steering, outputs.throttle, outputs.brake);

            // Fitness tracking
            g_runTimer += deltaTime;
            float avgSensor = 0.0f;
            for (int i = 0; i < 9; ++i) avgSensor += readings.sensors[i];
            avgSensor /= 9.0f;

            // Stuck detection: low speed for extended period
            if (g_speedEstimate < 2.0f && g_runTimer > 3.0f) {
                g_stuckTimer += deltaTime;
            } else {
                g_stuckTimer = std::max(0.0f, g_stuckTimer - deltaTime);
            }

            // Crash: center sensor very low + not moving
            bool crashed = (readings.sensors[4] < 0.08f && g_stuckTimer > 2.0f);
            bool stuck = g_stuckTimer > g_evolution.getStuckTimeout();

            agent.updateFitness(g_speedEstimate, g_distanceTraveled, avgSensor,
                               crashed || stuck, false, deltaTime);

            g_reward.update(g_speedEstimate, MAX_SPEED, avgSensor, 0.0f, true, false, deltaTime);

            // Agent done?
            bool done = agent.isDead() || g_runTimer > g_evolution.getConfig().maxRunTime;

            if (done && !g_evolution.isPlayMode()) {
                printf("  %3d | %2d/%2d | %7.1f | %9.1f | %6.1f\n",
                       g_evolution.getGeneration(),
                       g_evolution.getCurrentAgentIndex() + 1,
                       g_evolution.getPopulationSize(),
                       agent.getFitness(),
                       g_evolution.getBestFitnessEver(),
                       g_evolution.getAvgFitness());

                bool genDone = g_evolution.nextAgent();
                if (genDone) {
                    g_evolution.evolve();
                    printf("  ── Gen %d done. Best=%.1f Avg=%.1f ──\n",
                           g_evolution.getGeneration() - 1,
                           g_evolution.getBestFitnessEver(),
                           g_evolution.getAvgFitness());
                }
                ResetRun();
            } else if (done && g_evolution.isPlayMode()) {
                agent.reset();
                ResetRun();
            }

            // Overlay
            g_overlay.setAIActive(true);
            g_overlay.setSpeed(g_speedEstimate * 3.6f);
            g_overlay.setRewardScore(g_reward.getScore());
            g_overlay.setRewardDelta(static_cast<float>(g_evolution.getGeneration()));
            g_overlay.setGripLevel(avgSensor);
            g_overlay.setAggressiveness(agent.getFitness() / std::max(g_evolution.getBestFitnessEver(), 1.0f));
            g_overlay.setTrackNodes(g_evolution.getCurrentAgentIndex() + 1);
            g_overlay.setStabilityWarning(crashed || stuck);
            g_overlay.setRecording(!g_evolution.isPlayMode());
            g_prevAvgSensor = avgSensor;
        } else {
            g_overlay.setAIActive(false);
        }

        // Tick
        auto elapsed = std::chrono::steady_clock::now() - now;
        int sleepMs = TICK_RATE_MS - (int)std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count();
        if (sleepMs > 0) Sleep(sleepMs);
    }
}

// ═══════════════════════════════════════════════════════════════════════════════
// Entry Point
// ═══════════════════════════════════════════════════════════════════════════════

int main(int argc, char* argv[]) {
    (void)argc; (void)argv;

    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO ci; GetConsoleCursorInfo(hConsole, &ci);
    ci.bVisible = FALSE; SetConsoleCursorInfo(hConsole, &ci);

    printf("================================================================\n");
    printf("  FiveM Racing AI - Screen Vision + Virtual Gamepad\n");
    printf("  TMRL-style: no injection, no memory, no resource\n");
    printf("================================================================\n\n");

    // ─── Load Config ─────────────────────────────────────────────────────────
    if (g_config.load("config.json")) {
        printf("  [+] Loaded config.json\n");
        // Apply capture settings from config
        CAPTURE_W = g_config.captureWidth();
        CAPTURE_H = g_config.captureHeight();
        TICK_RATE_MS = g_config.captureTickRate();
        RAY_LENGTH = g_config.captureRayLength();
        EDGE_THRESHOLD = g_config.captureEdgeThreshold();
    } else {
        printf("  [*] config.json not found — using defaults\n");
    }

    g_keys.loadDefaults();
    printf("  Controls: F7=Start/Stop Training  F10=Play Best  F9=Reset Population  F12=Stop  ESC=Quit\n\n");

    // ─── Configure Car Reset ─────────────────────────────────────────────────
    g_carReset.configureFromString(
        g_config.resetMethod(),
        g_config.resetChatCommand(),
        g_config.resetKeybind(),
        g_config.resetWaitTime()
    );
    printf("  [+] Car reset method: %s\n", g_carReset.getMethodName());

    // ─── Screen Capture ───────────────────────────────────────────────────────
    if (!g_screen.initialize(CAPTURE_W, CAPTURE_H)) {
        printf("  [!] Screen capture failed.\n");
        system("pause");
        return 1;
    }
    printf("  [+] Screen capture: %dx%d @ %dms\n", CAPTURE_W, CAPTURE_H, TICK_RATE_MS);

    // ─── Virtual Gamepad ─────────────────────────────────────────────────────
    g_gamepad.connect();
    if (g_gamepad.isKeyboardFallback()) {
        printf("  [*] Using keyboard fallback (no analog steering)\n");
    }

    // ─── Evolution / Neural Network ──────────────────────────────────────────
    // Topology: 11 inputs (9 sensors + speed + angle) → 20 → 14 → 3 outputs
    // This MUST match the AgentInputs packing in Agent.cpp (9 sensors + speed + angle = 11)
    EvolutionConfig cfg;
    cfg.populationSize = g_config.trainingPopulationSize();
    cfg.topology = { 11, 20, 14, 3 };
    cfg.mutationRate = g_config.trainingMutationRate();
    cfg.mutationStrength = g_config.trainingMutationStrength();
    cfg.eliteRatio = g_config.trainingEliteRatio();
    cfg.crossoverRate = g_config.trainingCrossoverRate();
    cfg.maxRunTime = g_config.trainingMaxRunTime();
    cfg.stuckTimeout = g_config.trainingStuckTimeout();
    g_evolution.initialize(cfg);
    printf("  [+] Population: %d | Network: 11->20->14->3\n", cfg.populationSize);
    printf("  [+] MaxRunTime: %.0fs | StuckTimeout: %.0fs\n", cfg.maxRunTime, cfg.stuckTimeout);

    if (g_evolution.loadBrain("best_brain.bin")) {
        printf("  [+] Loaded saved brain — will continue training from it\n");
        g_evolution.setPlayMode(false);
    } else {
        printf("  [*] No saved brain found — starting fresh\n");
    }

    g_overlay.create();
    g_overlay.setToggleKeyName("F7");
    g_overlay.setRecordKeyName("Training");

    printf("\n  *** FOCUS THE GAME WINDOW then press F7 to start training ***\n");
    printf("      The AI sees the road through screen capture.\n");
    printf("      It automatically resets position (%s) between agents.\n\n", g_carReset.getMethodName());
    printf("  Gen | Agent | Fitness | Best Ever |  Avg\n");
    printf("  ----+-------+---------+-----------+------\n");

    MainLoop();

    g_gamepad.disconnect();
    g_overlay.destroy();
    g_evolution.saveBest("best_brain.bin");
    printf("\n  Best: %.1f | Saved to best_brain.bin\n", g_evolution.getBestFitnessEver());
    return 0;
}
