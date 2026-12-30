#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

#include <JuceHeader.h>

#include "../../../zazzVSTPlugins/Shared/GUI/BaseSpectrumCurveComponent.h"

class ManualSpectrumCurveComponent : public BaseSpectrumCurveComponent
{
public:
	struct ControlPoint
	{
		float frequencyHz;
		float gainDb;
	};

	struct FilterSettings
	{
		float highPassFrequencyHz = 20.0f;
		int highPassSlopeDbPerOctave = 0;
		float lowPassFrequencyHz = 20000.0f;
		int lowPassSlopeDbPerOctave = 0;
	};

	ManualSpectrumCurveComponent()
		: m_controlPoints{ { m_minFrequency, 0.0f }, { m_maxFrequency, 0.0f } },
		  m_selectedPoints(m_controlPoints.size(), false)
	{
	}

	static constexpr int CANVAS_WIDTH = 1 + 30 + 1;

	const std::vector<ControlPoint>& getControlPoints() const noexcept
	{
		return m_controlPoints;
	}

	FilterSettings getFilterSettings() const noexcept
	{
		return m_filterSettings;
	}

	void setFilterSettings(const FilterSettings& settings)
	{
		m_filterSettings.highPassFrequencyHz = juce::jlimit(m_minFrequency, m_maxFrequency,
			std::isfinite(settings.highPassFrequencyHz) ? settings.highPassFrequencyHz : m_minFrequency);
		m_filterSettings.highPassSlopeDbPerOctave = isValidSlope(settings.highPassSlopeDbPerOctave)
			? settings.highPassSlopeDbPerOctave : 0;
		m_filterSettings.lowPassFrequencyHz = juce::jlimit(m_minFrequency, m_maxFrequency,
			std::isfinite(settings.lowPassFrequencyHz) ? settings.lowPassFrequencyHz : m_maxFrequency);
		m_filterSettings.lowPassSlopeDbPerOctave = isValidSlope(settings.lowPassSlopeDbPerOctave)
			? settings.lowPassSlopeDbPerOctave : 0;
		if (m_filterSettings.highPassFrequencyHz > m_filterSettings.lowPassFrequencyHz)
			m_filterSettings.highPassFrequencyHz = m_filterSettings.lowPassFrequencyHz;
		repaint();
	}

	void setControlPoints(const std::vector<ControlPoint>& points)
	{
		ControlPoint minimumPoint{ m_minFrequency, 0.0f };
		ControlPoint maximumPoint{ m_maxFrequency, 0.0f };
		std::vector<ControlPoint> interiorPoints;
		interiorPoints.reserve(points.size());
		for (const auto& point : points)
		{
			if (!std::isfinite(point.frequencyHz) || !std::isfinite(point.gainDb)
				|| point.frequencyHz < m_minFrequency || point.frequencyHz > m_maxFrequency)
				continue;

			if (point.frequencyHz == m_minFrequency)
				minimumPoint.gainDb = point.gainDb;
			else if (point.frequencyHz == m_maxFrequency)
				maximumPoint.gainDb = point.gainDb;
			else
				interiorPoints.push_back(point);
		}

		std::stable_sort(interiorPoints.begin(), interiorPoints.end(),
			[](const ControlPoint& first, const ControlPoint& second) { return first.frequencyHz < second.frequencyHz; });
		interiorPoints.erase(std::unique(interiorPoints.begin(), interiorPoints.end(),
			[](const ControlPoint& first, const ControlPoint& second) { return first.frequencyHz == second.frequencyHz; }), interiorPoints.end());

		m_controlPoints.clear();
		m_controlPoints.reserve(interiorPoints.size() + 2);
		m_controlPoints.push_back(minimumPoint);
		m_controlPoints.insert(m_controlPoints.end(), interiorPoints.begin(), interiorPoints.end());
		m_controlPoints.push_back(maximumPoint);
		m_selectedPoint = -1;
		m_selectedPoints.assign(m_controlPoints.size(), false);
		repaint();
	}

