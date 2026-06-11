#pragma once
#include "NeuralNet.h"
#include "Vector3.h"

/// Represents one AI agent (one neural network brain) that drives a car.
/// Multiple agents run in parallel across generations to evolve better driving.
struct AgentInputs {
    // Road sensors: distances to track edge in multiple directions (normalized 0-1)
    float sensors[9] = {};   // -80, -60, -40, -20, 0, +20, +40, +60, +80 degrees
    int numSensors = 9;      // How many sensors are actually populated
    float speed = 0.0f;      // Normalized speed (0-1)
    float angle = 0.0f;      // Angle between car heading and road direction (-1 to +1)
};

struct AgentOutputs {
    float steering = 0.0f;   // -1 (left) to +1 (right)
    float throttle = 0.0f;   // 0 to 1
    float brake = 0.0f;      // 0 to 1
};

/// A single agent in the population
class Agent {
public:
    Agent() = default;

    /// Initialize with a network topology
    void initialize(const std::vector<int>& topology);

    /// Run the neural network to get driving outputs
    AgentOutputs think(const AgentInputs& inputs) const;

    /// Reset for a new run (keep brain, reset fitness)
    void reset();

    // ─── Fitness tracking ────────────────────────────────────────────────────

    /// Update fitness based on current frame
    void updateFitness(float speed, float distanceTraveled, float gripLevel,
                       bool crashed, bool offRoad, float deltaTime);

    /// Track steering output for curiosity bonus
    void trackSteering(float currentSteering);

    /// Set the stuck timeout (can be adjusted per generation)
    void setStuckTimeout(float timeout) { m_stuckTimeout = timeout; }

    float getFitness() const { return m_fitness; }
    float getDistanceTraveled() const { return m_distanceTraveled; }
    float getTimeSurvived() const { return m_timeSurvived; }
    float getMaxSpeed() const { return m_maxSpeed; }
    float getAvgSpeed() const { return m_avgSpeed; }
    bool isDead() const { return m_dead; }
    void kill() { m_dead = true; }

    // ─── Neural network access ───────────────────────────────────────────────

    NeuralNet& getBrain() { return m_brain; }
    const NeuralNet& getBrain() const { return m_brain; }
    void setBrain(const NeuralNet& brain) { m_brain = brain; }

private:
    NeuralNet m_brain;
    float m_fitness = 0.0f;
    float m_distanceTraveled = 0.0f;
    float m_timeSurvived = 0.0f;
    float m_maxSpeed = 0.0f;
    float m_avgSpeed = 0.0f;
    int m_speedSamples = 0;
    bool m_dead = false;
    float m_stuckTimer = 0.0f;
    float m_stuckTimeout = 5.0f;    // Configurable per-generation
    float m_steeringVariance = 0.0f;
    float m_lastSteering = 0.0f;
    int m_steeringChanges = 0;
    float m_highSpeedTime = 0.0f;
    Vector3 m_lastPosition = {};
};
