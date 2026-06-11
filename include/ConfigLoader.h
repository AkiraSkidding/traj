#pragma once
#include <string>
#include <unordered_map>
#include <vector>
#include <fstream>
#include <sstream>
#include <algorithm>

/// Lightweight JSON-like config loader. No external deps.
/// Parses config.json into a flat key-value map with dotted paths.
/// e.g. "ai.aggressiveness" -> "0.75"
class ConfigLoader {
public:
    ConfigLoader() = default;

    /// Load config from a JSON file
    bool load(const std::string& filename);

    /// Get a string value
    std::string getString(const std::string& key, const std::string& defaultVal = "") const;

    /// Get a float value
    float getFloat(const std::string& key, float defaultVal = 0.0f) const;

    /// Get an int value
    int getInt(const std::string& key, int defaultVal = 0) const;

    /// Get a bool value
    bool getBool(const std::string& key, bool defaultVal = false) const;

    /// Check if a key exists
    bool hasKey(const std::string& key) const;

    /// Dump all loaded values (for debugging)
    void dump() const;

    // ─── Convenience accessors for known config sections ─────────────────────

    // AI parameters
    float aiAggressiveness() const { return getFloat("ai.aggressiveness", 0.75f); }
    float aiMaxSpeedFraction() const { return getFloat("ai.maxSpeedFraction", 0.95f); }
    int aiLookAheadNodes() const { return getInt("ai.lookAheadNodes", 5); }
    bool aiTractionControl() const { return getBool("ai.enableTractionControl", true); }
    bool aiStabilityControl() const { return getBool("ai.enableStabilityControl", true); }

    // Training parameters
    int trainingPopulationSize() const { return getInt("training.populationSize", 30); }
    float trainingMutationRate() const { return getFloat("training.mutationRate", 0.25f); }
    float trainingMutationStrength() const { return getFloat("training.mutationStrength", 0.6f); }
    float trainingEliteRatio() const { return getFloat("training.eliteRatio", 0.15f); }
    float trainingCrossoverRate() const { return getFloat("training.crossoverRate", 0.3f); }
    float trainingMaxRunTime() const { return getFloat("training.maxRunTime", 25.0f); }
    float trainingStuckTimeout() const { return getFloat("training.stuckTimeout", 5.0f); }

    // Reset method: "chat_command", "keybind", "reverse", "none"
    std::string resetMethod() const { return getString("reset.method", "reverse"); }
    std::string resetChatCommand() const { return getString("reset.chatCommand", "/resetcar"); }
    int resetKeybind() const { return getInt("reset.keybind", 0); }
    float resetWaitTime() const { return getFloat("reset.waitTime", 2.0f); }

    // Capture settings
    int captureWidth() const { return getInt("capture.width", 320); }
    int captureHeight() const { return getInt("capture.height", 180); }
    int captureTickRate() const { return getInt("capture.tickRateMs", 50); }
    int captureNumSensors() const { return getInt("capture.numSensors", 9); }
    int captureRayLength() const { return getInt("capture.rayLength", 120); }
    int captureEdgeThreshold() const { return getInt("capture.edgeThreshold", 30); }

    // Keybinds
    std::string keybindToggleAI() const { return getString("keybinds.toggle_ai_key", "F7"); }
    std::string keybindRecord() const { return getString("keybinds.record_key", "F9"); }
    std::string keybindAggroUp() const { return getString("keybinds.aggro_up_key", "F10"); }
    std::string keybindAggroDown() const { return getString("keybinds.aggro_down_key", "F11"); }
    std::string keybindEmergencyStop() const { return getString("keybinds.emergency_stop_key", "F12"); }

private:
    std::unordered_map<std::string, std::string> m_values;

    /// Simple recursive JSON parser (handles nested objects, strings, numbers, bools)
    void parseObject(const std::string& content, size_t& pos, const std::string& prefix);
    void skipWhitespace(const std::string& s, size_t& pos) const;
    std::string parseString(const std::string& s, size_t& pos) const;
    std::string parseValue(const std::string& s, size_t& pos) const;
};
