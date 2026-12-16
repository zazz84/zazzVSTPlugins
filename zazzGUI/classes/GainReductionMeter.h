#pragma once

#include <JuceHeader.h>

namespace zazzGUI
{
	//==============================================================================
	template <typename T, typename = std::enable_if_t<std::is_floating_point_v<T>>>
	class HoldEnvelopeFollower
	{
	public:
		HoldEnvelopeFollower() = default;
		~HoldEnvelopeFollower() = default;

		inline void init(const int sampleRate)
		{
			m_sampleRate = sampleRate;
		}
		inline void set(const T attackTimeMS, const T releaseTimeMS, const T holdTimeMS)
		{
			m_attackCoef = exp(T(-1000.0) / (attackTimeMS * static_cast<T>(m_sampleRate)));
			m_releaseCoef = exp(T(-1000.0) / (releaseTimeMS * static_cast<T>(m_sampleRate)));

			m_holdTimeSamples = static_cast<int>(T(0.001) * holdTimeMS * static_cast<T>(m_sampleRate));
		};
		inline void setHoldTime(const T holdTimeMS)
		{
			m_holdTimeSamples = static_cast<int>(T(0.001) * holdTimeMS * static_cast<T>(m_sampleRate));
		}
		inline void setHoldTimeSamples(const int holdTimeSamples)
		{
			m_holdTimeSamples = holdTimeSamples;
		}

		T process(T in)
		{
			const T inRectified = std::abs(in);

			// Branching logic
			if (inRectified > m_outLast)
			{
				m_outLast = m_attackCoef * (m_outLast - inRectified) + inRectified;
				m_holdCounter = m_holdTimeSamples; // Reset hold counter
			}
			else
			{
				if (m_holdCounter > 0)
				{
					m_holdCounter--; // Hold the envelope
				}
				else
				{
					m_outLast = m_releaseCoef * (m_outLast - inRectified) + inRectified;
				}
			}

			return m_outLast;

		};

	protected:
		T m_attackCoef = T(0.0);
		T m_releaseCoef = T(0.0);
		T m_outLast = T(0.0);
		int m_sampleRate = 48000;
		int m_holdTimeSamples = 0;
		int m_holdCounter = 0;
	};

	//==============================================================================
	class GainReductionMeterComponent : public juce::Component
	{
	public:
		GainReductionMeterComponent(const int sampleRate = 30)
		{
			m_smoother.init(sampleRate);
			m_smoother.set(0.0f, 150.0f, 50.0f);
			m_smootherText.init(sampleRate);
			m_smootherText.set(0.0f, 150.0f, 400.0f);
		}
		~GainReductionMeterComponent()
		{
		}

		__forceinline float remap(float value, float inMin, float inMax, float outMin, float outMax) noexcept
		{
			if (value <= inMin)
			{
				return outMin;
			}
			else if (value >= inMax)
			{
				return outMax;
			}
			else
			{
				return outMin + (value - inMin) * (outMax - outMin) / (inMax - inMin);
			}
		};

		static const int SMALL_LOD_WIDTH_LIMIT = 28;

		inline void paint(juce::Graphics& g) override
		{
			//SIZE: 2 x n

			const auto width = getWidth();
			const auto height = getHeight();

			const auto pixelSize = width / 2;
			const auto pixelSizeHalf = width / 4;

			const auto meterWidth = pixelSize;
			const auto meterHeight = height - pixelSize;

			juce::Rectangle<int> bounds;

			const auto xPos = pixelSize / 2;
			auto yPos = 0;

			// Draw meter name
			if (pixelSize > SMALL_LOD_WIDTH_LIMIT)
			{
				bounds.setSize(pixelSize, pixelSizeHalf);
				bounds.setPosition(xPos, yPos);
				g.setColour(juce::Colours::white);
				g.drawText("GR", bounds, juce::Justification::centred);
			}

			// Draw meter background	
			bounds.setSize(meterWidth, meterHeight);

			yPos += pixelSizeHalf;
			bounds.setPosition(xPos, yPos);

			g.setColour(juce::Colours::black);
			g.setOpacity(0.5f);
			g.fillRect(bounds);

			const float levelNormalized = remap(m_gainReduction, m_gainReductionMin, m_gainReductionMax, 0.0f, 1.0f);

			// Smooth normalized level
			const float levelNormalizedSmooth = m_smoother.process(levelNormalized);

			// Draw marker line
			const auto heightMin = static_cast<int>(static_cast<float>(meterHeight * levelNormalizedSmooth));
			const auto lineHeight = 2;
			bounds.setSize(pixelSize, lineHeight);
			bounds.setPosition(xPos, yPos + heightMin);
			g.setColour(juce::Colours::white);
			g.setOpacity(1.0f);
			g.fillRect(bounds);

			// Draw maximum gain reduction value
			const float gainSmooth = m_smootherText.process(m_gainReduction);

			if (pixelSize > SMALL_LOD_WIDTH_LIMIT)
			{
				bounds.setSize(meterWidth, pixelSizeHalf);
				bounds.setPosition(xPos, yPos + meterHeight);
				g.drawText(juce::String(gainSmooth, 1), bounds, juce::Justification::centred);
			}

			// Draw background gain reduction bar
			bounds.setSize(pixelSize, heightMin);
			bounds.setPosition(xPos, yPos);
			g.setColour(juce::Colours::white);

			g.setOpacity(0.5f);
			g.fillRect(bounds);
		}
		inline void setGainReduction(const float gainReduction)
		{
			m_gainReduction = gainReduction;
		}

		inline void setGainReductionMinMax(const float gainReductionMin, const float gainReductionMax)
		{
			m_gainReductionMin = gainReductionMin;
			m_gainReductionMax = gainReductionMax;
		}

	private:
		HoldEnvelopeFollower<float> m_smoother;
		HoldEnvelopeFollower<float> m_smootherText;

		float m_gainReduction = 0.0f;

		float m_gainReductionMin = 0.0f;
		float m_gainReductionMax = 36.0f;
	};
}