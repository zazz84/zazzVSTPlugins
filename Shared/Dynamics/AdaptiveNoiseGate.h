#pragma once

#include <atomic>
#include <cmath>
#include <algorithm>
#include "../../../zazzVSTPlugins/Shared/Dynamics/EnvelopeFollowers.h"

class AdaptiveNoiseGate
{
public:
	AdaptiveNoiseGate() {};

	inline void init(const int sampleRate)
	{
		m_sampleRate = static_cast<float>(sampleRate);

		m_levelFollower.init(sampleRate);
		m_floorFollower.init(sampleRate);

		m_levelFollower.set(1.0f, 30.0f);   // gate decision signal
		m_floorFollower.set(80.0f, 80.0f);  // ~mean of |x|, input to floor estimator

		m_floorFallCoef = std::exp(-1.0f / (0.05f * m_sampleRate));   // 50 ms down
		m_riseClosed = dbPerSecToMultiplier(6.0f);                  // gate closed: +6 dB/s
		m_riseOpen = dbPerSecToMultiplier(0.5f);                  // gate open:   +0.5 dB/s
		m_warmupSamples = static_cast<int>(m_sampleRate);

		reset();
		set(1.0f, 80.0f, m_sensitivity, 20.0f);
	}

	inline void reset()
	{
		m_noiseFloor = kTiny;
		m_gain = 0.0f;
		m_gateOpen = false;
		m_holdCounter = 0;
		m_warmupCounter = m_warmupSamples;
	}

	// sensitivity: how many times above the noise floor the signal must be to open the gate
	inline void set(float attackTimeMS, float releaseTimeMS, float sensitivity, float holdTimeMS = 20.0f)
	{
		m_attackCoef = std::exp(-1000.0f / (std::max(0.01f, attackTimeMS) * m_sampleRate));
		m_releaseCoef = std::exp(-1000.0f / (std::max(0.01f, releaseTimeMS) * m_sampleRate));
		m_holdSamples = static_cast<int>(0.001f * holdTimeMS * m_sampleRate);

		m_sensitivity = std::max(1.2f, sensitivity);
		m_openRatio = m_sensitivity;
		m_closeRatio = std::max(1.05f, m_sensitivity * 0.7f);
	}

	inline float process(float in)
	{
		const float level = m_levelFollower.process(in);   // fast, peak-ish
		const float floorInput = m_floorFollower.process(in);   // slow, average-ish

		// --- Noise floor estimation (scale invariant) ---
		if (m_warmupCounter > 0)
		{
			--m_warmupCounter;
			m_noiseFloor = floorInput;
		}
		else if (floorInput < m_noiseFloor)
		{
			m_noiseFloor = floorInput + m_floorFallCoef * (m_noiseFloor - floorInput);
		}
		else
		{
			m_noiseFloor *= m_gateOpen ? m_riseOpen : m_riseClosed;
			m_noiseFloor = std::min(m_noiseFloor, floorInput);   // never above the slow level
		}

		// Floor is limited relative to the signal, never by an absolute value
		m_noiseFloor = std::max(m_noiseFloor, floorInput * kMinFloorRatio);
		m_noiseFloor = std::max(m_noiseFloor, kTiny);

		// --- Adaptive threshold with hysteresis + hold ---
		const float openThreshold = m_noiseFloor * m_openRatio;
		const float closeThreshold = m_noiseFloor * m_closeRatio;

		if (level > openThreshold)
		{
			m_gateOpen = true;
			m_holdCounter = m_holdSamples;
		}
		else if (m_gateOpen)
		{
			if (level >= closeThreshold)
			{
				m_holdCounter = m_holdSamples;
			}
			else if (m_holdCounter > 0)
			{
				--m_holdCounter;
			}
			else
			{
				m_gateOpen = false;
			}
		}

		// --- Gain smoothing ---
		const float target = m_gateOpen ? 1.0f : 0.0f;
		const float coef = (target > m_gain) ? m_attackCoef : m_releaseCoef;
		m_gain = target + coef * (m_gain - target);
		if (!m_gateOpen && m_gain < 1e-5f) m_gain = 0.0f;   // gain only, not signal level

		// Store max for UI
		const float ratio = level / m_noiseFloor;
		if (ratio > m_difference.load(std::memory_order_relaxed))
			m_difference.store(ratio, std::memory_order_relaxed);

		return m_gain * in;
	}

	inline float getDifference() { return m_difference.exchange(0.0f); }
	inline float getNoiseFloor() const { return m_noiseFloor; }

private:
	static constexpr float kTiny = 1e-20f;           // div-by-zero / denormal guard only
	static constexpr float kMinFloorRatio = 0.01f;   // floor >= 1% (-40 dB) of the slow level

	inline float dbPerSecToMultiplier(float dbPerSec) const
	{
		return std::exp(0.115129f * dbPerSec / m_sampleRate);
	}

	BranchingEnvelopeFollower<float> m_levelFollower;
	BranchingEnvelopeFollower<float> m_floorFollower;

	float m_sampleRate = 48000.0f;

	float m_noiseFloor = kTiny;
	float m_floorFallCoef = 0.0f;
	float m_riseClosed = 1.0f;
	float m_riseOpen = 1.0f;

	float m_sensitivity = 5.0f;
	float m_openRatio = 5.0f;
	float m_closeRatio = 3.5f;

	float m_attackCoef = 0.0f;
	float m_releaseCoef = 0.0f;
	float m_gain = 0.0f;

	bool m_gateOpen = false;
	int m_holdSamples = 0;
	int m_holdCounter = 0;
	int m_warmupSamples = 48000;
	int m_warmupCounter = 0;

	std::atomic<float> m_difference{ 0.0f };
};