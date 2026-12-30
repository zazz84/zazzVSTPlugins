#pragma once
#include <vector>
#include <cmath>
#include <JuceHeader.h>

#include "../../../zazzVSTPlugins/Shared/GUI/BaseSpectrumCurveComponent.h"

/**
	SpectrumCurveComponent
	Draws a logarithmic-frequency, dB-scaled spectrum.
	Input: linear FFT gains from SpectrumMatchFFTDetect
*/
class DualSpectrumCurveComponent : public BaseSpectrumCurveComponent
{
public:
	DualSpectrumCurveComponent() = default;
	~DualSpectrumCurveComponent() = default;

	void setSpectrum(const std::vector<float>& spectrum, const bool targetSpectrum = false)
	{		
		const int spectrumIndex = static_cast<int>(targetSpectrum);
		m_spectrum[spectrumIndex].resize(spectrum.size());
		std::copy(spectrum.begin(), spectrum.end(), m_spectrum[spectrumIndex].begin());
		repaint();
	}

protected:
	void drawSpectrum(juce::Graphics& g, juce::Rectangle<float> area) override
	{
		// Spectrum 0
		if (!m_spectrum[0].empty())
		{			
			juce::Path path1;
			bool previousPointInRange = false;
			for (int i = m_firstBin; i < m_lastBin; i++)
				appendSpectrumPoint(path1, mapX(i, area), m_spectrum[0][i], area, previousPointInRange);

			g.setColour(juce::Colours::yellow);
			g.strokePath(path1, juce::PathStrokeType(1.0f));
		}
		
		// Spectrum 1
		if (!m_spectrum[1].empty())
		{
			juce::Path path2;
			bool previousPointInRange = false;
			for (int i = m_firstBin; i < m_lastBin; i++)
				appendSpectrumPoint(path2, mapX(i, area), m_spectrum[1][i], area, previousPointInRange);

			g.setColour(juce::Colours::white);
			g.strokePath(path2, juce::PathStrokeType(1.0f));
		}
	}

private:
	std::vector<float> m_spectrum[2];

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DualSpectrumCurveComponent)
};


/**
	SpectrumCurveComponent
	Draws a logarithmic-frequency, dB-scaled spectrum.
	Input: linear FFT gains from SpectrumMatchFFTDetect
*/
class TrippleSpectrumCurveComponent : public BaseSpectrumCurveComponent
{
public:
	TrippleSpectrumCurveComponent() = default;
	~TrippleSpectrumCurveComponent() = default;

	enum class SpectrumIndex
	{
		SourceSpectrum1 = 0,
		SourceSpectrum2 = 1,
		TargetSpectrum = 2
	};

	void setSpectrum(const std::vector<float>& spectrum, const SpectrumIndex spectrumIndex)
	{
		const int index = static_cast<int>(spectrumIndex);
		m_spectrum[index].resize(spectrum.size());
		std::copy(spectrum.begin(), spectrum.end(), m_spectrum[index].begin());
		repaint();
	}

protected:
	void drawSpectrum(juce::Graphics& g, juce::Rectangle<float> area) override
	{
		// Spectrum 0
		if (!m_spectrum[0].empty())
		{
			juce::Path path1;
			bool previousPointInRange = false;
			for (int i = m_firstBin; i < m_lastBin; i++)
				appendSpectrumPoint(path1, mapX(i, area), m_spectrum[0][i], area, previousPointInRange);

			g.setColour(juce::Colours::yellow);
			g.strokePath(path1, juce::PathStrokeType(1.0f));
		}

		// Spectrum 1
		if (!m_spectrum[1].empty())
		{
			juce::Path path2;
			bool previousPointInRange = false;
			for (int i = m_firstBin; i < m_lastBin; i++)
				appendSpectrumPoint(path2, mapX(i, area), m_spectrum[1][i], area, previousPointInRange);

			g.setColour(juce::Colours::orange);
			g.strokePath(path2, juce::PathStrokeType(1.0f));
		}

		// Spectrum 2
		if (!m_spectrum[2].empty())
		{
			juce::Path path3;
			bool previousPointInRange = false;
			for (int i = m_firstBin; i < m_lastBin; i++)
				appendSpectrumPoint(path3, mapX(i, area), m_spectrum[2][i], area, previousPointInRange);

			g.setColour(juce::Colours::white);
			g.strokePath(path3, juce::PathStrokeType(1.0f));
		}
	}

private:
	std::vector<float> m_spectrum[3];

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrippleSpectrumCurveComponent)
};