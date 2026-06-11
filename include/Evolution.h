#pragma once
#include "Agent.h"
#include <vector>
#include <string>
#include <functional>

/// Configuration for the evolutionary algorithm
struct EvolutionConfig {
    int populationSize = 30;         // Number of agents per generation
    float mutationRate = 0.25f;      // Probability of mutating each weight
    float mutationStrength = 0.6f;   // How much to mutate (std dev)
    float eliteRatio = 0.15f;        // Top % kept unchanged
    float crossoverRate = 0.3f;      // Probability of crossover vs mutation
    std::vector<int> topology = { 11, 20, 14, 3 }; // Network shape (9 sensors + speed + angle → hidden → steer/throttle/brake)
    float maxRunTime = 25.0f;        // Max seconds per agent run
    float stuckTimeout = 5.0f;       // Kill agent if stuck for this long
    float minSpeedThreshold = 1.5f;  // Speed below this = "stuck" (m/s)

    // Adaptive mutation parameters
    bool adaptiveMutation = true;    // Decay mutation over generations
    float mutationDecayRate = 0.97f; // Multiply mutation rate by this each gen
    float minMutationRate = 0.05f;   // Floor for mutation rate
    float minMutationStrength = 0.15f; // Floor for mutation strength
};

/// Manages the population of agents and evolves them across generations.
/// This is the core of the Trackmania-style self-learning system.
///
/// v2: Adaptive mutation, hall of fame, generational statistics logging.
class Evolution {
public:
    Evolution() = default;

    /// Initialize the population
    void initialize(const EvolutionConfig& config);

    /// Get the current active agent (the one being evaluated)
    Agent& getCurrentAgent();
    const Agent& getCurrentAgent() const;

    /// Advance to the next agent (called when current agent dies/times out)
    /// Returns true if generation is complete
    bool nextAgent();

    /// Evolve the population (called when all agents in a generation are done)
    void evolve();

    /// Get the best agent from the current or previous generation
    const Agent& getBestAgent() const;

    /// Get the best fitness ever achieved
    float getBestFitnessEver() const { return m_bestFitnessEver; }

    /// Get current generation number
    int getGeneration() const { return m_generation; }

    /// Get current agent index
    int getCurrentAgentIndex() const { return m_currentAgentIdx; }

    /// Get population size
    int getPopulationSize() const { return static_cast<int>(m_population.size()); }

    /// Get average fitness of last generation
    float getAvgFitness() const { return m_avgFitness; }

    /// Get current effective mutation rate (after decay)
    float getCurrentMutationRate() const { return m_currentMutationRate; }

    /// Get current effective mutation strength (after decay)
    float getCurrentMutationStrength() const { return m_currentMutationStrength; }

    /// Get stuck timeout for current generation (can increase over time)
    float getStuckTimeout() const;

    /// Save the best brain to file
    void saveBest(const std::string& filename) const;

    /// Load a brain from file and set it as the active agent
    bool loadBrain(const std::string& filename);

    /// Check if we're in "play best" mode (not training)
    bool isPlayMode() const { return m_playMode; }
    void setPlayMode(bool mode) { m_playMode = mode; }

    /// Get config
    const EvolutionConfig& getConfig() const { return m_config; }

    // ─── Generational Statistics ──────────────────────────────────────────────

    struct GenStats {
        int generation = 0;
        float bestFitness = 0.0f;
        float avgFitness = 0.0f;
        float worstFitness = 0.0f;
        float avgSpeed = 0.0f;
        float avgDistance = 0.0f;
        float avgSurvivalTime = 0.0f;
        int crashCount = 0;
        float mutationRate = 0.0f;
    };

    /// Get stats from the last completed generation
    const GenStats& getLastGenStats() const { return m_lastGenStats; }

    /// Get fitness history (last N generations)
    const std::vector<float>& getFitnessHistory() const { return m_fitnessHistory; }

private:
    EvolutionConfig m_config;
    std::vector<Agent> m_population;
    int m_currentAgentIdx = 0;
    int m_generation = 1;
    float m_bestFitnessEver = 0.0f;
    float m_avgFitness = 0.0f;
    int m_bestAgentIdx = 0;
    bool m_playMode = false;

    // Adaptive mutation state
    float m_currentMutationRate = 0.25f;
    float m_currentMutationStrength = 0.6f;

    // Hall of fame: keep top 3 brains from all time
    struct HallOfFameEntry {
        NeuralNet brain;
        float fitness = 0.0f;
        int generation = 0;
    };
    std::vector<HallOfFameEntry> m_hallOfFame;
    static constexpr int HALL_OF_FAME_SIZE = 3;

    // Statistics
    GenStats m_lastGenStats;
    std::vector<float> m_fitnessHistory; // Best fitness per generation

    /// Select a parent using tournament selection
    int tournamentSelect(int tournamentSize = 5) const;

    /// Create next generation from current population
    void createNextGeneration();

    /// Update hall of fame with current best
    void updateHallOfFame(const Agent& best);

    /// Adapt mutation rates
    void adaptMutation();
};
