#include "Agent.h"
#include <cmath>
#include <algorithm>

void Agent::initialize(const std::vector<int>& topology) {
    m_brain.create(topology);
    m_brain.randomize(1.0f);
    reset();
}

void Agent::reset() {
    m_fitness = 0.0f;
    m_distanceTraveled = 0.0f;
    m_timeSurvived = 0.0f;
    m_maxSpeed = 0.0f;
    m_avgSpeed = 0.0f;
    m_speedSamples = 0;
    m_dead = false;
    m_stuckTimer = 0.0f;
    m_steeringVariance = 0.0f;
    m_lastSteering = 0.0f;
    m_steeringChanges = 0;
    m_highSpeedTime = 0.0f;
    m_lastPosition = {};
}

AgentOutputs Agent::think(const AgentInputs& inputs) const {
    // Pack inputs into vector
    std::vector<float> inputVec;
    inputVec.reserve(11); // 9 sensors + speed + angle

    // Road sensors (up to 9)
    for (int i = 0; i < inputs.numSensors && i < 9; ++i) {
        inputVec.push_back(inputs.sensors[i]);
    }
    // Pad to expected size if fewer sensors
    while (static_cast<int>(inputVec.size()) < 9) {
        inputVec.push_back(1.0f); // default: no edge detected
    }

    // Speed (normalized)
    inputVec.push_back(inputs.speed);
    // Angle to road
    inputVec.push_back(inputs.angle);

    // Run through neural network
    std::vector<float> output = m_brain.forward(inputVec);

    AgentOutputs result;
    if (output.size() >= 3) {
        // tanh outputs are -1 to +1
        result.steering = output[0];                              // -1 to +1 directly
        result.throttle = (output[1] + 1.0f) * 0.5f;            // Map -1..+1 to 0..1
        result.brake = std::max(0.0f, (output[2] + 1.0f) * 0.5f); // Map -1..+1 to 0..1

        // Bias toward throttle in early learning: reduce brake output slightly
        // This helps agents discover that moving forward is good
        result.throttle = std::max(result.throttle, 0.15f); // Minimum throttle
        if (result.brake > 0.0f && result.throttle > 0.3f) {
            result.brake *= 0.5f; // Reduce braking when also throttling
        }
    }

    return result;
}

void Agent::updateFitness(float speed, float distanceTraveled, float gripLevel,
                          bool crashed, bool offRoad, float deltaTime) {
    if (m_dead) return;

    m_timeSurvived += deltaTime;
    m_distanceTraveled = distanceTraveled;

    // Track speed stats
    m_speedSamples++;
    m_avgSpeed = m_avgSpeed + (speed - m_avgSpeed) / m_speedSamples;
    if (speed > m_maxSpeed) m_maxSpeed = speed;

    // Track high-speed time (speed > 10 m/s ≈ 36 km/h)
    if (speed > 10.0f) {
        m_highSpeedTime += deltaTime;
    }

    // ─── Improved Fitness Calculation ────────────────────────────────────────
    //
    // Key insight: fitness = how far you go while staying alive and fast.
    // We want agents that drive fast AND don't crash, not just survive forever.

    // PRIMARY: distance * avg_speed — rewards both progress and speed
    float progressReward = m_distanceTraveled * 1.5f;

    // SPEED BONUS: reward high sustained speed (not just momentary)
    float speedReward = m_highSpeedTime * speed * 0.3f * deltaTime;

    // SURVIVAL BONUS: small reward for staying alive (breaks ties)
    float survivalReward = m_timeSurvived * 0.5f;

    // GRIP BONUS: reward maintaining grip (good driving style)
    float gripReward = gripLevel * 1.0f * deltaTime;

    // CURIOSITY: reward agents that actively steer (prevents stuck-straight agents)
    // Track steering variance — agents that turn are more likely to navigate
    if (m_speedSamples > 1) {
        // Count significant steering changes
        // (this is updated externally via trackSteering)
        float curiosityReward = std::min(m_steeringChanges * 0.2f, 10.0f);
        survivalReward += curiosityReward;
    }

    // ─── Penalties ──────────────────────────────────────────────────────────

    float penalty = 0.0f;
    if (offRoad) {
        penalty += 3.0f * deltaTime; // Reduced from 5.0 — give agents time to recover
    }
    if (crashed) {
        // Scale crash penalty with distance — crashing early is less punishing
        // so agents still get credit for partial progress
        penalty += 15.0f + m_distanceTraveled * 0.1f;
        m_dead = true;
    }

    // ─── Stuck Detection (Progressive) ──────────────────────────────────────

    if (speed < 1.5f) {
        m_stuckTimer += deltaTime;
    } else {
        m_stuckTimer = std::max(0.0f, m_stuckTimer - deltaTime * 2.0f);
    }

    // Dynamic stuck timeout: longer in early generations (externally configured)
    // Default to 5 seconds — Main.cpp can override via setStuckTimeout
    if (m_stuckTimer > m_stuckTimeout) {
        m_dead = true;
    }

    // ─── Final Fitness ──────────────────────────────────────────────────────

    m_fitness = progressReward + speedReward + survivalReward + gripReward - penalty;
    if (m_fitness < 0.0f) m_fitness = 0.0f;
}

void Agent::trackSteering(float currentSteering) {
    float diff = std::abs(currentSteering - m_lastSteering);
    if (diff > 0.15f) { // Significant steering change
        m_steeringChanges++;
    }
    m_lastSteering = currentSteering;
}
