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
			bool previousPointInRange = false;
			for (int i = m_firstBin; i < juce::jmin(m_lastBin, static_cast<int>(spectrum1.size())); i++)
				appendSpectrumPoint(path1, mapX(i, area), spectrum1[static_cast<size_t>(i)], area, previousPointInRange);

			g.setColour(juce::Colours::yellow);
			g.strokePath(path1, juce::PathStrokeType(1.0f));
		}

		// Spectrum 1 (orange)
		const auto& spectrum2 = getSpectrum(SpectrumIndex::SourceSpectrum2);
		if (isSpectrumEnabled(SpectrumIndex::SourceSpectrum2) && !spectrum2.empty())
		{
			juce::Path path2;
			bool previousPointInRange = false;
			for (int i = m_firstBin; i < juce::jmin(m_lastBin, static_cast<int>(spectrum2.size())); i++)
				appendSpectrumPoint(path2, mapX(i, area), spectrum2[static_cast<size_t>(i)], area, previousPointInRange);

			g.setColour(juce::Colours::orange);
			g.strokePath(path2, juce::PathStrokeType(1.0f));
		}

		// Spectrum 2 (cyan)
		const auto& spectrum3 = getSpectrum(SpectrumIndex::SourceSpectrum3);
		if (isSpectrumEnabled(SpectrumIndex::SourceSpectrum3) && !spectrum3.empty())
		{
			juce::Path path3;
			bool previousPointInRange = false;
			for (int i = m_firstBin; i < juce::jmin(m_lastBin, static_cast<int>(spectrum3.size())); i++)
				appendSpectrumPoint(path3, mapX(i, area), spectrum3[static_cast<size_t>(i)], area, previousPointInRange);

			g.setColour(juce::Colours::cyan);
			g.strokePath(path3, juce::PathStrokeType(1.0f));
		}

		// Spectrum 3 (white)
		const auto& spectrum4 = getSpectrum(SpectrumIndex::TargetSpectrum);
		if (isSpectrumEnabled(SpectrumIndex::TargetSpectrum) && !spectrum4.empty())
		{
			juce::Path path4;
			bool previousPointInRange = false;
			for (int i = m_firstBin; i < juce::jmin(m_lastBin, static_cast<int>(spectrum4.size())); i++)
				appendSpectrumPoint(path4, mapX(i, area), spectrum4[static_cast<size_t>(i)], area, previousPointInRange);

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