	void clearControlPoints()
	{
		m_controlPoints = { { m_minFrequency, 0.0f }, { m_maxFrequency, 0.0f } };
		m_selectedPoint = -1;
		m_selectedPoints.assign(m_controlPoints.size(), false);
		repaint();
	}

	void mouseDown(const juce::MouseEvent& event) override
	{
		BaseSpectrumCurveComponent::mouseDown(event);
		const auto area = getPlotArea();
		if (area.getWidth() <= 0.0f || area.getHeight() <= 0.0f)
			return;

		const int pointIndex = findPointAt(event.position, area);
		if (!area.contains(event.position) && pointIndex < 0)
			return;

		if (event.mods.isRightButtonDown())
		{
			if (pointIndex == 0 || pointIndex == static_cast<int>(m_controlPoints.size()) - 1)
				showFilterMenu(pointIndex == 0);
			else if (pointIndex >= 0)
				removePoint(pointIndex);
			return;
		}

		m_mouseDownPosition = event.position;
		if (pointIndex >= 0)
		{
			const bool wasSelected = isPointSelected(pointIndex);
			if (!wasSelected)
			{
				clearSelection();
				m_selectedPoints[static_cast<size_t>(pointIndex)] = true;
			}

			m_selectedPoint = pointIndex;
			m_draggingSelection = wasSelected && getSelectedPointCount() > 1;
			if (m_draggingSelection)
				m_dragStartPoints = m_controlPoints;
			repaint();
			return;
		}

		if (!event.mods.isShiftDown())
			clearSelection();
		m_selectedPoint = -1;
		m_mouseDownOnPlot = true;
		m_draggingMarquee = false;
		m_marqueeArea = {};
		repaint();
	}

	void mouseDoubleClick(const juce::MouseEvent& event) override
	{
		const auto area = getPlotArea();
		if (area.getWidth() <= 0.0f || area.getHeight() <= 0.0f)
			return;

		const int pointIndex = findPointAt(event.position, area);
		if (pointIndex < 0)
			return;

		m_controlPoints[static_cast<size_t>(pointIndex)].gainDb = 0.0f;
		repaint();
	}

