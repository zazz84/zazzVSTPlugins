#pragma once
#include <vector>
#include <cmath>
#include <JuceHeader.h>

#include "../../../zazzVSTPlugins/zazzGUI/classes/Colors.h"

/**
	SpectrumCurveComponent
	Draws a logarithmic-frequency, dB-scaled spectrum.
	Input: linear FFT gains from SpectrumMatchFFTDetect
*/
class BaseSpectrumCurveComponent : public juce::Component
{
public:
	BaseSpectrumCurveComponent() = default;
	~BaseSpectrumCurveComponent() = default;

	void setSampleRate(int sampleRate)
	{
		m_sampleRate = sampleRate;

		updateFirstAndLastBin();
	}
	void setFFTSize(const int size)
	{
		m_fftSize = size;

		updateFirstAndLastBin();
	}
	void setMagnitudeRangeDb(float minDb, float maxDb)
	{
		m_minMagnitudeDb = minDb;
		m_maxMagnitudeDb = maxDb;
	}
	void setFrequencyRange(float minF, float maxF)
	{
		m_minFrequency = minF;
		m_maxFrequency = maxF;

		m_logMin = std::log10(minF);
		m_logMax = std::log10(maxF);

		updateFirstAndLastBin();
	}
	void paint(juce::Graphics& g) override
	{
		g.fillAll(zazzGUI::Colors::darkColor);
		g.setColour(juce::Colours::black);
		g.fillRect(getContentArea());

		const auto plotArea = getPlotArea();
		drawGrid(g, plotArea);
		drawAxes(g, plotArea);
		drawSpectrum(g, plotArea);
		drawCursorFrequency(g, plotArea);
	}

	void mouseEnter(const juce::MouseEvent& event) override
	{
		updateCursorPosition(event.position);
	}

	void mouseMove(const juce::MouseEvent& event) override
	{
		updateCursorPosition(event.position);
	}

	void mouseDrag(const juce::MouseEvent& event) override
	{
		updateCursorPosition(event.position);
	}

