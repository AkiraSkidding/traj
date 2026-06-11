#pragma once
#include <vector>
#include <cmath>
#include <random>
#include <fstream>
#include <string>
#include <algorithm>

/// Simple feedforward neural network for the racing AI.
/// Inputs: road sensors (distances to edges), speed, angle to road direction
/// Outputs: steering, throttle, brake
class NeuralNet {
public:
    NeuralNet() = default;

    /// Create a network with given topology (e.g. {9, 16, 12, 3})
    void create(const std::vector<int>& topology);

    /// Randomize all weights and biases
    void randomize(float range = 1.0f);

    /// Feed inputs through the network and get outputs
    /// @param inputs  Input values (must match topology[0] size)
    /// @return Output values (size = topology.back())
    std::vector<float> forward(const std::vector<float>& inputs) const;

    /// Get all weights as a flat vector (for genetic algorithm)
    std::vector<float> getWeights() const;

    /// Set all weights from a flat vector
    void setWeights(const std::vector<float>& weights);

    /// Get total number of weights (connections + biases)
    int getWeightCount() const { return m_totalWeights; }

    /// Get the network topology
    const std::vector<int>& getTopology() const { return m_topology; }

    /// Save network to file
    void save(const std::string& filename) const;

    /// Load network from file
    bool load(const std::string& filename);

    /// Create a mutated copy
    NeuralNet mutate(float mutationRate, float mutationStrength) const;

    /// Crossover two networks
    static NeuralNet crossover(const NeuralNet& a, const NeuralNet& b);

private:
    std::vector<int> m_topology;
    // Weights stored per layer: m_weights[layer][toNeuron][fromNeuron]
    std::vector<std::vector<std::vector<float>>> m_weights;
    // Biases per layer: m_biases[layer][neuron]
    std::vector<std::vector<float>> m_biases;
    int m_totalWeights = 0;

    /// Activation function (tanh for hidden, sigmoid/tanh for output)
    static float activate(float x) { return std::tanh(x); }
};
