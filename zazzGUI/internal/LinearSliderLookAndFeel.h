#pragma once

#include <JuceHeader.h>

#include "../classes/Colors.h"

namespace zazzGUI
{
	class LinearSliderLookAndFeel : public juce::LookAndFeel_V4
	{
	public:
		int getSliderThumbRadius(juce::Slider& slider) override
		{
			const auto shortDimension = slider.isHorizontal() ? slider.getHeight() : slider.getWidth();
			return juce::jlimit(4, 10, juce::roundToInt(0.30f * static_cast<float>(shortDimension)));
		}

		void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
			float sliderPos, float, float, const juce::Slider::SliderStyle style, juce::Slider& slider) override
		{
			const bool horizontal = style == juce::Slider::LinearHorizontal || style == juce::Slider::LinearBar;
			const float thumbRadius = static_cast<float>(getSliderThumbRadius(slider));
			const float centreX = static_cast<float>(x) + 0.5f * static_cast<float>(width);
			const float centreY = static_cast<float>(y) + 0.5f * static_cast<float>(height);
			const float trackThickness = juce::jmax(4.0f, 0.18f * (horizontal ? static_cast<float>(height) : static_cast<float>(width)));
			const float start = horizontal ? static_cast<float>(x) + thumbRadius : static_cast<float>(y) + thumbRadius;
			const float end = horizontal ? static_cast<float>(x + width) - thumbRadius : static_cast<float>(y + height) - thumbRadius;
			const float position = juce::jlimit(start, end, sliderPos);

			juce::Rectangle<float> track;
			juce::Rectangle<float> activeTrack;
			if (horizontal)
			{
				track = juce::Rectangle<float>(start, centreY - 0.5f * trackThickness, end - start, trackThickness);
				activeTrack = juce::Rectangle<float>(start, centreY - 0.5f * trackThickness, position - start, trackThickness);
			}
			else
			{
				track = juce::Rectangle<float>(centreX - 0.5f * trackThickness, start, trackThickness, end - start);
				activeTrack = juce::Rectangle<float>(centreX - 0.5f * trackThickness, position, trackThickness, end - position);
			}

			const float trackCorner = 0.5f * trackThickness;
			g.setColour(Colors::darkColor);
			g.fillRoundedRectangle(track, trackCorner);
			g.setColour(Colors::lightColor);
			g.drawRoundedRectangle(track, trackCorner, juce::jmax(1.0f, 0.08f * trackThickness));

			if (!activeTrack.isEmpty())
			{
				g.setColour(Colors::highlightColor);
				g.fillRoundedRectangle(activeTrack, trackCorner);
			}

			const float thumbX = horizontal ? position : centreX;
			const float thumbY = horizontal ? centreY : position;
			juce::Rectangle<float> thumb(thumbX - thumbRadius, thumbY - thumbRadius, 2.0f * thumbRadius, 2.0f * thumbRadius);
			g.setColour(Colors::lightColor);
			g.fillEllipse(thumb);

			thumb.reduce(1.0f, 1.0f);
			juce::ColourGradient thumbGradient(Colors::lightColor, thumb.getX(), thumb.getY(),
				Colors::darkColor, thumb.getRight(), thumb.getBottom(), false);
			g.setGradientFill(thumbGradient);
			g.fillEllipse(thumb);

			const float indicatorSize = juce::jmax(2.0f, 0.4f * thumb.getWidth());
			g.setColour(Colors::highlightColor);
			g.fillEllipse(juce::Rectangle<float>(thumbX - 0.5f * indicatorSize,
				thumbY - 0.5f * indicatorSize, indicatorSize, indicatorSize));
		}
	};
}