	void mouseExit(const juce::MouseEvent&) override
	{
		if (m_cursorVisible)
		{
			m_cursorVisible = false;
			repaint();
		}
	}

protected:
	float mapX(int bin, const juce::Rectangle<float>& area) const
	{
		if (bin == m_firstBin)
			return area.getX();

		const float freq =
			static_cast<float>(bin) * static_cast<float>(m_sampleRate)
			/ static_cast<float>(m_fftSize);

		const float normX =
			(std::log10(freq) - m_logMin) / (m_logMax - m_logMin);

		return area.getX() + normX * area.getWidth();
	}
	float mapY(float gain, const juce::Rectangle<float>& area) const
	{
		return mapDbToY(juce::Decibels::gainToDecibels(gain), area);
	}
	float mapDbToY(float db, const juce::Rectangle<float>& area) const
	{
		const float norm = juce::jmap(db, m_minMagnitudeDb, m_maxMagnitudeDb, 0.0f, 1.0f);
		return area.getBottom() - norm * area.getHeight();
	}
	bool isMagnitudeInRange(float gain) const
	{
		const float db = juce::Decibels::gainToDecibels(gain);
		return std::isfinite(db) && db >= m_minMagnitudeDb && db <= m_maxMagnitudeDb;
	}
	void appendSpectrumPoint(juce::Path& path, float x, float gain,
		const juce::Rectangle<float>& area, bool& previousPointInRange) const
	{
		if (!isMagnitudeInRange(gain))
		{
			previousPointInRange = false;
			return;
		}

		const float y = mapY(gain, area);
		if (previousPointInRange)
			path.lineTo(x, y);
		else
			path.startNewSubPath(x, y);
		previousPointInRange = true;
	}
	virtual juce::Rectangle<int> getContentArea() const
	{
		return getLocalBounds();
	}
	virtual juce::Rectangle<float> getPlotArea() const
	{
		constexpr int leftMargin = 20;
		constexpr int bottomMargin = 10;
		constexpr int topMargin = 20;
		constexpr int rightMargin = 30;

		return getContentArea()
			.reduced(rightMargin, topMargin)
			.withTrimmedLeft(leftMargin)
			.withTrimmedBottom(bottomMargin)
			.toFloat();
	}
	void updateCursorPosition(juce::Point<float> position)
	{
		const auto plotArea = getPlotArea();
		const bool isInsidePlot = plotArea.contains(position)
			&& plotArea.getWidth() > 0.0f
			&& m_logMax > m_logMin;

		if (isInsidePlot == m_cursorVisible
			&& (!isInsidePlot || position.x == m_cursorX))
			return;

		m_cursorVisible = isInsidePlot;
		m_cursorX = position.x;
		repaint();
	}
	void drawCursorFrequency(juce::Graphics& g, const juce::Rectangle<float>& area) const
	{
		if (!m_cursorVisible)
			return;

		const float normalizedX = (m_cursorX - area.getX()) / area.getWidth();
		const float frequency = std::pow(10.0f,
			m_logMin + normalizedX * (m_logMax - m_logMin));
		const float x = m_cursorX;

		g.setColour(juce::Colours::darkgrey);
		g.drawVerticalLine(static_cast<int>(std::round(x)), area.getY(), area.getBottom());

		const juce::String label = juce::String(frequency, 2) + " Hz";
		g.setFont(10.0f);
		const float labelWidth = static_cast<float>(g.getCurrentFont().getStringWidth(label)) + 8.0f;
		const float labelHeight = 16.0f;
		const auto contentArea = getContentArea().toFloat();
		const float rightEdge = contentArea.getRight();
		const float labelX = juce::jlimit(contentArea.getX(),
			juce::jmax(contentArea.getX(), rightEdge - labelWidth),
			x + 5.0f <= rightEdge - labelWidth ? x + 5.0f : x - labelWidth - 5.0f);
		const juce::Rectangle<float> labelBounds(labelX, contentArea.getY() + 1.0f, labelWidth, labelHeight);

		g.setColour(juce::Colours::black.withAlpha(0.85f));
		g.fillRoundedRectangle(labelBounds, 3.0f);
		g.setColour(juce::Colours::white);
		g.drawText(label, labelBounds.toNearestInt(), juce::Justification::centred);
	}
	void updateFirstAndLastBin()
	{
		const float temp = static_cast<float>(m_fftSize) / static_cast<float>(m_sampleRate);
		m_firstBin = static_cast<int>(std::ceil(m_minFrequency * temp));
		m_lastBin = static_cast<int>(m_maxFrequency * temp);
	}
	void drawGrid(juce::Graphics& g, juce::Rectangle<float> area)
	{
		g.setColour(juce::Colours::darkgrey);

		// Horizontal lines (dB)
		constexpr int numYTicks = 6;
		for (int i = 1; i < numYTicks; ++i)
		{
			float y = area.getBottom() - i * area.getHeight() / numYTicks;
			g.drawHorizontalLine((int)y, area.getX(), area.getRight());
		}

		// Vertical lines (log-freq)
		const std::vector<float> freqs{ 20,50,100,200,500,1000,2000,5000,10000,20000 };
		for (float freq : freqs)
		{
			if (freq < m_minFrequency || freq > m_maxFrequency)
				continue;

			float normX = (std::log10(freq) - m_logMin) / (m_logMax - m_logMin);
			float x = area.getX() + normX * area.getWidth();
			g.drawVerticalLine((int)x, area.getY(), area.getBottom());
		}
	}
	void drawAxes(juce::Graphics& g, juce::Rectangle<float> area)
	{
		g.setColour(juce::Colours::white);
		g.setFont(10.0f);
		const int leftLabelX = getContentArea().getX() + 2;

		// ==== Y AXIS (dB) ====
		constexpr int numYTicks = 6;
		for (int i = 0; i <= numYTicks; ++i)
		{
			float norm = (float)i / numYTicks;
			float y = area.getBottom() - norm * area.getHeight();

			float dbValue = juce::jmap(norm, 0.0f, 1.0f,
				m_minMagnitudeDb, m_maxMagnitudeDb);

			g.drawText(juce::String((int)dbValue) + " dB",
				leftLabelX, (int)y - 7, 45, 14,
				juce::Justification::centred);
		}

		// ==== X AXIS (log-frequency) ====
		const std::vector<float> freqs{ 20,50,100,200,500,1000,2000,5000,10000,20000 };
		for (float freq : freqs)
		{
			if (freq < m_minFrequency || freq > m_maxFrequency)
				continue;

			float normX = (std::log10(freq) - m_logMin) / (m_logMax - m_logMin);
			float x = area.getX() + normX * area.getWidth();

			juce::String label = freq < 1000
				? juce::String((int)freq) + " Hz"
				: juce::String(freq / 1000.0f, 0) + " kHz";

			g.drawText(label,
				(int)x - 30,
				area.getBottom() + 5,
				60, 20,
				juce::Justification::centred);
		}
	}
	virtual void drawSpectrum(juce::Graphics& g, juce::Rectangle<float> area)
	{
	}

	float m_minMagnitudeDb = -80.0f;
	float m_maxMagnitudeDb = 12.0f;

	float m_minFrequency = 20.0f;
	float m_maxFrequency = 20000.0f;
	float m_logMin = std::log10(20.0f);
	float m_logMax = std::log10(20000.0f);

	int m_sampleRate = 48000;
	int m_fftSize = 256;
	int m_firstBin = 1;
	int m_lastBin = 106;

	float m_cursorX = 0.0f;
	bool m_cursorVisible = false;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BaseSpectrumCurveComponent)
};