	void mouseDrag(const juce::MouseEvent& event) override
	{
		BaseSpectrumCurveComponent::mouseDrag(event);
		const auto area = getPlotArea();
		if (area.getWidth() <= 0.0f || area.getHeight() <= 0.0f)
			return;

		if (m_mouseDownOnPlot)
		{
			constexpr float dragThresholdSquared = 16.0f;
			if (event.position.getDistanceSquaredFrom(m_mouseDownPosition) > dragThresholdSquared)
			{
				m_draggingMarquee = true;
				m_marqueeArea = juce::Rectangle<float>(
					juce::jmin(m_mouseDownPosition.x, event.position.x),
					juce::jmin(m_mouseDownPosition.y, event.position.y),
					std::abs(event.position.x - m_mouseDownPosition.x),
					std::abs(event.position.y - m_mouseDownPosition.y));
				repaint();
			}
			return;
		}

		if (m_draggingSelection)
		{
			dragSelectedPoints(event.position, area);
			return;
		}

		if (m_selectedPoint < 0 || m_selectedPoint >= static_cast<int>(m_controlPoints.size()))
			return;

		auto point = pointFromPosition(event.position, area);
		const bool isHighPassHandle = m_selectedPoint == 0 && m_filterSettings.highPassSlopeDbPerOctave > 0;
		const bool isLowPassHandle = m_selectedPoint == static_cast<int>(m_controlPoints.size()) - 1
			&& m_filterSettings.lowPassSlopeDbPerOctave > 0;
		const bool isEndpoint = m_selectedPoint == 0 || m_selectedPoint == static_cast<int>(m_controlPoints.size()) - 1;
		if (isHighPassHandle)
		{
			const float upperLimit = m_filterSettings.lowPassSlopeDbPerOctave > 0
				? m_filterSettings.lowPassFrequencyHz : m_maxFrequency;
			m_filterSettings.highPassFrequencyHz = juce::jlimit(m_minFrequency, upperLimit, point.frequencyHz);
			removePointsOutsideActiveFilterRange();
		}
		else if (isLowPassHandle)
		{
			const float lowerLimit = m_filterSettings.highPassSlopeDbPerOctave > 0
				? m_filterSettings.highPassFrequencyHz : m_minFrequency;
			m_filterSettings.lowPassFrequencyHz = juce::jlimit(lowerLimit, m_maxFrequency, point.frequencyHz);
			removePointsOutsideActiveFilterRange();
		}
		else if (isEndpoint)
		{
			point.frequencyHz = m_controlPoints[static_cast<size_t>(m_selectedPoint)].frequencyHz;
		}
		else
		{
			const float minimumSpacingHz = (m_maxFrequency - m_minFrequency) * 0.0001f;
			if (m_selectedPoint > 0)
				point.frequencyHz = juce::jmax(point.frequencyHz,
					m_controlPoints[static_cast<size_t>(m_selectedPoint - 1)].frequencyHz + minimumSpacingHz);
			if (m_selectedPoint + 1 < static_cast<int>(m_controlPoints.size()))
				point.frequencyHz = juce::jmin(point.frequencyHz,
					m_controlPoints[static_cast<size_t>(m_selectedPoint + 1)].frequencyHz - minimumSpacingHz);

			if ((m_selectedPoint > 0 && point.frequencyHz <= m_controlPoints[static_cast<size_t>(m_selectedPoint - 1)].frequencyHz)
				|| (m_selectedPoint + 1 < static_cast<int>(m_controlPoints.size())
					&& point.frequencyHz >= m_controlPoints[static_cast<size_t>(m_selectedPoint + 1)].frequencyHz))
				point.frequencyHz = m_controlPoints[static_cast<size_t>(m_selectedPoint)].frequencyHz;
		}

		if (!isHighPassHandle && !isLowPassHandle)
			m_controlPoints[static_cast<size_t>(m_selectedPoint)] = point;
		repaint();
	}

