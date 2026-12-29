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
			if (pointIndex >= 0)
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
		const bool isEndpoint = m_selectedPoint == 0 || m_selectedPoint == static_cast<int>(m_controlPoints.size()) - 1;
		if (isEndpoint)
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
		graphics.drawText("Click to add  |  double-click point to set 0 dB  |  drag area to select (Shift: add)  |  drag selected points to move",
			getLocalBounds().removeFromTop(18), juce::Justification::centredRight);

		const float zeroDbY = mapDbToY(0.0f, area);
		graphics.setColour(juce::Colours::darkgrey);
		graphics.drawHorizontalLine(static_cast<int>(std::round(zeroDbY)), area.getX(), area.getRight());

		juce::Path curve;
		curve.startNewSubPath(mapFrequencyToX(m_controlPoints.front().frequencyHz, area),
			mapDbToY(m_controlPoints.front().gainDb, area));
		for (size_t index = 1; index < m_controlPoints.size(); ++index)
		{
			const auto& point = m_controlPoints[index];
			curve.lineTo(mapFrequencyToX(point.frequencyHz, area), mapDbToY(point.gainDb, area));
		}

		graphics.setColour(juce::Colours::orange);
		graphics.strokePath(curve, juce::PathStrokeType(2.0f));

		for (size_t index = 0; index < m_controlPoints.size(); ++index)
		{
			const auto& point = m_controlPoints[index];
			const float x = mapFrequencyToX(point.frequencyHz, area);
			const float y = mapDbToY(point.gainDb, area);
			const bool isSelected = index < m_selectedPoints.size() && m_selectedPoints[index];
			const float radius = isSelected ? 6.0f : 5.0f;
			const juce::Rectangle<float> marker(x - radius, y - radius, radius * 2.0f, radius * 2.0f);

			graphics.setColour(isSelected ? juce::Colours::orange : juce::Colours::black);
			graphics.fillEllipse(marker);
			graphics.setColour(juce::Colours::orange);
			graphics.drawEllipse(marker, 2.0f);
		}

		if (m_draggingMarquee)
		{
			graphics.setColour(juce::Colours::orange.withAlpha(0.18f));
			graphics.fillRect(m_marqueeArea);
			graphics.setColour(juce::Colours::orange);
			graphics.drawRect(m_marqueeArea, 1.0f);
		}
	}

private:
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

	float mapDbToY(float gainDb, juce::Rectangle<float> area) const
	{
		const float normalizedY = juce::jmap(juce::jlimit(m_minMagnitudeDb, m_maxMagnitudeDb, gainDb),
			m_minMagnitudeDb, m_maxMagnitudeDb, 0.0f, 1.0f);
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
			const float dx = position.x - mapFrequencyToX(point.frequencyHz, area);
			const float dy = position.y - mapDbToY(point.gainDb, area);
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
