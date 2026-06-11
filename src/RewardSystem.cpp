#include "RewardSystem.h"
#include <algorithm>
#include <cmath>

void RewardSystem::reset() {
    m_totalScore = 0.0f;
    m_smoothedRate = 0.0f;
    m_rawRate = 0.0f;
    m_multiplier = 1.0f;
    m_cleanTime = 0.0f;
    m_gripPenalty = 0.0f;
    m_speedBonus = 0.0f;
    m_prevSpeed = 0.0f;
    m_recentEvents.clear();
}

void RewardSystem::update(
    float speed, float maxSpeed, float gripLevel, float slipAngle,
    bool isOnTrack, bool isCorner, float deltaTime
) {
    if (deltaTime <= 0.0f || deltaTime > 0.5f) return;

    float frameReward = 0.0f;
    bool hadPenalty = false;

    float speedRatio = speed / std::max(maxSpeed, 1.0f);
    frameReward += SPEED_REWARD_BASE * speedRatio * speedRatio * deltaTime;
    m_speedBonus = speedRatio;

    float speedDelta = speed - m_prevSpeed;
    if (speedDelta > 0.5f) {
        frameReward += SPEED_GAIN_BONUS * (speedDelta / maxSpeed) * deltaTime;
    }

    if (isCorner && speedRatio > 0.5f) {
        frameReward += CORNER_SPEED_BONUS * speedRatio * deltaTime;
    }

    if (gripLevel < 0.7f) {
        float gripDeficit = 1.0f - gripLevel;
        frameReward += GRIP_LOSS_PENALTY * gripDeficit * deltaTime;
        m_gripPenalty = gripDeficit;
        hadPenalty = true;
    } else {
        m_gripPenalty = std::max(0.0f, m_gripPenalty - deltaTime * 2.0f);
    }

    if (!isOnTrack) {
        frameReward += OFF_TRACK_PENALTY * deltaTime;
        hadPenalty = true;
    }

    if (!hadPenalty && speed > 5.0f) {
        m_cleanTime += deltaTime;
        m_multiplier = std::min(MAX_MULTIPLIER, 1.0f + m_cleanTime * CLEAN_STREAK_RATE);
    } else if (hadPenalty) {
        m_multiplier = std::max(1.0f, m_multiplier - MULTIPLIER_DECAY * deltaTime);
        m_cleanTime = 0.0f;
    }

    if (frameReward > 0) frameReward *= m_multiplier;

    m_totalScore += frameReward;
    if (m_totalScore < 0.0f) m_totalScore = 0.0f;

    m_rawRate = frameReward / deltaTime;
    m_smoothedRate = m_smoothedRate * 0.9f + m_rawRate * 0.1f;
    m_prevSpeed = speed;
}

void RewardSystem::addEvent(float value, const char* reason) {
    RewardEvent evt;
    evt.value = value;
    evt.reason = reason;
    m_recentEvents.push_back(evt);
    while (m_recentEvents.size() > MAX_EVENTS) m_recentEvents.pop_front();
}