	void mouseUp(const juce::MouseEvent&) override
	{
		if (m_mouseDownOnPlot)
		{
			if (m_draggingMarquee)
				selectPointsInMarquee();
			else
				addPointAt(m_mouseDownPosition, getPlotArea());

			m_mouseDownOnPlot = false;
			m_draggingMarquee = false;
			m_marqueeArea = {};
		}

		m_selectedPoint = -1;
		m_draggingSelection = false;
		m_dragStartPoints.clear();
		repaint();
	}

protected:
	void drawSpectrum(juce::Graphics& graphics, juce::Rectangle<float> area) override
	{
		if (area.getWidth() <= 0.0f || area.getHeight() <= 0.0f)
			return;

		graphics.setColour(juce::Colours::lightgrey);
		graphics.setFont(10.0f);
		graphics.drawText("Click to add  |  double-click point to set 0 dB  |  right-click edge point for HP/LP slope  |  drag filter handle to set cutoff",
			getLocalBounds().removeFromTop(18), juce::Justification::centredRight);

		if (isDbInRange(0.0f))
		{
			const float zeroDbY = mapDbToY(0.0f, area);
			graphics.setColour(juce::Colours::darkgrey);
			graphics.drawHorizontalLine(static_cast<int>(std::round(zeroDbY)), area.getX(), area.getRight());
		}

		juce::Path curve;
		constexpr int curveSamples = 256;
		bool previousPointInRange = false;
		for (int sample = 0; sample <= curveSamples; ++sample)
		{
			const float fraction = static_cast<float>(sample) / curveSamples;
			const float frequency = m_minFrequency * std::pow(m_maxFrequency / m_minFrequency, fraction);
			const float gainDb = getManualGainDb(frequency) + getFilterGainDb(frequency);
			if (!isDbInRange(gainDb))
			{
				previousPointInRange = false;
				continue;
			}

			const auto position = juce::Point<float>(mapFrequencyToX(frequency, area), mapDbToY(gainDb, area));
			if (previousPointInRange)
				curve.lineTo(position);
			else
				curve.startNewSubPath(position);
			previousPointInRange = true;
		}

		graphics.setColour(juce::Colours::orange);
		graphics.strokePath(curve, juce::PathStrokeType(2.0f));

		for (size_t index = 0; index < m_controlPoints.size(); ++index)
		{
			if ((index == 0 && m_filterSettings.highPassSlopeDbPerOctave > 0)
				|| (index + 1 == m_controlPoints.size() && m_filterSettings.lowPassSlopeDbPerOctave > 0))
				continue;
			const auto& point = m_controlPoints[index];
			const float pointGainDb = getManualGainDb(point.frequencyHz) + getFilterGainDb(point.frequencyHz);
			if (!isDbInRange(pointGainDb))
				continue;
			const float x = mapFrequencyToX(point.frequencyHz, area);
			const float y = mapDbToY(pointGainDb, area);
			const bool isSelected = index < m_selectedPoints.size() && m_selectedPoints[index];
			const float radius = isSelected ? 6.0f : 5.0f;
			const juce::Rectangle<float> marker(x - radius, y - radius, radius * 2.0f, radius * 2.0f);

			graphics.setColour(isSelected ? juce::Colours::orange : juce::Colours::black);
			graphics.fillEllipse(marker);
			graphics.setColour(juce::Colours::orange);
			graphics.drawEllipse(marker, 2.0f);
		}

		drawFilterHandle(graphics, area, true);
		drawFilterHandle(graphics, area, false);

		if (m_draggingMarquee)
		{
			graphics.setColour(juce::Colours::orange.withAlpha(0.18f));
			graphics.fillRect(m_marqueeArea);
			graphics.setColour(juce::Colours::orange);
			graphics.drawRect(m_marqueeArea, 1.0f);
		}
	}

private:
	static bool isValidSlope(int slope)
	{
		return slope == 0 || slope == 6 || slope == 12 || slope == 24 || slope == 48;
	}

	void showFilterMenu(bool highPass)
	{
		juce::PopupMenu menu;
		menu.addItem(1, "Off", true, (highPass ? m_filterSettings.highPassSlopeDbPerOctave
			: m_filterSettings.lowPassSlopeDbPerOctave) == 0);
		menu.addSeparator();
		for (const int slope : { 6, 12, 24, 48 })
			menu.addItem(slope, juce::String(slope) + " dB/octave", true,
				(highPass ? m_filterSettings.highPassSlopeDbPerOctave : m_filterSettings.lowPassSlopeDbPerOctave) == slope);
		juce::Component::SafePointer<ManualSpectrumCurveComponent> safeThis(this);
		menu.showMenuAsync(juce::PopupMenu::Options{}, [safeThis, highPass](int result)
		{
			if (safeThis == nullptr || result == 0)
				return;
			auto& settings = safeThis->m_filterSettings;
			int& slope = highPass ? settings.highPassSlopeDbPerOctave : settings.lowPassSlopeDbPerOctave;
			float& frequency = highPass ? settings.highPassFrequencyHz : settings.lowPassFrequencyHz;
			const float oppositeFrequency = highPass ? settings.lowPassFrequencyHz : settings.highPassFrequencyHz;
			const int oppositeSlope = highPass ? settings.lowPassSlopeDbPerOctave : settings.highPassSlopeDbPerOctave;
			if (result == 1)
				slope = 0;
			else if (isValidSlope(result))
			{
				slope = result;
				if (highPass && frequency == safeThis->m_minFrequency)
					frequency = juce::jmin(100.0f, oppositeSlope > 0 ? oppositeFrequency : safeThis->m_maxFrequency);
				if (!highPass && frequency == safeThis->m_maxFrequency)
					frequency = juce::jmax(10000.0f, oppositeSlope > 0 ? oppositeFrequency : safeThis->m_minFrequency);
			}
			safeThis->repaint();
		});
	}

