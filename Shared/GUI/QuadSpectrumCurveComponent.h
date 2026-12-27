#pragma once
#include <vector>
#include <cmath>
#include <cstdint>
#include <JuceHeader.h>

#include "../../../zazzVSTPlugins/Shared/GUI/BaseSpectrumCurveComponent.h"

/**
	QuadSpectrumCurveComponent
	Draws a logarithmic-frequency, dB-scaled spectrum with 4 curves.
	Input: linear FFT gains from SpectrumMatchFFTDetect
*/
class QuadSpectrumCurveComponent : public BaseSpectrumCurveComponent
{
public:
	QuadSpectrumCurveComponent() = default;
	~QuadSpectrumCurveComponent() = default;

	enum class SpectrumIndex
	{
		SourceSpectrum1 = 0,
		SourceSpectrum2 = 1,
		SourceSpectrum3 = 2,
		TargetSpectrum = 3
	};

	void setSpectrum(const std::vector<float>& spectrum, const SpectrumIndex spectrumIndex)
	{
		const int index = static_cast<int>(spectrumIndex);
		m_spectrum[index].resize(spectrum.size());
		std::copy(spectrum.begin(), spectrum.end(), m_spectrum[index].begin());
		repaint();
	}

	void clearSpectrum(const SpectrumIndex spectrumIndex)
	{
		const int index = static_cast<int>(spectrumIndex);
		if (index < 0 || index >= 4 || m_spectrum[index].empty())
			return;

		m_spectrum[index].clear();
		repaint();
	}

	void setSpectrumEnabled(const SpectrumIndex spectrumIndex, const bool enabled)
	{
		const int index = static_cast<int>(spectrumIndex);
		if (index < 0 || index >= 4)
			return;

		const auto bit = static_cast<std::uint8_t>(1u << index);
		const bool currentlyEnabled = (m_spectrumMask & bit) != 0;
		if (currentlyEnabled == enabled)
			return;

		if (enabled)
			m_spectrumMask |= bit;
		else
			m_spectrumMask &= static_cast<std::uint8_t>(~bit);

		repaint();
	}

protected:
	void drawSpectrum(juce::Graphics& g, juce::Rectangle<float> area) override
	{
		// Spectrum 0 (yellow)
		const auto& spectrum1 = getSpectrum(SpectrumIndex::SourceSpectrum1);
		if (isSpectrumEnabled(SpectrumIndex::SourceSpectrum1) && !spectrum1.empty())
		{
			juce::Path path1;
			path1.startNewSubPath(mapX(m_firstBin, area), mapY(spectrum1[m_firstBin], area));

			for (int i = m_firstBin + 1; i < m_lastBin; i++)
			{
				const float x = mapX(i, area);
				const float y = mapY(spectrum1[i], area);

				path1.lineTo(x, y);
			}

			g.setColour(juce::Colours::yellow);
			g.strokePath(path1, juce::PathStrokeType(1.0f));
		}

		// Spectrum 1 (orange)
		const auto& spectrum2 = getSpectrum(SpectrumIndex::SourceSpectrum2);
		if (isSpectrumEnabled(SpectrumIndex::SourceSpectrum2) && !spectrum2.empty())
		{
			juce::Path path2;
			path2.startNewSubPath(mapX(m_firstBin, area), mapY(spectrum2[m_firstBin], area));

			for (int i = m_firstBin + 1; i < m_lastBin; i++)
			{
				const float x = mapX(i, area);
				const float y = mapY(spectrum2[i], area);

				path2.lineTo(x, y);
			}

			g.setColour(juce::Colours::orange);
			g.strokePath(path2, juce::PathStrokeType(1.0f));
		}

		// Spectrum 2 (cyan)
		const auto& spectrum3 = getSpectrum(SpectrumIndex::SourceSpectrum3);
		if (isSpectrumEnabled(SpectrumIndex::SourceSpectrum3) && !spectrum3.empty())
		{
			juce::Path path3;
			path3.startNewSubPath(mapX(m_firstBin, area), mapY(spectrum3[m_firstBin], area));

			for (int i = m_firstBin + 1; i < m_lastBin; i++)
			{
				const float x = mapX(i, area);
				const float y = mapY(spectrum3[i], area);

				path3.lineTo(x, y);
			}

			g.setColour(juce::Colours::cyan);
			g.strokePath(path3, juce::PathStrokeType(1.0f));
		}

		// Spectrum 3 (white)
		const auto& spectrum4 = getSpectrum(SpectrumIndex::TargetSpectrum);
		if (isSpectrumEnabled(SpectrumIndex::TargetSpectrum) && !spectrum4.empty())
		{
			juce::Path path4;
			path4.startNewSubPath(mapX(m_firstBin, area), mapY(spectrum4[m_firstBin], area));

			for (int i = m_firstBin + 1; i < m_lastBin; i++)
			{
				const float x = mapX(i, area);
				const float y = mapY(spectrum4[i], area);

				path4.lineTo(x, y);
			}

			g.setColour(juce::Colours::white);
			g.strokePath(path4, juce::PathStrokeType(1.0f));
		}
	}

private:
	const std::vector<float>& getSpectrum(const SpectrumIndex spectrumIndex) const
	{
		return m_spectrum[static_cast<int>(spectrumIndex)];
	}
	bool isSpectrumEnabled(const SpectrumIndex spectrumIndex) const
	{
		const int index = static_cast<int>(spectrumIndex);
		return (m_spectrumMask & (1u << index)) != 0;
	}

	std::vector<float> m_spectrum[4];
	std::uint8_t m_spectrumMask = 0b00001111;	// All spectrums enabled by default

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(QuadSpectrumCurveComponent)
};
