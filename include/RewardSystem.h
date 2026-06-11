#pragma once
#include "Vector3.h"
#include <deque>

/// The reward system tracks AI driving performance.
/// - Gains points for maintaining/increasing speed
/// - Loses points for grip loss (oversteer, understeer, wheel spin)
/// - Bonus for clean cornering at high speed
/// - Penalty for going off-track or collisions
struct RewardEvent {
    float value = 0.0f;       // Positive = reward, negative = penalty
    float timestamp = 0.0f;   // When it happened (game time)
    const char* reason = "";  // Short description
};

/// Tracks and computes the AI's performance reward score in real-time.
class RewardSystem {
public:
    RewardSystem() = default;

    /// Reset the reward system
    void reset();

    /// Update the reward system each frame
    /// @param speed         Current speed (m/s)
    /// @param maxSpeed      Maximum expected speed (m/s)
    /// @param gripLevel     Average wheel traction (0-1, 1=full grip)
    /// @param slipAngle     Current slip angle (degrees, 0=perfect)
    /// @param isOnTrack     Whether the vehicle is on the racing surface
    /// @param isCorner      Whether currently in a corner
    /// @param deltaTime     Frame time (seconds)
    void update(
        float speed,
        float maxSpeed,
        float gripLevel,
        float slipAngle,
        bool isOnTrack,
        bool isCorner,
        float deltaTime
    );

    /// Get the current total score
    float getScore() const { return m_totalScore; }

    /// Get the score change rate (points per second, smoothed)
    float getScoreRate() const { return m_smoothedRate; }

    /// Get the current multiplier (based on streak)
    float getMultiplier() const { return m_multiplier; }

    /// Get recent events for display
    const std::deque<RewardEvent>& getRecentEvents() const { return m_recentEvents; }

    /// Get the current grip penalty level (0=no penalty, 1=max penalty)
    float getGripPenaltyLevel() const { return m_gripPenalty; }

    /// Get the speed bonus level (0=no bonus, 1=max bonus)
    float getSpeedBonusLevel() const { return m_speedBonus; }

private:
    float m_totalScore = 0.0f;
    float m_smoothedRate = 0.0f;    // Points/second (smoothed)
    float m_rawRate = 0.0f;         // Points/second (raw this frame)
    float m_multiplier = 1.0f;      // Streak multiplier
    float m_cleanTime = 0.0f;       // Seconds of clean driving (no grip loss)
    float m_gripPenalty = 0.0f;     // Current grip penalty intensity
    float m_speedBonus = 0.0f;      // Current speed bonus intensity
    float m_prevSpeed = 0.0f;       // Previous frame speed

    // Reward parameters
    static constexpr float SPEED_REWARD_BASE = 10.0f;     // Points/sec at max speed
    static constexpr float SPEED_GAIN_BONUS = 5.0f;       // Bonus for accelerating
    static constexpr float CORNER_SPEED_BONUS = 15.0f;    // Bonus for fast cornering
    static constexpr float GRIP_LOSS_PENALTY = -20.0f;    // Penalty/sec for grip loss
    static constexpr float SLIP_PENALTY_RATE = -8.0f;     // Penalty per degree of slip
    static constexpr float OFF_TRACK_PENALTY = -30.0f;    // Penalty/sec off track
    static constexpr float CLEAN_STREAK_RATE = 0.1f;      // Multiplier increase per second of clean driving
    static constexpr float MAX_MULTIPLIER = 3.0f;
    static constexpr float MULTIPLIER_DECAY = 0.5f;       // How fast multiplier drops on penalty

    std::deque<RewardEvent> m_recentEvents;
    static constexpr size_t MAX_EVENTS = 8;

    /// Add a reward event
    void addEvent(float value, const char* reason);
};