	void removePointsOutsideActiveFilterRange()
	{
		const float lowerFrequency = m_filterSettings.highPassSlopeDbPerOctave > 0
			? m_filterSettings.highPassFrequencyHz : m_minFrequency;
		const float upperFrequency = m_filterSettings.lowPassSlopeDbPerOctave > 0
			? m_filterSettings.lowPassFrequencyHz : m_maxFrequency;
		for (int index = static_cast<int>(m_controlPoints.size()) - 2; index > 0; --index)
		{
			const float frequency = m_controlPoints[static_cast<size_t>(index)].frequencyHz;
			if (frequency <= lowerFrequency || frequency >= upperFrequency)
			{
				m_controlPoints.erase(m_controlPoints.begin() + index);
				m_selectedPoints.erase(m_selectedPoints.begin() + index);
			}
		}
	}

	float getManualGainDb(float frequency) const
	{
		const auto upper = std::lower_bound(m_controlPoints.begin(), m_controlPoints.end(), frequency,
			[](const ControlPoint& point, float value) { return point.frequencyHz < value; });
		const float lowerFrequency = upper == m_controlPoints.begin() ? m_minFrequency : std::prev(upper)->frequencyHz;
		const float lowerGainDb = upper == m_controlPoints.begin() ? 0.0f : std::prev(upper)->gainDb;
		const float upperFrequency = upper == m_controlPoints.end() ? m_maxFrequency : upper->frequencyHz;
		const float upperGainDb = upper == m_controlPoints.end() ? 0.0f : upper->gainDb;
		if (upperFrequency <= lowerFrequency)
			return upperGainDb;
		const float fraction = (std::log(frequency) - std::log(lowerFrequency))
			/ (std::log(upperFrequency) - std::log(lowerFrequency));
		return juce::jmap(fraction, lowerGainDb, upperGainDb);
	}

	float getFilterGainDb(float frequency) const
	{
		float gainDb = 0.0f;
		if (m_filterSettings.highPassSlopeDbPerOctave > 0)
		{
			const double ratio = static_cast<double>(m_filterSettings.highPassFrequencyHz) / frequency;
			const double order = m_filterSettings.highPassSlopeDbPerOctave / 6.0;
			gainDb -= static_cast<float>(10.0 * std::log10(1.0 + std::pow(ratio, 2.0 * order)));
		}
		if (m_filterSettings.lowPassSlopeDbPerOctave > 0)
		{
			const double ratio = static_cast<double>(frequency) / m_filterSettings.lowPassFrequencyHz;
			const double order = m_filterSettings.lowPassSlopeDbPerOctave / 6.0;
			gainDb -= static_cast<float>(10.0 * std::log10(1.0 + std::pow(ratio, 2.0 * order)));
		}
		return gainDb;
	}

	void drawFilterHandle(juce::Graphics& graphics, juce::Rectangle<float> area, bool highPass)
	{
		const int slope = highPass ? m_filterSettings.highPassSlopeDbPerOctave : m_filterSettings.lowPassSlopeDbPerOctave;
		if (slope == 0)
			return;
		const float frequency = highPass ? m_filterSettings.highPassFrequencyHz : m_filterSettings.lowPassFrequencyHz;
		const float gainDb = getManualGainDb(frequency) + getFilterGainDb(frequency);
		if (!isDbInRange(gainDb))
			return;
		const float x = mapFrequencyToX(frequency, area);
		const float y = mapDbToY(gainDb, area);
		const float radius = 6.0f;
		const juce::Rectangle<float> marker(x - radius, y - radius, radius * 2.0f, radius * 2.0f);
		graphics.setColour(juce::Colours::black);
		graphics.fillEllipse(marker);
		graphics.setColour(juce::Colours::orange);
		graphics.drawEllipse(marker, 2.0f);
		graphics.setFont(10.0f);
		graphics.drawText(juce::String(slope) + " dB/oct", juce::Rectangle<float>(x + 7.0f, y - 10.0f, 60.0f, 16.0f),
			juce::Justification::centredLeft);
	}

