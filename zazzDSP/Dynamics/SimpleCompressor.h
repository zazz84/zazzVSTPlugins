#pragma once

namespace zazzDSP
{

	//==============================================================================
	class SimpleCompressor
	{
	public:
		SimpleCompressor() {};

		inline void init(int sampleRate)
		{
			m_envelopeFollower.init(sampleRate);
		}
		inline void set(float attackTimeMS, float releaseTimeMS)
		{
			m_envelopeFollower.set(attackTimeMS, releaseTimeMS);
		}
		inline float getCompressionMultiplier()
		{
			const float compressionMultiplier = m_compressionMultiplier;
			m_compressionMultiplier = 1.0f;
			return compressionMultiplier;
		}
		inline float process(float in)
		{
			const float smooth = m_envelopeFollower.process(std::fabsf(in));
			const float compressionMultiplier = GetCompressionMultiplier(smooth);		
			return compressionMultiplier * in;
		}
		inline float processWithGainReduction(float in)
		{
			const float smooth = m_envelopeFollower.process(std::fabsf(in));
			const float compressionMultiplier = GetCompressionMultiplier(smooth);
			m_compressionMultiplier = fminf(compressionMultiplier, m_compressionMultiplier);
			return compressionMultiplier * in;
		}

	protected:
		static constexpr float compressionMultiplierLUT[11] = { 1.000f, 1.000f, 0.638f, 0.509f, 0.407f, 0.350f, 0.313f, 0.279f, 0.259f, 0.235f, 0.125893f };
		static constexpr float THRESHOLD = 0.1f;
		static constexpr float MIN_COMPRESSION = compressionMultiplierLUT[10];

		inline float GetCompressionMultiplier(float in) // in has to be > 0
		{
			if (in < THRESHOLD)
			{
				return 1.0f;
			}

			if (in > 1.0f)
			{
				return MIN_COMPRESSION;
			}

			const float index = 10.0f * in;
			const int leftIndex = (int)index;
			const float leftValue = compressionMultiplierLUT[leftIndex];
			const float rightValue = compressionMultiplierLUT[leftIndex + 1];

			return leftValue + (index - (float)leftIndex) * (rightValue - leftValue);
		}

		zazzDSP::BranchingEnvelopeFollowerUnsafe<float> m_envelopeFollower;
		float m_compressionMultiplier = 1.0f;
	};
}