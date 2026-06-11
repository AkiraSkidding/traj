#include "Evolution.h"
#include <algorithm>
#include <random>
#include <numeric>
#include <cstdio>

static std::mt19937& getRng() {
    static std::mt19937 rng(std::random_device{}());
    return rng;
}

void Evolution::initialize(const EvolutionConfig& config) {
    m_config = config;
    m_population.resize(config.populationSize);
    m_currentAgentIdx = 0;
    m_generation = 1;
    m_bestFitnessEver = 0.0f;
    m_currentMutationRate = config.mutationRate;
    m_currentMutationStrength = config.mutationStrength;
    m_hallOfFame.clear();
    m_fitnessHistory.clear();
    m_lastGenStats = {};

    for (auto& agent : m_population) {
        agent.initialize(config.topology);
    }
}

Agent& Evolution::getCurrentAgent() {
    return m_population[m_currentAgentIdx];
}

const Agent& Evolution::getCurrentAgent() const {
    return m_population[m_currentAgentIdx];
}

bool Evolution::nextAgent() {
    m_currentAgentIdx++;
    if (m_currentAgentIdx >= static_cast<int>(m_population.size())) {
        return true; // Generation complete
    }
    m_population[m_currentAgentIdx].reset();
    return false;
}

const Agent& Evolution::getBestAgent() const {
    return m_population[m_bestAgentIdx];
}

float Evolution::getStuckTimeout() const {
    // Progressive stuck timeout: more lenient in early generations
    // Gen 1-5: config.stuckTimeout + 3s
    // Gen 6-20: config.stuckTimeout + 1s
    // Gen 20+: config.stuckTimeout
    if (m_generation <= 5) {
        return m_config.stuckTimeout + 3.0f;
    } else if (m_generation <= 20) {
        float extra = 1.0f * (20 - m_generation) / 15.0f;
        return m_config.stuckTimeout + extra;
    }
    return m_config.stuckTimeout;
}

void Evolution::evolve() {
    // ─── Collect Statistics ──────────────────────────────────────────────────

    float bestFitness = 0.0f;
    float worstFitness = 1e9f;
    float totalFitness = 0.0f;
    float totalSpeed = 0.0f;
    float totalDist = 0.0f;
    float totalTime = 0.0f;
    int crashes = 0;

    for (int i = 0; i < static_cast<int>(m_population.size()); ++i) {
        float f = m_population[i].getFitness();
        totalFitness += f;
        totalSpeed += m_population[i].getAvgSpeed();
        totalDist += m_population[i].getDistanceTraveled();
        totalTime += m_population[i].getTimeSurvived();
        if (m_population[i].isDead()) crashes++;

        if (f > bestFitness) {
            bestFitness = f;
            m_bestAgentIdx = i;
        }
        if (f < worstFitness) {
            worstFitness = f;
        }
    }

    int popSize = static_cast<int>(m_population.size());
    m_avgFitness = totalFitness / popSize;

    // Update generation stats
    m_lastGenStats.generation = m_generation;
    m_lastGenStats.bestFitness = bestFitness;
    m_lastGenStats.avgFitness = m_avgFitness;
    m_lastGenStats.worstFitness = worstFitness;
    m_lastGenStats.avgSpeed = totalSpeed / popSize;
    m_lastGenStats.avgDistance = totalDist / popSize;
    m_lastGenStats.avgSurvivalTime = totalTime / popSize;
    m_lastGenStats.crashCount = crashes;
    m_lastGenStats.mutationRate = m_currentMutationRate;

    // Track fitness history
    m_fitnessHistory.push_back(bestFitness);
    if (m_fitnessHistory.size() > 100) {
        m_fitnessHistory.erase(m_fitnessHistory.begin());
    }

    // ─── Update Hall of Fame ─────────────────────────────────────────────────

    if (bestFitness > m_bestFitnessEver) {
        m_bestFitnessEver = bestFitness;
        saveBest("best_brain.bin");
    }
    updateHallOfFame(m_population[m_bestAgentIdx]);

    // ─── Adapt Mutation ─────────────────────────────────────────────────────

    if (m_config.adaptiveMutation) {
        adaptMutation();
    }

    // ─── Create Next Generation ─────────────────────────────────────────────

    createNextGeneration();

    m_generation++;
    m_currentAgentIdx = 0;
    m_population[0].reset();
}