	void clearSelection()
	{
		m_selectedPoints.assign(m_controlPoints.size(), false);
	}

	bool isPointSelected(int pointIndex) const
	{
		return pointIndex >= 0 && pointIndex < static_cast<int>(m_selectedPoints.size())
			&& m_selectedPoints[static_cast<size_t>(pointIndex)];
	}

	int getSelectedPointCount() const
	{
		return static_cast<int>(std::count(m_selectedPoints.begin(), m_selectedPoints.end(), true));
	}

	void addPointAt(juce::Point<float> position, juce::Rectangle<float> area)
	{
		if (area.getWidth() <= 0.0f || area.getHeight() <= 0.0f)
			return;

		auto point = pointFromPosition(position, area);
		const float minimumSpacingHz = (m_maxFrequency - m_minFrequency) * 0.0001f;
		point.frequencyHz = juce::jlimit(m_minFrequency + minimumSpacingHz,
			m_maxFrequency - minimumSpacingHz, point.frequencyHz);
		const auto insertion = std::lower_bound(m_controlPoints.begin(), m_controlPoints.end(), point.frequencyHz,
			[](const ControlPoint& existing, float frequency) { return existing.frequencyHz < frequency; });
		const auto insertionIndex = static_cast<size_t>(std::distance(m_controlPoints.begin(), insertion));
		m_controlPoints.insert(insertion, point);
		m_selectedPoints.insert(m_selectedPoints.begin() + static_cast<std::ptrdiff_t>(insertionIndex), false);
		clearSelection();
		m_selectedPoints[insertionIndex] = true;
	}

	void selectPointsInMarquee()
	{
		const auto area = getPlotArea();
		for (size_t index = 0; index < m_controlPoints.size(); ++index)
		{
			const auto& point = m_controlPoints[index];
			const juce::Point<float> markerPosition(mapFrequencyToX(point.frequencyHz, area),
				mapDbToY(point.gainDb, area));
			if (m_marqueeArea.contains(markerPosition))
				m_selectedPoints[index] = true;
		}
	}

	void dragSelectedPoints(juce::Point<float> position, juce::Rectangle<float> area)
	{
		const float minimumSpacingHz = (m_maxFrequency - m_minFrequency) * 0.0001f;
		const float requestedLogShift = (position.x - m_mouseDownPosition.x) / area.getWidth()
			* (m_logMax - m_logMin);
		float minimumLogShift = -std::numeric_limits<float>::infinity();
		float maximumLogShift = std::numeric_limits<float>::infinity();

		for (size_t index = 1; index + 1 < m_dragStartPoints.size(); ++index)
		{
			if (!m_selectedPoints[index])
				continue;

			const float originalLogFrequency = std::log10(m_dragStartPoints[index].frequencyHz);
			if (!m_selectedPoints[index - 1] || index - 1 == 0)
				minimumLogShift = juce::jmax(minimumLogShift,
					std::log10(m_dragStartPoints[index - 1].frequencyHz + minimumSpacingHz) - originalLogFrequency);
			if (!m_selectedPoints[index + 1] || index + 1 == m_dragStartPoints.size() - 1)
				maximumLogShift = juce::jmin(maximumLogShift,
					std::log10(m_dragStartPoints[index + 1].frequencyHz - minimumSpacingHz) - originalLogFrequency);
		}

		const float logShift = minimumLogShift <= maximumLogShift
			? juce::jlimit(minimumLogShift, maximumLogShift, requestedLogShift)
			: 0.0f;
		const float gainShift = -(position.y - m_mouseDownPosition.y) / area.getHeight()
			* (m_maxMagnitudeDb - m_minMagnitudeDb);

		for (size_t index = 0; index < m_dragStartPoints.size(); ++index)
		{
			if (!m_selectedPoints[index])
				continue;

			const bool isEndpoint = index == 0 || index + 1 == m_dragStartPoints.size();
			m_controlPoints[index].frequencyHz = isEndpoint ? m_dragStartPoints[index].frequencyHz
				: std::pow(10.0f, std::log10(m_dragStartPoints[index].frequencyHz) + logShift);
			m_controlPoints[index].gainDb = juce::jlimit(m_minMagnitudeDb, m_maxMagnitudeDb,
				m_dragStartPoints[index].gainDb + gainShift);
		}
		repaint();
	}

