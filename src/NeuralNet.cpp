#include "NeuralNet.h"

static std::mt19937& getRng() {
    static std::mt19937 rng(std::random_device{}());
    return rng;
}

void NeuralNet::create(const std::vector<int>& topology) {
    m_topology = topology;
    m_weights.clear();
    m_biases.clear();
    m_totalWeights = 0;

    // Create weight matrices and bias vectors for each layer transition
    for (size_t i = 1; i < topology.size(); ++i) {
        int fromSize = topology[i - 1];
        int toSize = topology[i];

        // Weight matrix: toSize x fromSize
        std::vector<std::vector<float>> layerWeights(toSize, std::vector<float>(fromSize, 0.0f));
        m_weights.push_back(layerWeights);

        // Bias vector: toSize
        std::vector<float> layerBiases(toSize, 0.0f);
        m_biases.push_back(layerBiases);

        m_totalWeights += toSize * fromSize + toSize; // weights + biases
    }
}

void NeuralNet::randomize(float range) {
    std::uniform_real_distribution<float> dist(-range, range);
    auto& rng = getRng();

    for (auto& layer : m_weights) {
        for (auto& neuron : layer) {
            for (auto& w : neuron) {
                w = dist(rng);
            }
        }
    }
    for (auto& layer : m_biases) {
        for (auto& b : layer) {
            b = dist(rng);
        }
    }
}

std::vector<float> NeuralNet::forward(const std::vector<float>& inputs) const {
    if (m_weights.empty()) return {};

    std::vector<float> current = inputs;

    for (size_t layer = 0; layer < m_weights.size(); ++layer) {
        int toSize = static_cast<int>(m_weights[layer].size());
        std::vector<float> next(toSize);

        for (int j = 0; j < toSize; ++j) {
            float sum = m_biases[layer][j];
            int fromSize = static_cast<int>(m_weights[layer][j].size());
            for (int i = 0; i < fromSize && i < static_cast<int>(current.size()); ++i) {
                sum += current[i] * m_weights[layer][j][i];
            }
            next[j] = activate(sum);
        }

        current = next;
    }

    return current;
}

std::vector<float> NeuralNet::getWeights() const {
    std::vector<float> flat;
    flat.reserve(m_totalWeights);

    for (const auto& layer : m_weights) {
        for (const auto& neuron : layer) {
            for (float w : neuron) {
                flat.push_back(w);
            }
        }
    }
    for (const auto& layer : m_biases) {
        for (float b : layer) {
            flat.push_back(b);
        }
    }

    return flat;
}

void NeuralNet::setWeights(const std::vector<float>& weights) {
    int idx = 0;

    for (auto& layer : m_weights) {
        for (auto& neuron : layer) {
            for (auto& w : neuron) {
                if (idx < static_cast<int>(weights.size())) w = weights[idx++];
            }
        }
    }
    for (auto& layer : m_biases) {
        for (auto& b : layer) {
            if (idx < static_cast<int>(weights.size())) b = weights[idx++];
        }
    }
}

void NeuralNet::save(const std::string& filename) const {
    std::ofstream file(filename, std::ios::binary);
    if (!file.is_open()) return;

    // Write topology
    int layers = static_cast<int>(m_topology.size());
    file.write(reinterpret_cast<const char*>(&layers), sizeof(int));
    file.write(reinterpret_cast<const char*>(m_topology.data()), layers * sizeof(int));

    // Write weights
    auto flat = getWeights();
    int count = static_cast<int>(flat.size());
    file.write(reinterpret_cast<const char*>(&count), sizeof(int));
    file.write(reinterpret_cast<const char*>(flat.data()), count * sizeof(float));

    file.close();
}

bool NeuralNet::load(const std::string& filename) {
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open()) return false;

    // Read topology
    int layers = 0;
    file.read(reinterpret_cast<char*>(&layers), sizeof(int));
    if (layers < 2 || layers > 20) return false;

    std::vector<int> topology(layers);
    file.read(reinterpret_cast<char*>(topology.data()), layers * sizeof(int));

    create(topology);

    // Read weights
    int count = 0;
    file.read(reinterpret_cast<char*>(&count), sizeof(int));
    if (count != m_totalWeights) return false;

    std::vector<float> flat(count);
    file.read(reinterpret_cast<char*>(flat.data()), count * sizeof(float));
    setWeights(flat);

    file.close();
    return true;
}

NeuralNet NeuralNet::mutate(float mutationRate, float mutationStrength) const {
    NeuralNet child;
    child.create(m_topology);

    auto weights = getWeights();
    std::normal_distribution<float> noise(0.0f, mutationStrength);
    std::uniform_real_distribution<float> chance(0.0f, 1.0f);
    auto& rng = getRng();

    for (auto& w : weights) {
        if (chance(rng) < mutationRate) {
            w += noise(rng);
            w = std::clamp(w, -3.0f, 3.0f); // Prevent explosion
        }
    }

    child.setWeights(weights);
    return child;
}

NeuralNet NeuralNet::crossover(const NeuralNet& a, const NeuralNet& b) {
    NeuralNet child;
    child.create(a.m_topology);

    auto weightsA = a.getWeights();
    auto weightsB = b.getWeights();
    std::vector<float> childWeights(weightsA.size());

    std::uniform_real_distribution<float> dist(0.0f, 1.0f);
    auto& rng = getRng();

    // Uniform crossover: randomly pick each weight from parent A or B
    for (size_t i = 0; i < childWeights.size(); ++i) {
        childWeights[i] = (dist(rng) < 0.5f) ? weightsA[i] : weightsB[i];
    }

    child.setWeights(childWeights);
    return child;
}