void Evolution::createNextGeneration() {
    int popSize = static_cast<int>(m_population.size());
    int eliteCount = std::max(1, static_cast<int>(popSize * m_config.eliteRatio));

    // Sort by fitness (descending)
    std::vector<int> indices(popSize);
    std::iota(indices.begin(), indices.end(), 0);
    std::sort(indices.begin(), indices.end(), [this](int a, int b) {
        return m_population[a].getFitness() > m_population[b].getFitness();
    });

    std::vector<Agent> newPop;
    newPop.reserve(popSize);

    // Keep elites unchanged
    for (int i = 0; i < eliteCount; ++i) {
        Agent elite;
        elite.initialize(m_config.topology);
        elite.setBrain(m_population[indices[i]].getBrain());
        newPop.push_back(elite);
    }

    // Occasionally inject hall of fame members (every 10 generations)
    std::uniform_real_distribution<float> dist(0.0f, 1.0f);
    auto& rng = getRng();

    if (m_generation % 10 == 0 && !m_hallOfFame.empty()) {
        for (const auto& hof : m_hallOfFame) {
            if (static_cast<int>(newPop.size()) >= popSize) break;
            Agent hofAgent;
            hofAgent.initialize(m_config.topology);
            // Inject with slight mutation so it's not identical
            NeuralNet mutated = hof.brain.mutate(0.1f, 0.2f);
            hofAgent.setBrain(mutated);
            newPop.push_back(hofAgent);
        }
    }

    // Fill rest with offspring
    while (static_cast<int>(newPop.size()) < popSize) {
        int parentA = tournamentSelect();

        Agent child;
        child.initialize(m_config.topology);

        if (dist(rng) < m_config.crossoverRate) {
            // Crossover
            int parentB = tournamentSelect();
            NeuralNet childBrain = NeuralNet::crossover(
                m_population[parentA].getBrain(),
                m_population[parentB].getBrain()
            );
            // Also mutate the crossover result (at half rate)
            childBrain = childBrain.mutate(
                m_currentMutationRate * 0.5f,
                m_currentMutationStrength * 0.5f
            );
            child.setBrain(childBrain);
        } else {
            // Mutation only
            NeuralNet childBrain = m_population[parentA].getBrain().mutate(
                m_currentMutationRate, m_currentMutationStrength
            );
            child.setBrain(childBrain);
        }

        newPop.push_back(child);
    }

    m_population = newPop;
}

int Evolution::tournamentSelect(int tournamentSize) const {
    int popSize = static_cast<int>(m_population.size());
    std::uniform_int_distribution<int> dist(0, popSize - 1);
    auto& rng = getRng();

    int best = dist(rng);
    float bestFitness = m_population[best].getFitness();

    for (int i = 1; i < tournamentSize; ++i) {
        int candidate = dist(rng);
        float f = m_population[candidate].getFitness();
        if (f > bestFitness) {
            best = candidate;
            bestFitness = f;
        }
    }

    return best;
}

void Evolution::saveBest(const std::string& filename) const {
    if (m_bestAgentIdx >= 0 && m_bestAgentIdx < static_cast<int>(m_population.size())) {
        m_population[m_bestAgentIdx].getBrain().save(filename);
    }
}

bool Evolution::loadBrain(const std::string& filename) {
    NeuralNet brain;
    if (!brain.load(filename)) return false;

    // Set it as the current agent's brain
    m_population[0].setBrain(brain);
    m_currentAgentIdx = 0;
    m_playMode = true;
    return true;
}

void Evolution::updateHallOfFame(const Agent& best) {
    float fitness = best.getFitness();

    // Check if this brain is better than worst in hall of fame
    if (static_cast<int>(m_hallOfFame.size()) < HALL_OF_FAME_SIZE) {
        HallOfFameEntry entry;
        entry.brain = best.getBrain();
        entry.fitness = fitness;
        entry.generation = m_generation;
        m_hallOfFame.push_back(entry);
    } else {
        // Find worst in hall of fame
        int worstIdx = 0;
        for (int i = 1; i < static_cast<int>(m_hallOfFame.size()); ++i) {
            if (m_hallOfFame[i].fitness < m_hallOfFame[worstIdx].fitness) {
                worstIdx = i;
            }
        }
        if (fitness > m_hallOfFame[worstIdx].fitness) {
            m_hallOfFame[worstIdx].brain = best.getBrain();
            m_hallOfFame[worstIdx].fitness = fitness;
            m_hallOfFame[worstIdx].generation = m_generation;
        }
    }
}

void Evolution::adaptMutation() {
    // Decay mutation over time — exploration → exploitation
    m_currentMutationRate *= m_config.mutationDecayRate;
    m_currentMutationStrength *= m_config.mutationDecayRate;

    // Don't go below minimum
    m_currentMutationRate = std::max(m_currentMutationRate, m_config.minMutationRate);
    m_currentMutationStrength = std::max(m_currentMutationStrength, m_config.minMutationStrength);

    // If fitness is stagnant (no improvement for 10 generations), boost mutation
    if (m_fitnessHistory.size() >= 10) {
        float recent = m_fitnessHistory.back();
        float tenAgo = m_fitnessHistory[m_fitnessHistory.size() - 10];

        if (recent <= tenAgo * 1.01f) {
            // Stagnant! Increase mutation to explore
            m_currentMutationRate = std::min(m_currentMutationRate * 1.5f, m_config.mutationRate);
            m_currentMutationStrength = std::min(m_currentMutationStrength * 1.3f, m_config.mutationStrength);
            printf("  [!] Fitness stagnant — boosting mutation to %.2f/%.2f\n",
                   m_currentMutationRate, m_currentMutationStrength);
        }
    }
}