	ControlPoint pointFromPosition(juce::Point<float> position, juce::Rectangle<float> area) const
	{
		const float normalizedX = juce::jlimit(0.0f, 1.0f, (position.x - area.getX()) / area.getWidth());
		const float frequency = std::pow(10.0f, m_logMin + normalizedX * (m_logMax - m_logMin));
		const float normalizedY = juce::jlimit(0.0f, 1.0f, (area.getBottom() - position.y) / area.getHeight());
		const float gainDb = juce::jmap(normalizedY, 0.0f, 1.0f, m_minMagnitudeDb, m_maxMagnitudeDb);
		return { frequency, gainDb };
	}

	float mapFrequencyToX(float frequency, juce::Rectangle<float> area) const
	{
		const float normalizedX = (std::log10(frequency) - m_logMin) / (m_logMax - m_logMin);
		return area.getX() + normalizedX * area.getWidth();
	}

	bool isDbInRange(float gainDb) const
	{
		return std::isfinite(gainDb) && gainDb >= m_minMagnitudeDb && gainDb <= m_maxMagnitudeDb;
	}

	float mapDbToY(float gainDb, juce::Rectangle<float> area) const
	{
		const float normalizedY = juce::jmap(gainDb, m_minMagnitudeDb, m_maxMagnitudeDb, 0.0f, 1.0f);
		return area.getBottom() - normalizedY * area.getHeight();
	}

	int findPointAt(juce::Point<float> position, juce::Rectangle<float> area) const
	{
		constexpr float hitRadius = 10.0f;
		int nearestIndex = -1;
		float nearestDistanceSquared = hitRadius * hitRadius;

		for (size_t index = 0; index < m_controlPoints.size(); ++index)
		{
			const auto& point = m_controlPoints[index];
			const bool isActiveHighPass = index == 0 && m_filterSettings.highPassSlopeDbPerOctave > 0;
			const bool isActiveLowPass = index + 1 == m_controlPoints.size() && m_filterSettings.lowPassSlopeDbPerOctave > 0;
			const float frequency = isActiveHighPass ? m_filterSettings.highPassFrequencyHz
				: (isActiveLowPass ? m_filterSettings.lowPassFrequencyHz : point.frequencyHz);
			const float gainDb = getManualGainDb(frequency) + getFilterGainDb(frequency);
			if (!isDbInRange(gainDb))
				continue;
			const float dx = position.x - mapFrequencyToX(frequency, area);
			const float dy = position.y - mapDbToY(gainDb, area);
			const float distanceSquared = dx * dx + dy * dy;
			if (distanceSquared <= nearestDistanceSquared)
			{
				nearestDistanceSquared = distanceSquared;
				nearestIndex = static_cast<int>(index);
			}
		}

		return nearestIndex;
	}

	void removePoint(int pointIndex)
	{
		if (pointIndex <= 0 || pointIndex >= static_cast<int>(m_controlPoints.size()) - 1)
			return;

		m_controlPoints.erase(m_controlPoints.begin() + pointIndex);
		m_selectedPoints.erase(m_selectedPoints.begin() + pointIndex);
		m_selectedPoint = -1;
		repaint();
	}

	std::vector<ControlPoint> m_controlPoints;
	FilterSettings m_filterSettings;
	std::vector<bool> m_selectedPoints;
	std::vector<ControlPoint> m_dragStartPoints;
	juce::Point<float> m_mouseDownPosition;
	juce::Rectangle<float> m_marqueeArea;
	int m_selectedPoint = -1;
	bool m_mouseDownOnPlot = false;
	bool m_draggingMarquee = false;
	bool m_draggingSelection = false;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ManualSpectrumCurveComponent)
};
