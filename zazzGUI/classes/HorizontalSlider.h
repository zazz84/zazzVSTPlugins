#pragma once

#include <JuceHeader.h>

#include "../internal/LinearSliderLookAndFeel.h"

namespace zazzGUI
{
	class HorizontalSlider : public juce::Component
	{
	public:
		HorizontalSlider()
		{
			m_slider.setLookAndFeel(&m_lookAndFeel);
			m_slider.setSliderStyle(juce::Slider::LinearHorizontal);
			m_slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
			m_slider.onValueChange = [this]
			{
				if (onValueChange)
					onValueChange();
			};
			addAndMakeVisible(m_slider);
		}

		~HorizontalSlider() override
		{
			m_slider.setLookAndFeel(nullptr);
		}

		void resized() override
		{
			m_slider.setBounds(getLocalBounds());
		}

		void setRange(double minimum, double maximum, double interval = 0.0)
		{
			m_slider.setRange(minimum, maximum, interval);
		}

		void setSkewFactor(double factor)
		{
			m_slider.setSkewFactor(factor);
		}

		void setValue(double value, juce::NotificationType notification = juce::sendNotification)
		{
			m_slider.setValue(value, notification);
		}

		double getValue() const
		{
			return m_slider.getValue();
		}

		std::function<void()> onValueChange;

	private:
		LinearSliderLookAndFeel m_lookAndFeel;
		juce::Slider m_slider;
	};
}
